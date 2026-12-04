

## Preparacao no host

```sh
./run-qemu.sh             # casos 1-4: sem limite
./run-qemu.sh limitado    # casos 5-6: 200 IOPS
```

## Preparacao dentro da VM

Execute como `root`. Confirme que `/dev/sdb` e o disco de testes e confira os
schedulers disponiveis. `disk-test` configura `nomerges=2` e `nr_requests=128`
em cada execucao.

```sh
lsblk -o NAME,MAJ:MIN,SIZE
cat /sys/block/sdb/queue/scheduler

mkdir -p /root/traces_vm
TRACE_DIR=/root/traces_vm

reload_sstf() {
  echo none > /sys/block/sdb/queue/scheduler || return 1
  if [ -e /sys/module/sstf ]; then
    rmmod sstf || return 1
  fi
  insmod /lib/modules/6.12.27/updates/sstf.ko \
    queue_size="$1" wait_ms="$2" deadline_ms="$3" || return 1
  echo sstf > /sys/block/sdb/queue/scheduler || return 1
}

capture() {
  name=$1
  shift
  trace-cmd record -o "$TRACE_DIR/$name.dat" -b 8192 \
    -e block:block_bio_queue -e block:block_rq_issue \
    -e ftrace:print -e ftrace:bprint \
    disk-test "$@" || return 1
  trace-cmd report -i "$TRACE_DIR/$name.dat" \
    > "$TRACE_DIR/$name.txt" || return 1
  trace-dist "$TRACE_DIR/$name.txt" 8,16 \
    > "$TRACE_DIR/$name-metricas.txt" || return 1
  cat "$TRACE_DIR/$name-metricas.txt"
}
```

`trace-cmd report` salva o rastreamento completo, incluindo mensagens de
`trace_printk()`. Nao filtre a saida por dispositivo durante a gravacao ou o
`report`; `trace-dist` recebe `8,16` apenas para calcular as metricas do disco
de testes. Confira em cada captura se houve 10.000 chegadas e 10.000
atendimentos pareados.

1.
```
echo none > /sys/block/sdb/queue/scheduler

capture caso1-fcfs 2097152 10000 30 64 aleatorio

reload_sstf 50 50 0

capture caso1-sstf 2097152 10000 30 64 aleatorio

```

2.
```
echo none > /sys/block/sdb/queue/scheduler

capture caso2-fcfs-sequencial 2097152 10000 30 64 sequencial
reload_sstf 50 50 0
capture caso2-sstf-sequencial 2097152 10000 30 64 sequencial

```

3.
```
reload_sstf 20 50 0
capture caso3-fila20 2097152 10000 30 64 aleatorio

reload_sstf 100 50 0
capture caso3-fila100 2097152 10000 30 64 aleatorio
```

4.
```
reload_sstf 50 20 0
capture caso4-timeout20ms 2097152 10000 30 64 aleatorio

reload_sstf 50 100 0
capture caso4-timeout100ms 2097152 10000 30 64 aleatorio

```

5.
```
echo none > /sys/block/sdb/queue/scheduler
capture caso5-none 2097152 10000 30 64 aleatorio

echo mq-deadline > /sys/block/sdb/queue/scheduler
capture caso5-mq-deadline 2097152 10000 30 64 aleatorio

echo kyber > /sys/block/sdb/queue/scheduler
capture caso5-kyber 2097152 10000 30 64 aleatorio

reload_sstf 50 50 0
capture caso5-sstf 2097152 10000 30 64 aleatorio

```

6.
```
reload_sstf 50 50 0
capture caso6-sstf-puro 2097152 10000 30 64 aleatorio

reload_sstf 50 50 500
capture caso6-prazo500ms 2097152 10000 30 64 aleatorio

reload_sstf 50 50 1000
capture caso6-prazo1000ms 2097152 10000 30 64 aleatorio

echo mq-deadline > /sys/block/sdb/queue/scheduler
capture caso6-mq-deadline 2097152 10000 30 64 aleatorio

```

Depois que todas as capturas terminarem, desligue a VM. No host, exporte para
uma pasta nova para nao sobrescrever traces anteriores:

```
cd /workspaces/LabSisop-2026-1/buildroot-2025.02.16
mkdir -p /workspaces/LabSisop-2026-1/traces-t2-run1
debugfs -R "rdump /root/traces_vm /workspaces/LabSisop-2026-1/traces-t2-run1" \
  output/images/rootfs.ext2
```

Os `.dat` sao arquivos intermediarios do `trace-cmd`; inclua no compactado de
entrega apenas os rastreamentos `.txt` e os arquivos `*-metricas.txt`, nao os
`.dat` nem `sdb.bin`. Se algum nome de captura ja existir na VM, use um nome
novo antes de gravar para preservar a captura anterior.
