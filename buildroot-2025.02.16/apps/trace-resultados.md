## Comandos que rodei

```sh
trace-cmd record \
    -e exceptions:page_fault_user \
    -e kmem:mm_page_alloc \
    -F paging-test lazy 32

trace-cmd report | grep -c 'paging-test.*page_fault_user'
trace-cmd report | grep -c 'paging-test.*mm_page_alloc'
```
```sh
trace-cmd record \
    -e exceptions:page_fault_user \
    -e kmem:mm_page_alloc \
    -F paging-test populate 32

trace-cmd report | grep -c 'paging-test.*page_fault_user'
trace-cmd report | grep -c 'paging-test.*mm_page_alloc'
```

### Resultado

| Execução | Evento | Quantidade de eventos | Faltas via getrusage() |
|---|---|---:|---:|
| lazy | page_fault_user | 8243 | 8192 |
| lazy | mm_page_alloc | 8239 | 8192 |
| populate | page_fault_user | 51 | 8192 |
| populate | mm_page_alloc | 8234 | 8192 |

No modo `populate`, as páginas são carregadas durante o `mmap()`, por causa da flag `MAP_POPULATE`. Assim, embora `getrusage()` contabilize 8192 faltas menores, o rastreamento registra somente 51 eventos `page_fault_user`, pois a população das páginas é realizada pelo kernel sem gerar uma exceção de falta de página em modo usuário para cada página. 

No modo `lazy`, por outro lado, as páginas são carregadas sob demanda durante o acesso, gerando eventos `page_fault_user` e alocações físicas.

### Rastreio das huge pages

Saída:
```text
CPU0 data recorded at offset=0x128000
    4096 bytes in size
```

rodei `trace-cmd report | grep 'mm_page_alloc'`
com isso, vi que as huge pages sendo alocadas usavam order=10, o que quer dizer que eram alocações de 4MB

daí rodo `trace-cmd report | grep 'mm_page_alloc' | grep -c 'order=10'`

foram um total de 8 eventos gravados

paging-test huge 32 quase não gera eventos mm_page_alloc porque, como visto agora, a maior parte das alocações acontece ao reservar as huge pages, o programa que roda só usa essas paginas já alocadas.

### OOM

o primeiro mm_vmscan_direct_reclaim_begin rodou em 1183.522132, já o mark_victim ocorreu em 1194.939349.
uma diferença bem grande, de 11.417217s.

ao ser eliminado, paging-test usava:
`total-vm=105132kB anon-rss=73216kB file-rss:56kB shmem-rss:0kB`
enquanto `grep MemTotal /proc/meminfo` retorna:
`MemTotal:         116508 kB`
ou seja, paging-test chegou a usar em torno de 60% da memória total
a sequência de eventos demonstra que o kernel primeiro tentou recuperar memória por meio do kswapd e, posteriormente, por direct reclaim. como essas tentativas não foram suficientes para atender às solicitações de memória, o OOM killer selecionou o paging-test como vítima.
