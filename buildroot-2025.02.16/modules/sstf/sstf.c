
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/blkdev.h>
#include <linux/slab.h>
#include <linux/list.h>
#include <linux/spinlock.h>
#include <linux/hrtimer.h>
#include <linux/ktime.h>
#include <linux/math64.h>

#include "elevator.h"

/* Parametros configurados na carga */
static unsigned int queue_size = 20;
module_param(queue_size, uint, 0444);

static unsigned int wait_ms = 50;
module_param(wait_ms, uint, 0444);

static unsigned int deadline_ms = 500;
module_param(deadline_ms, uint, 0444);

/* Dados do escalonador */
struct sstf_data {
    struct list_head requests;
    spinlock_t lock;

    sector_t head_position;
    unsigned int count;

    bool dispatching;
    u64 batch_start_ns;

    struct hrtimer timer;
    struct blk_mq_hw_ctx *hctx;
};

/* Distancia entre dois setores */
static sector_t sstf_distance(sector_t a, sector_t b)
{
    return a > b ? a - b : b - a;
}

/* Verifica se a requisicao ultrapassou seu prazo */
static bool sstf_deadline_expired(
    struct request *rq,
    u64 now_ns)
{
    u64 elapsed_ns;
    u64 deadline_ns;

    if (deadline_ms == 0)
        return false;

    elapsed_ns = now_ns - rq->fifo_time;
    deadline_ns = (u64)deadline_ms * NSEC_PER_MSEC;

    return elapsed_ns > deadline_ns;
}


/* Chamado quando o tempo de espera termina */
static enum hrtimer_restart sstf_timer_fn(
    struct hrtimer *timer)
{
    struct sstf_data *data =
        container_of(timer, struct sstf_data, timer);

    unsigned long flags;
    struct blk_mq_hw_ctx *hctx = NULL;
    u64 elapsed, limit;

    spin_lock_irqsave(&data->lock, flags);

    if (data->count > 0 && !data->dispatching) {
        elapsed = ktime_get_ns() - data->batch_start_ns;
        limit = (u64)wait_ms * NSEC_PER_MSEC;

        if (elapsed < limit) {
            hrtimer_forward_now(
                timer, ns_to_ktime(limit - elapsed));

            spin_unlock_irqrestore(&data->lock, flags);
            return HRTIMER_RESTART;
        }

        data->dispatching = true;
        hctx = data->hctx;

        trace_printk(
            "sstf inicio timeout pendentes=%u\n",
            data->count);
    }

    spin_unlock_irqrestore(&data->lock, flags);

    if (hctx)
        blk_mq_run_hw_queue(hctx, true);

    return HRTIMER_NORESTART;
}

/* Inicializacao do escalonador */
static int sstf_init_sched(
    struct request_queue *q,
    struct elevator_type *e)
{
    struct elevator_queue *eq;
    struct sstf_data *data;

    eq = elevator_alloc(q, e);
    if (!eq)
        return -ENOMEM;

    data = kzalloc(sizeof(*data), GFP_KERNEL);
    if (!data) {
        kobject_put(&eq->kobj);
        return -ENOMEM;
    }

    INIT_LIST_HEAD(&data->requests);
    spin_lock_init(&data->lock);

    data->head_position = 0;
    data->count = 0;
    data->dispatching = false;
    data->batch_start_ns = 0;
    data->hctx = NULL;

    hrtimer_init(&data->timer, CLOCK_MONOTONIC,
                 HRTIMER_MODE_REL);
    data->timer.function = sstf_timer_fn;

    eq->elevator_data = data;

    blk_queue_flag_set(QUEUE_FLAG_SQ_SCHED, q);
    q->elevator = eq;

    return 0;
}

/* Remocao do escalonador */
static void sstf_exit_sched(struct elevator_queue *e)
{
    struct sstf_data *data = e->elevator_data;

    hrtimer_cancel(&data->timer);
    kfree(data);
}

/* Verifica se o despacho esta liberado */
static bool sstf_has_work(struct blk_mq_hw_ctx *hctx)
{
    struct sstf_data *data =
        hctx->queue->elevator->elevator_data;

    unsigned long flags;
    bool ready;

    spin_lock_irqsave(&data->lock, flags);

    ready = data->dispatching && data->count > 0;

    spin_unlock_irqrestore(&data->lock, flags);

    return ready;
}

/* Adiciona requisicoes a fila */
static void sstf_insert_requests(
    struct blk_mq_hw_ctx *hctx,
    struct list_head *list,
    blk_insert_t flags)
{
    struct sstf_data *data =
        hctx->queue->elevator->elevator_data;

    struct request *rq, *next;
    unsigned long irq_flags;
    bool wake = false;

    spin_lock_irqsave(&data->lock, irq_flags);

    list_for_each_entry_safe(rq, next, list, queuelist) {

        
        if (!data->dispatching) {
            data->batch_start_ns = ktime_get_ns();
            data->hctx = hctx;

            if (wait_ms > 0) {
                hrtimer_start(
                    &data->timer,
                    ms_to_ktime(wait_ms),
                    HRTIMER_MODE_REL);
            }
        }


        list_del_init(&rq->queuelist);

        rq->fifo_time = ktime_get_ns();

        list_add_tail(&rq->queuelist, &data->requests);
        data->count++;
    }

    data->hctx = hctx;

    if (data->count > 0 && !data->dispatching &&
        (data->count >= queue_size || wait_ms == 0)) {

        data->dispatching = true;
        wake = true;

        trace_printk(
            "sstf inicio %s pendentes=%u\n",
            data->count >= queue_size ? "fila_cheia" : "sem_espera",
            data->count);
    }

    if (data->dispatching && data->count > 0)
        wake = true;

    spin_unlock_irqrestore(&data->lock, irq_flags);

    if (wake)
        blk_mq_run_hw_queue(hctx, true);
}

/* Escolhe a requisicao mais proxima */

static struct request *sstf_dispatch_request(
    struct blk_mq_hw_ctx *hctx)
{
    struct sstf_data *data =
        hctx->queue->elevator->elevator_data;

    struct request *rq;
    struct request *best = NULL;
    struct request *oldest;

    sector_t distance;
    sector_t best_distance = 0;
    sector_t position;

    unsigned long flags;
    u64 now_ns;
    u64 waited_ms;

    spin_lock_irqsave(&data->lock, flags);

    if (!data->dispatching ||
        list_empty(&data->requests)) {

        spin_unlock_irqrestore(&data->lock, flags);
        return NULL;
    }

    now_ns = ktime_get_ns();

    /* A primeira requisicao e a mais antiga */
    oldest = list_first_entry(
        &data->requests,
        struct request,
        queuelist
    );

    /* Primeiro verificamos o prazo */
    if (sstf_deadline_expired(oldest, now_ns)) {

        best = oldest;

        waited_ms = div_u64(
            now_ns - oldest->fifo_time,
            NSEC_PER_MSEC
        );

        trace_printk(
            "sstf prazo_expirado setor=%llu espera_ms=%llu\n",
            (unsigned long long)blk_rq_pos(best),
            (unsigned long long)waited_ms
        );

    } else {

        /* Caso contrario, aplicamos SSTF */
        list_for_each_entry(
            rq, &data->requests, queuelist) {

            position = blk_rq_pos(rq);

            distance = sstf_distance(
                position,
                data->head_position
            );

            if (best == NULL ||
                distance < best_distance ||
                (distance == best_distance &&
                 position < blk_rq_pos(best))) {

                best = rq;
                best_distance = distance;
            }
        }
    }

    /* Remover requisicao selecionada */
    list_del_init(&best->queuelist);

    data->count--;

    /* Atualizar posicao do cabecote */
    data->head_position = blk_rq_pos(best);

    /* Encerrar rodada quando a fila esvaziar */
    if (data->count == 0)
        data->dispatching = false;

    spin_unlock_irqrestore(&data->lock, flags);

    return best;
}

/* Chamada quando uma requisicao e concluida */
static void sstf_finish_request(struct request *rq)
{
    return;
}

/* Registro no blk-mq */
static struct elevator_type sstf = {
    .ops = {
        .init_sched = sstf_init_sched,
        .exit_sched = sstf_exit_sched,
        .insert_requests = sstf_insert_requests,
        .dispatch_request = sstf_dispatch_request,
        .has_work = sstf_has_work,
        .finish_request = sstf_finish_request,
    },
    .elevator_name = "sstf",
    .elevator_owner = THIS_MODULE,
};

static int __init sstf_init(void)
{
    if (queue_size == 0 || queue_size > 128)
        return -EINVAL;

    return elv_register(&sstf);
}

static void __exit sstf_exit(void)
{
    elv_unregister(&sstf);
}

module_init(sstf_init);
module_exit(sstf_exit);

MODULE_LICENSE("GPL");
