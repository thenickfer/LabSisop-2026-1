/*
 * trace-dist: análise da saída do "trace-cmd report"
 *
 * Uso: trace-dist [trace.txt] [dispositivo]
 *      (padrões: /root/trace.txt e 8,16)
 *
 * Calcula, para o dispositivo indicado:
 *  - setores percorridos na ordem de chegada (block_bio_queue, FCFS) e na
 *    ordem de atendimento (block_rq_issue), e a redução percentual;
 *  - tempo de espera (issue - queue) médio e máximo de cada requisição;
 *  - deslocamento máximo (posição no atendimento - posição na chegada);
 *  - despachos por prazo expirado (mensagens "prazo_expirado" do módulo).
 *
 * Chegada e atendimento de uma mesma requisição são relacionados pelo setor
 * e pelo tipo de operação (leitura/escrita). Se o mesmo setor e tipo
 * aparecerem mais de uma vez, as chegadas são associadas em ordem FIFO.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HASH_SIZE 65536         /* potência de 2 */

struct req {
	unsigned long long sector;
	char op;                        /* 'R', 'W' ou outro */
	double t_queue;                 /* instante de chegada (s) */
	double t_issue;                 /* instante de atendimento (s) */
	long issue_pos;                 /* posição na ordem de atendimento, -1 se não atendida */
	long next;                      /* próxima chegada pendente com a mesma chave */
};

struct bucket {
	unsigned long long sector;
	char op;
	long head, tail;                /* fila de chegadas ainda não atendidas */
	int used;
};

static struct req *reqs;
static long n_reqs, cap_reqs;
static struct bucket table[HASH_SIZE];

static struct bucket *lookup(unsigned long long sector, char op)
{
	unsigned long h = (unsigned long)(sector * 2654435761ULL) ^ (unsigned char)op;

	for (unsigned long i = 0; i < HASH_SIZE; i++) {
		struct bucket *b = &table[(h + i) & (HASH_SIZE - 1)];

		if (!b->used) {
			b->used = 1;
			b->sector = sector;
			b->op = op;
			b->head = b->tail = -1;
			return b;
		}
		if (b->sector == sector && b->op == op)
			return b;
	}
	fprintf(stderr, "Tabela de requisições cheia\n");
	exit(1);
}

/* Tipo de operação a partir do campo rwbs (ex.: "R", "WS", "FWS", "RA") */
static char op_type(const char *rwbs)
{
	for (; *rwbs && *rwbs != ' '; rwbs++)
		if (*rwbs == 'R' || *rwbs == 'W' || *rwbs == 'D')
			return *rwbs;
	return '?';
}

/* Instante do evento: número terminado em ':' imediatamente antes do nome do evento */
static double timestamp(const char *line, const char *event)
{
	const char *p = event;

	while (p > line && p[-1] == ' ')
		p--;
	if (p > line && p[-1] == ':')
		p--;
	while (p > line && p[-1] != ' ' && p[-1] != ']')
		p--;
	return atof(p);
}

static unsigned long long dist(unsigned long long a, unsigned long long b)
{
	return a > b ? a - b : b - a;
}

int main(int argc, char *argv[])
{
	const char *path = argc > 1 ? argv[1] : "/root/trace.txt";
	const char *dev  = argc > 2 ? argv[2] : "8,16";
	char devtok[32], line[1024];
	long n_issue = 0, unmatched_issue = 0, expired = 0;
	unsigned long long last_q = 0, last_i = 0, dist_q = 0, dist_i = 0;

	snprintf(devtok, sizeof(devtok), " %s ", dev);

	FILE *f = fopen(path, "r");
	if (f == NULL) {
		perror(path);
		return 1;
	}

	while (fgets(line, sizeof(line), f)) {
		/* mensagem do trace_printk() do módulo (não pertence a um dispositivo) */
		if (strstr(line, "prazo_expirado")) {
			expired++;
			continue;
		}

		char *ev;
		int is_queue;

		if ((ev = strstr(line, "block_bio_queue:")) != NULL)
			is_queue = 1;
		else if ((ev = strstr(line, "block_rq_issue:")) != NULL)
			is_queue = 0;
		else
			continue;

		/* considera apenas o disco de testes */
		char *d = strstr(ev, devtok);
		if (d == NULL)
			continue;
		char op = op_type(d + strlen(devtok));

		/* o setor inicial é o número antes do " + " */
		char *p = strstr(d, " + ");
		if (p == NULL)
			continue;
		while (p > d && p[-1] != ' ')
			p--;
		unsigned long long sector = strtoull(p, NULL, 10);
		double t = timestamp(line, ev);
		struct bucket *b = lookup(sector, op);

		if (is_queue) {
			if (n_reqs == cap_reqs) {
				cap_reqs = cap_reqs ? 2 * cap_reqs : 4096;
				reqs = realloc(reqs, cap_reqs * sizeof(*reqs));
				if (reqs == NULL) {
					perror("realloc");
					return 1;
				}
			}
			struct req *r = &reqs[n_reqs];

			r->sector = sector;
			r->op = op;
			r->t_queue = t;
			r->issue_pos = -1;
			r->next = -1;
			if (b->tail >= 0)
				reqs[b->tail].next = n_reqs;
			else
				b->head = n_reqs;
			b->tail = n_reqs;

			if (n_reqs > 0)
				dist_q += dist(sector, last_q);
			last_q = sector;
			n_reqs++;
		} else {
			if (n_issue > 0)
				dist_i += dist(sector, last_i);
			last_i = sector;

			if (b->head >= 0) {
				struct req *r = &reqs[b->head];

				r->t_issue = t;
				r->issue_pos = n_issue;
				b->head = r->next;
				if (b->head < 0)
					b->tail = -1;
			} else {
				unmatched_issue++;  /* chegada fora do rastreamento */
			}
			n_issue++;
		}
	}
	fclose(f);

	/* tempo de espera e deslocamento das requisições pareadas */
	long matched = 0, unmatched_queue = 0;
	long max_disp = 0, max_disp_idx = -1, max_wait_idx = -1;
	double sum_wait = 0, max_wait = 0;

	for (long i = 0; i < n_reqs; i++) {
		struct req *r = &reqs[i];

		if (r->issue_pos < 0) {
			unmatched_queue++;
			continue;
		}
		double w = r->t_issue - r->t_queue;
		long disp = r->issue_pos - i;

		sum_wait += w;
		if (max_wait_idx < 0 || w > max_wait) {
			max_wait = w;
			max_wait_idx = i;
		}
		if (max_disp_idx < 0 || disp > max_disp) {
			max_disp = disp;
			max_disp_idx = i;
		}
		matched++;
	}

	printf("Dispositivo %s\n", dev);
	printf("Chegada      %8ld requisições, %14llu setores percorridos (FCFS)\n", n_reqs, dist_q);
	printf("Atendimento  %8ld requisições, %14llu setores percorridos\n", n_issue, dist_i);
	if (dist_q > 0)
		printf("Redução:     %.1f%%\n", 100.0 * (1.0 - (double)dist_i / dist_q));
	printf("Pareadas:    %ld (chegadas sem atendimento: %ld, atendimentos sem chegada: %ld)\n",
	       matched, unmatched_queue, unmatched_issue);
	if (matched > 0) {
		struct req *w = &reqs[max_wait_idx], *m = &reqs[max_disp_idx];

		printf("Espera média: %.3f ms\n", 1000.0 * sum_wait / matched);
		printf("Espera máxima: %.3f ms (setor %llu %c, chegada %.6f)\n",
		       1000.0 * max_wait, w->sector, w->op, w->t_queue);
		printf("Deslocamento máximo: %ld posições (setor %llu %c, chegada #%ld, atendimento #%ld)\n",
		       max_disp, m->sector, m->op, max_disp_idx, m->issue_pos);
	}
	printf("Despachos por prazo expirado: %ld\n", expired);

	free(reqs);
	return 0;
}
