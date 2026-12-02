# Resultados SWAP

Rodei esses comandos para habilitar swap e ver memória disponível:
```sh
mkswap /dev/sdc
swapon /dev/sdc
free -h
```

resultado:

| type | total | used | free | shared | buff/cache | available |
| -- | --- | -- | --- | --- | -- | --- |
| Mem | 113.8M | 6.8M | 103.1M | 52.0K | 3.9M | 102.7M |
| Swap | 32.0M | 0 | 32.0M |


rodando os mem-tests:
```sh
mem-test-malloc # Resulta em: malloc failure after 3054 MiB
mem-test-read  # Resulta em: mem-test-read invoked oom-killer: gfp_mask=0x140cca(GFP_HIGHUSER_MOVABLE|__GFP_COMP), order=0, oom_score_adj=0
mem-test-write # Resulta em: mem-test-write invoked oom-killer: gfp_mask=0x140cca(GFP_HIGHUSER_MOVABLE|__GFP_COMP), order=0, oom_score_adj=0
```

mudando as opções de overcommit:
```sh
echo 1 > /proc/sys/vm/overcommit_memory
echo 2 > /proc/sys/vm/overcommit_memory
```
resultados:

| cmd | politica | resultado |
| --- | - | ------ |
| mem-test-malloc | 0 | 'malloc failure' |
| mem-test-read | 0 | 'invoked oom-killer' |
| mem-test-write | 0 | 'invoked oom-killer' |
| mem-test-malloc | 1 | 'malloc failure' |
| mem-test-read | 1 | 'invoked oom-killer' |
| mem-test-write | 1 | 'invoked oom-killer' |
| mem-test-malloc | 2 | 'not enough memory for the allocation' |
| mem-test-read | 2 | sem erros |
| mem-test-write | 2 | 'not enough memory for the allocation' |


Aqui posso estar errado, mas achei estranho `mem-test-read` continuar dando falha no malloc, mas investiguei um pouco e esse limite de 3gb parece ser o tamanho máximo de espaço de memória virtual pra esse kernel de 32-bits.

`mem-test-read` e `mem-test-write` continuam dando OOM porque os scripts de fato tentam acessar a memória, então não adianta permitir overcommit

com a politica 2, até o malloc começa a ser restrito, pois ele não pode mais dar overcommit na memória, mesmo sem acessar
write começa a ser restrito por overcommit também, e da falha antes de ser morto pelo OOM-killer
o mais estranho foi com o read, pois ele passa a rodar sem erros, considerei que possa ser o limite hardcoded, depois que fui perceber que o código da malloc até retornar null (limite de commit) e depois escreve sobre o que consegui alocar, ou seja, se eu usar uma politica que não permite overcommit, read não vai dar erro pois ele só vai alocar até seu limite.