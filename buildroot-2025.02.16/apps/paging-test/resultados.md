# Resultados

** Nícolas da Costa Ferreira **

| Execução | Etapa   | Faltas menores | Faltas maiores |
|---|---|---:|---:|
| lazy | inicio  | 77   | 1 |
| lazy | mmap    | 0    | 0 |
| lazy | mlock   | 0    | 0 |
| lazy | acesso  | 8192 | 0 |
| lazy | munmap  | 0    | 0 |
| populate | inicio  | 76 | 0 |
| populate | mmap    | 8192 | 0 |
| populate | mlock   | 0 | 0 |
| populate | acesso  | 0 | 0 |
| populate | munmap   | 0 | 0 |
| mlock | inicio  | 79 | 0 |
| mlock | mmap    | 0 | 0 |
| mlock | mlock   | 8192 | 0 |
| mlock | acesso  | 0 | 0 |
| mlock | munmap  | 0 | 0 |
| file (cache frio) | inicio  | 71 | 4 |
| file (cache frio) | mmap    | 0 | 0 |
| file (cache frio) | mlock   | 0 | 0 |
| file (cache frio) | acesso  | 256 | 130 |
| file (cache frio) | munmap  | 0 | 0 |
| file (cache quente) | inicio  | 74 | 0 |
| file (cache quente) | mmap    | 0 | 0 |
| file (cache quente) | mlock   | 0 | 0 |
| file (cache quente) | acesso  | 257 | 0 |
| file (cache quente) | munmap  | 0 | 0 |
| huge | inicio  | 74 | 0 |
| huge | mmap    | 0 | 0 |
| huge | mlock   | 0 | 0 |
| huge | acesso  | 8 | 0 |
| huge | munmap  | 0 | 0 |

## Em qual etapa ocorrem as faltas nos modos populate e mlock? Por que uma aplicação de tempo real prefere esse comportamento?
No modo populate elas acontecem junto ao mmap, devido a flag `MAP_POPULATE`,
já no modo mlock, as falhas acontecem ao chamar `mlock()`.
Programas de tempo real preferem isso pois assim as page faults se tornam mais previsiveis e fazem elas acontecerem durante a etapa de inicialização, ao invés de deixar uma fault acontecer durante uma função crítica.

## Por que o modo huge gera 8 faltas, e quantas faltas ocorreriam com 32 MiB em páginas grandes de 2 MB (x86_64)?
Por que a huge page cobre uma área de 4096 kB (pelo menos no meu qemu) o que atende várias paginas convencionais de 4kB.
Assim, quando carrego a huge page, é o equivalente a carregar várias paginas de uma vez.
se as huge pages fossem de 2MB, ocorreriam 16 faltas, pois é o numero de paginas preciso pra cobrir 32MB

## Por que o modo file com cache frio gera faltas maiores, e por que o total de faltas é bem menor que o número de páginas?
Com o cache frio, os dados do arquivo não estão presentes no page cache. Assim, o acesso precisa realizar operações de leitura no disco, gerando faltas maiores.
O número total de faltas é menor pois o linux tenta carregar as paginas em um batch por proximidade (não me lembro se é temporal, espacial ou os 2).


## Por que o VmRSS não aumenta no modo huge? Em qual campo de /proc/<pid>/status essa memória aparece? (consulte man 5 proc)
O VmRSS não contabiliza as páginas alocadas por MAP_HUGETLB no RSS convencional, pois elas pertencem a uma categoria especial de memória
Essa memória aparece no campo HugetlbPages de /proc/<pid>/status