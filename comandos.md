

1.
```
echo none > /sys/block/sdb/queue/scheduler

trace-cmd record -o fcfs.dat -b 8192 \
  -e block:block_bio_queue -e block:block_rq_issue \
  disk-test 2097152 10000 30 64 aleatorio

trace-cmd report -i fcfs.dat > fcfs.txt

insmod /lib/modules/6.12.27/updates/sstf.ko queue_size=50 wait_ms=50 deadline_
ms=0

trace-cmd record -o sstf.dat -b 8192 \
   -e block:block_bio_queue -e block:block_rq_issue \
   disk-test 2097152 10000 30 64 aleatorio

trace-cmd report -i sstf.dat > sstf.txt

```

2.
```
echo none > /sys/block/sdb/queue/scheduler

trace-cmd record -o fcfs-seq.dat -b 8192 \
  -e block:block_bio_queue -e block:block_rq_issue \
  disk-test 2097152 10000 0 64 sequencial

trace-cmd report -i fcfs-seq.dat > fcfs-seq.txt

trace-cmd record -o sstf-seq.dat -b 8192 \
  -e block:block_bio_queue -e block:block_rq_issue \
  disk-test 2097152 10000 0 64 sequencial

trace-cmd report -i sstf-seq.dat > sstf-seq.txt

```

3.
```
echo none > /sys/block/sdb/queue/scheduler

rmmod sstf

insmod /lib/modules/6.12.27/updates/sstf.ko queue_size=20 wait_ms=50 deadline_ms=0
echo sstf > /sys/block/sdb/queue/scheduler

trace-cmd record -o sstf-q20.dat -b 8192 \
  -e block:block_bio_queue -e block:block_rq_issue \
  disk-test 2097152 10000 0 128 aleatorio

trace-cmd report -i sstf-q20.dat > sstf-q20.txt


echo none > /sys/block/sdb/queue/scheduler

rmmod sstf
insmod /lib/modules/6.12.27/updates/sstf.ko queue_size=100 wait_ms=50 deadline_ms=0
echo sstf > /sys/block/sdb/queue/scheduler

trace-cmd record -o sstf-q100.dat -b 8192 \
  -e block:block_bio_queue -e block:block_rq_issue \
  disk-test 2097152 10000 0 128 aleatorio
trace-cmd report -i sstf-q100.dat > sstf-q100.txt
```

4.
```
echo none > /sys/block/sdb/queue/scheduler
rmmod sstf
insmod /lib/modules/6.12.27/updates/sstf.ko queue_size=100 wait_ms=20 deadline_ms=0
echo sstf > /sys/block/sdb/queue/scheduler

trace-cmd record -o sstf-w20.dat -b 8192 \
  -e block:block_bio_queue -e block:block_rq_issue \
  disk-test 2097152 10000 0 64 aleatorio
trace-cmd report -i sstf-w20.dat > sstf-w20.txt

echo none > /sys/block/sdb/queue/scheduler
rmmod sstf
insmod /lib/modules/6.12.27/updates/sstf.ko queue_size=100 wait_ms=100 deadline_ms=0
echo sstf > /sys/block/sdb/queue/scheduler

trace-cmd record -o sstf-w100.dat -b 8192 \
  -e block:block_bio_queue -e block:block_rq_issue \
  disk-test 2097152 10000 0 64 aleatorio
trace-cmd report -i sstf-w100.dat > sstf-w100.txt

```

5.
```
adicionar -drive file=sdb.bin,if=ide,index=1,throttling.iops-total=200 no qemu

echo none > /sys/block/sdb/queue/scheduler
rmmod sstf
insmod /lib/modules/6.12.27/updates/sstf.ko queue_size=50 wait_ms=50 deadline_ms=0

echo none > /sys/block/sdb/queue/scheduler
trace-cmd record -o none.dat -b 8192 -e block:block_bio_queue -e block:block_rq_issue \
  disk-test 2097152 10000 0 64 aleatorio
trace-cmd report -i none.dat > none.txt

echo mq-deadline > /sys/block/sdb/queue/scheduler
trace-cmd record -o mq-deadline.dat -b 8192 -e block:block_bio_queue -e block:block_rq_issue \
  disk-test 2097152 10000 0 64 aleatorio
trace-cmd report -i mq-deadline.dat > mq-deadline.txt

echo kyber > /sys/block/sdb/queue/scheduler
trace-cmd record -o kyber.dat -b 8192 -e block:block_bio_queue -e block:block_rq_issue \
  disk-test 2097152 10000 0 64 aleatorio
trace-cmd report -i kyber.dat > kyber.txt

echo sstf > /sys/block/sdb/queue/scheduler
trace-cmd record -o sstf.dat -b 8192 -e block:block_bio_queue -e block:block_rq_issue \
  disk-test 2097152 10000 0 64 aleatorio
trace-cmd report -i sstf.dat > sstf.txt

```

6.
```
echo none > /sys/block/sdb/queue/scheduler
rmmod sstf  # se já estiver carregado
insmod /lib/modules/6.12.27/updates/sstf.ko queue_size=100 wait_ms=50 deadline_ms=0
echo sstf > /sys/block/sdb/queue/scheduler

trace-cmd record -o sstf-puro.dat -b 8192 \
  -e block:block_bio_queue \
  -e block:block_rq_insert \
  -e block:block_rq_issue \
  disk-test 2097152 10000 0 64 aleatorio
trace-cmd report -i sstf-puro.dat > sstf-puro.txt

echo none > /sys/block/sdb/queue/scheduler
rmmod sstf
insmod /lib/modules/6.12.27/updates/sstf.ko queue_size=100 wait_ms=50 deadline_ms=20
echo sstf > /sys/block/sdb/queue/scheduler

trace-cmd record -o sstf-prazo20.dat -b 8192 \
  -e block:block_bio_queue \
  -e block:block_rq_insert \
  -e block:block_rq_issue \
  disk-test 2097152 10000 0 64 aleatorio
trace-cmd report -i sstf-prazo20.dat > sstf-prazo20.txt

echo none > /sys/block/sdb/queue/scheduler
rmmod sstf
insmod /lib/modules/6.12.27/updates/sstf.ko queue_size=100 wait_ms=50 deadline_ms=100
echo sstf > /sys/block/sdb/queue/scheduler

trace-cmd record -o sstf-prazo100.dat -b 8192 \
  -e block:block_bio_queue \
  -e block:block_rq_insert \
  -e block:block_rq_issue \
  disk-test 2097152 10000 0 64 aleatorio
trace-cmd report -i sstf-prazo100.dat > sstf-prazo100.txt

echo mq-deadline > /sys/block/sdb/queue/scheduler

trace-cmd record -o mq-deadline.dat -b 8192 \
  -e block:block_bio_queue \
  -e block:block_rq_insert \
  -e block:block_rq_issue \
  disk-test 2097152 10000 0 64 aleatorio
trace-cmd report -i mq-deadline.dat > mq-deadline.txt

```

mover arquivos pro host:
```
debugfs -R "rdump /root traces_vm" /workspaces/LabSisop-2026-1/buildroot-2025.02.16/output/images/rootfs.ext2
```
