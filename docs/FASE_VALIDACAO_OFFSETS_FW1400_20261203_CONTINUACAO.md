# FASE — Validação estática dos offsets FW 1400 contra o dump — CONTINUAÇÃO: kernel_map 0x22D1D50

Data: 2026-12-03/04 (continuação da fase de 2026-12-03)
Alvo: PS4 Slim CUH-2015A, Belize B0, FW 14.00
Autor: Muse (agente de validação estática)
Natureza: somente validação estática e relatório. Nenhum código de produção
foi editado, nenhum payload/PKG foi gerado, nenhum teste em hardware foi
feito. O gate fail-closed de PS4_14_00 NÃO foi removido.
Arquivo anterior: `FASE_VALIDACAO_OFFSETS_FW1400_20261203.md` — lido antes
de qualquer trabalho e NÃO sobrescrito (SHA256 `7a17b3f3e19be20fbd2a7428181af6e4f82394d429e1ab240842932f471b95ff`,
mtime 2026-12-03 23:41, inalterado; ver §11).
Este arquivo é a continuação solicitada: fecha o único item PENDENTE
daquele relatório (`kernel_map` 0x22D1D50) e re-verifica
`kmem_alloc_contig` 0x24D780 e `kmem_free` 0x466710.

## Veredito em uma linha

| Item | Veredito anterior (2026-12-03) | Veredito desta continuação |
|---|---|---|
| `kernel_map` 0x22D1D50 | PENDENTE (confiança moderada) | **PASS — confiança alta** (identificação estática; ver §10 para o residual de runtime, que é da mesma classe dos demais offsets já PASS) |
| `kmem_alloc_contig` 0x24D780 | PASS (contexto adicional) | **PASS — confirmado novamente** (wrapper, §7) |
| `kmem_free` 0x466710 | PASS (contexto adicional) | **PASS — confirmado novamente** (wrapper, §7) |
| Demais 6 offsets da entrada 1400 | PASS | Não revalidados aqui; nada nesta fase os contradiz |

## 1. Fontes

### 1.1 Dump revalidado

- Caminho: `/mnt/c/Users/<usuario>/Desktop/projeto do meu pai/14.00/kernel.bin`
- Tamanho: 44.040.192 bytes
- SHA256: `8a47e42986021abf81f557ee3af908ce8ca01d196917e8c0eba182c570351b17`
  — conferido novamente nesta fase, antes de qualquer leitura, e
  re-afirmado dentro de cada script (`assert` contra o hash esperado).
- Convenção: offset de arquivo = offset do kernel (mesma do relatório anterior).

### 1.2 Entrada 1400 (inalterada)

```c
{ 1400, 0x1c0, 0x2E07C0, 0x466540, 0x22D1D50, 0x46660C, 0x466614, 0x3A2E40 }
```

`fw_offsets.h:52` (integração), idêntica à cópia limpa v25.2. Hashes de
produção conferidos após o trabalho — ver §11.

## 2. Método

Pergunta a responder: o endereço 0x22D1D50 é a variável global
`kernel_map` (`vm_map_t *`), ou é outra coisa (tabela de ponteiros,
outro global, copy-paste nunca revalidado)? Um dump estático não prova
o conteúdo em runtime; o que ele pode provar é o **uso**: se o kernel
inteiro trata esse endereço como o mapa distinguido — comparando
argumentos de mapa contra ele, atribuindo-lhe um mapa recém-criado,
carregando-o como 1º argumento das funções de alocação — então a
identificação é a mesma que o código-fonte do loader assume, e nenhuma
referência contraditória pode existir sem ser vista. Foi exatamente
isso que se buscou: **todas** as referências RIP-relativas ao endereço,
em todo o dump, não uma amostra.

### 2.1 Quatro métodos independentes (convergentes)

| Método | O que faz | Resultado |
|---|---|---|
| M1 — scan por âncora ModRM | Python (só stdlib): ancora em todo byte ModRM com `mod==00, r/m==101` (RIP-relativo), tenta inícios de instrução em `[j-5, j-1]` (até 2 prefixos legados + REX + opcode 0F + ModRM + disp32), alvo `= next_ip + disp32` | 303 candidatos brutos |
| M2 — busca crua de disp32 | Para cada âncora `j`, o disp32 que atingiria o alvo é `TARGET-(j+5)`; compara os bytes crus e re-parseia | 303 candidatos, **conjunto idêntico a M1** (diferença simétrica vazia) |
| M3 — validação por objdump + resolução de shadow-parse | Cada candidato re-checado com `objdump -D -b binary -m i386:x86-64 --start-address=<cand>`: a 1ª instrução tem de trazer o comentário `# 0x22d1d50`. Cada instrução real gera 2 parses (com/sem o byte REX: ex. `48 8D 05..` vs `8D 05..`), que partilham o mesmo byte ModRM — agrupados por âncora ModRM e resolvidos para **um** início verdadeiro por fluxo linear a partir do `ret`/`int3` anterior; fallback: parse REX.W | **151 instruções distintas confirmadas, 0 grupos rejeitados** |
| M4 — grep de objdump linear do arquivo inteiro | `objdump -D` de todo o dump pipado para `grep '# 0x22d1d50'` (decodificador independente do meu parser) | **151 endereços distintos** — conjunto idêntico ao de M3 após 1 correção (ver §2.2) |

Ferramentas: `python3` 3.12 (só stdlib) + GNU `objdump`. Não há
`capstone` nem `pip` neste WSL — por isso o `objdump` é o validador,
e o grep linear (M4) é o controlo independente do parser Python.

### 2.2 Dois erros encontrados e corrigidos (documentados, não escondidos)

1. **Bug da string de comentário (run 1 do scan).** O primeiro run do
   script procurava `"# 22d1d50"` no output do objdump, mas o objdump
   imprime `"# 0x22d1d50"` (com `0x`). Resultado: 303/303 candidatos
   "rejeitados" e `confirmed: 0` — o que contradizia M1/M2 e denunciou
   o bug. O `scan_kernel_map_refs_fw1400.json` em disco é esse output
   da run 1 (M1/M2 válidos, validação errada) e fica marcado como
   **substituído**; a validação autoritativa é `validate_m3_out.json`.
2. **Shadow-parse resolvido errado em 1 de 151 grupos (0x55da7f).**
   O `flow_start` caiu dentro de um imediato (`0x55da72`, dentro do
   `cmp $0x1dc000,%r13` em 0x55da76), o fluxo desalinhou e escolheu o
   shadow `0x55da80` (`8d 05`, LEA 32-bit `%eax`) em vez do verdadeiro
   `0x55da7f` (`48 8d 05`, LEA 64-bit `%rax`). O grep linear (M4)
   continha 0x55da7f e não 0x55da80; a janela a partir de 0x55da60
   confirma 0x55da7f, seguido de `mov (%rax),%rdi; call 0x466710`
   (kmem_free). Registro corrigido em `validate_m3_out.json` com nota
   de correção. A contagem (151) e a classificação (LEA) não mudam;
   a lição de método fica: fronteira `ret`/`int3` pode cair dentro de
   imediato — o cruzamento com M4 é o desempate correto.

### 2.3 Limitações honestas do método

- O SSH WSL caiu repetidamente com *broken pipe* em comandos longos
  (mesma flacidez registrada no relatório anterior, §6). O script
  completo (`scan_kernel_map_refs_fw1400.py`) **não completou M3
  numa única execução** nas runs 2/3 (o processo morria em M3 quando
  a sessão SSH que o lançou terminava). O trabalho foi concluído sem
  perda: M1/M2 vieram da run 1 (completa) e M3 foi executado pelo
  validador standalone `validate_m3.py`, que reutiliza os 303
  candidatos da run 1 e completou (151/151 confirmados). Nada foi
  inferido a partir de execução parcial.
- O classificador de LEA olha 6 instruções à frente; 26 casos
  precisaram de janela maior (14 instruções / 0x200 bytes / alvo de
  salto) — todos resolvidos, ver §5. Nenhum caso ficou sem
  classificação final.
- O `func_start_est` (último prólogo `push %rbp; mov %rsp,%rbp` na
  janela de 0x80 bytes) só cobre 56/151 refs — funções longas. Os
  inícios de função citados neste relatório foram confirmados por
  disassembly dirigido, não por essa estimativa.

## 3. Resultado central — todas as referências a 0x22D1D50

**151 instruções distintas** referenciam 0x22D1D50 por RIP-relativo,
em todo o dump (mín. 0x9fb2, máx. 0x677377; espalhadas pelos 7 buckets
de 1 MB do arquivo — 11/12/22/19/44/40/3 — e não concentradas no
cluster do alocador: só 9 caem em 0x466000–0x467400). É o padrão de um
global usado pelo kernel inteiro, não um artefacto de uma função.

| Mnemónico | Qtd. | Forma | Uso (resumo) |
|---|---|---|---|
| `lea` | 142 | `lea kernel_map,%reg` (48/4C 8D) | Carrega **o endereço da variável**; em **142/142** casos o endereço é dereferenciado depois como `*kernel_map` (ver §5) |
| `cmp` | 5 | `cmp %reg, kernel_map` (48/4C 39) | Compara o **argumento mapa** da função com o **conteúdo** de `kernel_map` (ver §4) |
| `mov` | 4 | `mov kernel_map,%rdi` (×3); `mov %rbx,kernel_map` (×1) | Carrega `*kernel_map` como 1º argumento; **atribui** um mapa recém-criado a `kernel_map` (ver §4) |

- Zero referências contraditórias: nenhum uso como string, contador,
  endereço aritmético, ou tipo incompatível com `vm_map_t *`.
- Busca crua do valor LE32 `0x022D1D50` em todo o arquivo: **0
  ocorrências** — não há entrada absoluta/tabela com esse valor; o
  acesso é só RIP-relativo, como esperado para um global de kernel.
- Qwords em 0x22D1D50 (reconfirmados): `0xffffc80c04000000`,
  `0xffffc80c04000198`, `0xffffc80c0423c198`, `0xffffc80c0423c4c8`,
  `0xffffc80c0423c000`, `0xffffff800f1c8000`, `0x0`, `0x0` — ponteiros
  canónicos, alinhados, da mesma faixa dos vizinhos.

## 4. As 9 referências diretas (CMP + MOV) — todas coerentes com vm_map_t

### 4.1 Os 5 CMP — o idioma `map == kernel_map ? 0x40000 : 0`

| Endereço | Instrução | Função / contexto | O que prova |
|---|---|---|---|
| 0x466441 | `cmp %rdi, kernel_map` | Função em 0x466400 (irmã de `kmem_alloc`: 2 args mapa+tamanho, arredonda p/ página) | Compara o arg mapa (`%rdi`) com `*kernel_map`; `sete; shl $0x12` → flag **0x40000** se igual; `or $0x4`; chama 0x2fafa0 |
| 0x4664e4 | `cmp %rdi, kernel_map` | Mesma função 0x466400, 2º sítio de chamada | Mesmo idioma, 2ª vez na mesma função |
| 0x466592 | `cmp %r14, kernel_map` | `kmem_alloc` 0x466540 (`%r14` = arg mapa salvo) | 1ª comparação; `cmovne` escolhe o tamanho a pedir a 0x2fabe0 |
| 0x4665e8 | `cmp %r14, kernel_map` | `kmem_alloc` 0x466540 | 2ª comparação; `sete; shl $0x12` → flag **0x40000**, empilhada como argumento de `call 0x2f8d20` |
| 0x466b3b | `cmp %r12, kernel_map` | Função em 0x466af0 (`%r12` = arg mapa; mesma forma: arredonda, `sete; shl $0x12`, `call 0x2f8d20`) | 3ª função com o mesmo idioma |

O mesmo teste (`arg == *kernel_map` → bit 0x40000) em **3 funções
distintas** (0x466400, `kmem_alloc` 0x466540, 0x466af0) é a assinatura
do mapa distinguido do kernel: o código precisa de saber se o mapa
pedido é o `kernel_map` para escolher flags/caminho. Um global
qualquer não seria comparado assim, três vezes, com o mesmo idioma.

### 4.2 Os 4 MOV

| Endereço | Instrução | Função / contexto | O que prova |
|---|---|---|---|
| 0x46716c | `mov %rbx, kernel_map` | Função em **0x4670f0** (prólogo `push %rbp; mov %rsp,%rbp`, confirmado) | **Atribuição**: `%rbx` é o mapa acabado de criar (`call 0x2f84d0` → `movb $1,0x11a(%rax)` → `%rbx=%rax`) e é **guardado em `kernel_map`**. É a criação do mapa — `vm_map_init` — a escrever no global. Depois chama 0x2f8d20 com o mapa em `%rdi` |
| 0x4671b2 | `mov kernel_map,%rdi` | Mesma função 0x4670f0, logo após a atribuição | Carrega `*kernel_map` como 1º arg; a seguir `mov 0x20(%rdi),%rax` — dereferencia o campo **+0x20** do `vm_map_t` |
| 0x467231 | `mov kernel_map,%rdi` | Mesma função 0x4670f0 | Mesmo: `mov 0x20(%rdi),%rax`, depois `call 0x2fafa0` |
| 0x4672f7 | `mov kernel_map,%rdi` | Mesma função 0x4670f0 | Carrega `*kernel_map`; `call 0x2fc980`; a seguir `mov %r14, 0x22D1D78` (global vizinho, ver §9) |

## 5. As 142 LEA — todas dereferenciam `*kernel_map`

Classificação pelo que acontece depois do `lea &kernel_map,%reg`
(classificador: `classify_lea.py`; janelas de 6, 14 instruções e
0x200 bytes; `recheck_other.py`):

| Classe | Qtd. | Critério |
|---|---|---|
| DEREF+CALL (janela de 6 instr.) | 70 | `mov (%reg),...` e depois um `call` |
| DEREF (janela de 6 instr.) | 46 | `mov (%reg),...` sem `call` na janela |
| DEREF-LATER (janela de 14 instr.) | 15 | Deref 7–14 instruções depois (setup de `kmem_alloc_contig` e afins) |
| Restantes 11, resolvidos à mão / janela 0x200 | 11 | 0x71e22 e 0x2815b5: deref no **alvo do salto** (`mov (%r13),%rdi; call kmem_alloc/0x4664b0`); 0x5c4ca1: deref logo após o `call` interveniente; 8 restantes: `mov (%reg),%rdi` dentro de 0x200 bytes |
| **Total dereferenciado** | **142/142** | **Nenhum LEA deixa de dereferenciar o endereço** |
| ARG/STORE (endereço passado sem deref) | 0 final | O único caso inicial (0x5c4ca1) era um falso positivo do classificador: o `lea` carrega `&kernel_map` em `%rbx` (callee-saved) para o deref posterior; o `call 0x2bda40` interveniente usa `%rdi` pré-existente, não `%rbx` |

Alvos dos `call` que se seguem ao deref (janela de 6 instruções; 75
chamadas registadas — 70 DEREF+CALL + 5 em que o `call` aparece antes
do fim da janela noutra classe):

| Alvo do `call` | Qtd. | Identificação |
|---|---|---|
| 0x466710 | 44 | **`kmem_free`** — `*kernel_map` como 1º arg |
| 0x466540 | 12 | **`kmem_alloc`** — `*kernel_map` como 1º arg |
| 0x466400 | 4 | Função irmã de `kmem_alloc` (§4.1) |
| 0x300860 | 2 | Alvo do tail-jump de `kmem_free` (o próprio `kmem_free` por outra via) |
| 0x4664b0 | 2 | Função vizinha do alocador |
| 0x573d0 | 2 | `pmap_extract` (`magic.h` 14.00) |
| 0x466730, 0x2ff360, 0x2f7b20, 0x2f79d0, 0x4be020, 0x2bda40, 0x5c5c80, 0x266e70, 0x5c8eb0 | 1 cada | Funções vm/pmap vizinhas |
| + janela alargada (recheck) | 11+ | **`kmem_alloc_contig` 0x24D780** (0x17e7cc, 0x4ad874, 0x4be21e, 0x4cb3b1, 0x4cc22d, 0x516c96, 0x57a357, 0x57aac6, 0x5c4c3c, 0x5c923a, 0x5c92ce, …) |

Isto é o padrão de uso de um `vm_map_t *` global: carregar
`*kernel_map` e passá-lo como mapa às funções de alocação/libertação.
O loader faz exatamente o mesmo (`kernel.c:158,172`,
`main-aio.c:278`) — ver §8.

## 6. Os exemplos mais fortes (para o relatório ao usuário)

1. **A atribuição em `vm_map_init` — 0x46716c.** A função em
   0x4670f0 cria um mapa (`call 0x2f84d0`, marca byte 0x11a) e
   **guarda-o em 0x22D1D50** (`mov %rbx,kernel_map`). Um global que
   recebe um mapa recém-criado na inicialização do VM é o
   `kernel_map`; nenhum outro candidato sobrevive a isto.
2. **Os dois CMP de `kmem_alloc` — 0x466592, 0x4665e8.** O alocador
   que o loader vai chamar compara o seu argumento mapa com
   `*kernel_map` duas vezes e deriva a flag 0x40000 — o mesmo idioma
   em mais duas funções (0x466400, 0x466af0).
3. **`kmem_alloc_contig` chamado com `*kernel_map` — 0x17e7cc.**
   `lea kernel_map,%rax; …; mov (%rax),%rdi; …; call 0x24d780`.
   É literalmente a chamada que `kernel_alloc_contig`
   (`kernel.c:155–158`) faz: `kmem_alloc_contig(*kernel_map, …)`,
   mas executada pelo próprio kernel.
4. **`kmem_free` chamado com `*kernel_map` — 0x55da7f (corrigido).**
   `lea kernel_map,%rax; mov $0x1e0000,%edx; mov (%rax),%rdi;
   call 0x466710`. É a chamada de `kernel_free_contig`
   (`kernel.c:172`): `kmem_free(*kernel_map, addr, size)`. (Este é
   o sítio do shadow-parse corrigido, §2.2.)
5. **O ciclo de alocação — alvo de salto 0x71e83.** O ciclo em
   0x71e22/0x71e83 faz `mov (%r13),%rdi; mov $0x4000,%esi;
   call 0x466540` (`kmem_alloc`) repetidamente, com `%r13 =
   &kernel_map` guardado entre iterações.

## 7. Re-verificação: `kmem_alloc_contig` 0x24D780 e `kmem_free` 0x466710

Disassembly refeito nesta fase (objdump, mesmos bytes do relatório
anterior — nenhuma divergência):

| Função | Prólogo / corpo | Args / retorno | Veredito |
|---|---|---|---|
| `kmem_alloc_contig` 0x24D780 | `55 48 89 e5` (`push %rbp; mov %rsp,%rbp`); `movsbl 0x18(%rbp),%eax`; rearranja 9 args (`r9→r10, r8→r9, rcx→r8, edx→ecx, rsi→rdx, xor esi,esi`, empilha `rax`, `0x10(%rbp)`, `r10`); `call 0x24d7b0`; `add $0x20,%rsp; pop %rbp; ret` em 0x24D7AC (0x2D bytes) | 9 args (map, size, flags, low, high, align, boundary, memattr, …), retorna ptr; wrapper da função real em 0x24D7B0 (que começa com o seu próprio prólogo e faz `lea 0x275cea0` + `mov (%rax),%rax`) | **PASS** — wrapper, distinto de `kmem_alloc` |
| `kmem_free` 0x466710 | `55 48 89 e5`; `lea 0x3fff(%rsi,%rdx,1),%rdx; and $~0x3fff,%rsi; and $~0x3fff,%rdx` (arredonda addr p/ baixo e size p/ cima, página 0x4000); `pop %rbp; jmp 0x300860` (tail-call, sem `ret` próprio) — 0x1C bytes | 3 args (map, addr, size), `void`; wrapper/tail-call para 0x300860 | **PASS** — wrapper, distinto de `kmem_alloc` |
| `kmem_alloc` 0x466540 (controlo) | Função completa 0x466540–0x466710 (0x1D0 bytes), `ret` em 0x466660; 2 args (map, size), arredonda size (`add $0x3fff; and ~0x3fff`), compara o mapa com `kernel_map` 2× (§4.1) | Retorna o endereço alocado | **PASS** (já era) — função real, não wrapper; os três são entidades distintas |

## 8. Referências a 0x22D1D50 em `magic.h` / `kernel.c` / `main-aio.c` — sem contradição

- `magic.h`: `kern_off_kernel_map 0x22d1d50` / `0x22D1D50` em **8
  secções** — PS4_11_50 (:480), 12_00 (:516), 12_50 (:552),
  13_00 (:587), 13_02 (:623), 13_50 (:658), 13_52 (:693),
  14_00 (:729). (O bloco 14.00, `:714–721`, traz ainda
  `kern_off_kmem_alloc_contig 0x24D780` e `kern_off_kmem_free
  0x466710`, coerentes com §7; e `kern_off_copyin 0x2BDA40` —
  relevante para a nota sobre 0x5c4ca1 no §5: o `call 0x2bda40`
  ali usa `%rdi` pré-existente, não o `%rbx` do LEA.)
- `fw_offsets.h`: `kernel_map 0x22D1D50` nas entradas 1150, 1200,
  1250, 1300, 1302, 1350, 1352 e 1400 (`:45–52`) — valor congelado
  desde 11.50 enquanto os vizinhos se deslocaram +0x2B0 (ver
  relatório anterior, §4). A repetição, isolada, não provaria
  nada; combinada com §3–§6, é coerência, não copy-paste cego.
- `main-aio.c:274–279`: `kernel_map = kernel_base + g_fw->kernel_map`
  e `kmem_alloc(*(unsigned long long *)kernel_map, tamanho)` —
  dereferencia os 8 bytes e passa-os como mapa. É exatamente o que
  o kernel faz em 0xac282, 0x71e9a, 0x51b38b, etc. (§5).
- `ps4-kexec-common/kernel.c:120`: `RESOLVE(kernel_map)` obrigatório;
  `:155–158`: `kmem_alloc_contig(*kern.kernel_map, size, …)`;
  `:172`: `kern.kmem_free(*kern.kernel_map, addr, size)`. O kernel
  executa as mesmas duas chamadas com o mesmo endereço (§6, itens
  3 e 4). **Nenhuma** ocorrência em `magic.h`, `kernel.c` ou
  `main-aio.c` usa 0x22D1D50 para outro fim.

## 9. Vizinhos de 0x22D1D50 — nuance registada, não contradição

O dump mostra outros globais de mapa adjacentes, e o código
distingue-os cuidadosamente — o que reforça, e não enfraquece,
que 0x22D1D50 é **o** `kernel_map`:

- `0x22D1D58` (= kernel_map+8): `lea 0x22d1d58,%rcx; mov %rax,(%rcx)`
  em 0x9fd5 — outro global de mapa recebe outro valor. Os 5 CMP
  (§4.1) testam **0x22D1D50**, não 0x22D1D58.
- `0x22D1D78` (= kernel_map+0x28): `mov %r14, 0x22D1D78` em
  0x467318 — escrita noutro global vizinho, na mesma função
  `vm_map_init` que escreve `kernel_map` em 0x46716c.
- Os campos do `vm_map_t` acedidos via `*kernel_map` são +0x20
  (0x4671b2, 0x467231, 0x466426, 0x4664da — `mov 0x20(%rdi),%rax`)
  e +0x28 (0x3c9a8: `cmp 0x28(%rdi),%rbx`), coerentes com
  `vm_map_t` (o +0x20 é o campo acedido por `kmem_alloc`,
  `kmem_free` 0x466730 e vizinhos logo no início).
- A objeção do relatório anterior ("valor redondo demais",
  `0xffffc80c04000000`): o valor é a base da alocação da struct
  do mapa — e é **escrito** pelo kernel em 0x46716c, pelo que a
  sua forma "redonda" no dump estático é a da alocação, não
  evidência contra. A vizinhança (`0x…0198`, `0x…c198`, …) são
  outros mapas/structs da mesma arena.

## 10. Veredito final — `kernel_map` 0x22D1D50: PASS (confiança alta)

**PASS.** A identificação estática está fechada: 0x22D1D50 é o
endereço da variável global `kernel_map` (`vm_map_t *`) do kernel
FW 14.00.

Evidência que fecha o PENDENTE de 2026-12-03 (que se baseava só no
qword e na repetição entre firmwares):

1. **151 referências RIP-relativas confirmadas por 3 métodos
   independentes** (M1=M2=303 brutos → 151 distintas; M4 linear
   idêntico após 1 correção), **0 contraditórias**.
2. **Atribuição na inicialização**: `vm_map_init` (0x4670f0)
   guarda um mapa recém-criado em 0x22D1D50 (0x46716c).
3. **Comparação discriminante**: 5 CMP em 3 funções comparam o
   argumento mapa com `*kernel_map` e derivam a flag 0x40000.
4. **Uso como argumento de mapa**: 142 LEA, **142/142
   dereferenciados** como `*kernel_map`; os `call` seguintes são
   `kmem_free` (44×), `kmem_alloc` (12×), `kmem_alloc_contig`
   (11×+ na janela alargada) — as mesmas chamadas que o loader
   faz com `*kernel_map`.
5. **Fontes independentes coerentes**: `magic.h` (8 secções),
   `fw_offsets.h` (8 entradas), `main-aio.c`, `kernel.c` — nenhuma
   divergência.

**O que este PASS não afirma** (residual explícito, da mesma classe
que o dos outros offsets já PASS): um dump estático não observa o
**conteúdo em runtime** de `*kernel_map` no instante em que o
loader corre. A prova de runtime — executar `kmem_alloc` com
`*kernel_map` e observar uma alocação válida — exige hardware (ou
emulador de sistema completo) e está fora desta tarefa estática;
o gate fail-closed continua a bloquear esse passo até decisão do
usuário. Isto não é um novo PENDENTE: é o limite inerente a
qualquer validação estática, e aplica-se igualmente a `printf`,
`kmem_alloc`, `patch1/2` e `pstate`, já marcados PASS. Se um dia
houver execução, o teste é direto: `kmem_alloc(*kernel_map, 0x4000)`
tem de devolver um ponteiro canónico não-nulo; um `fault` ou um
retorno nulo/lixo reabriria o caso como FAIL.

## 11. O que NÃO foi feito nesta fase

- Nenhum arquivo de produção foi editado, nenhum gate foi removido,
  nenhum payload/PKG foi gerado, nenhuma compilação, instalação ou
  teste em hardware. Console não acessado.
- Hashes de produção conferidos **depois** do trabalho, idênticos a
  `BACKUP_VALIDACAO_OFFSETS_20261203/SHA256_ANTES.txt`:
  `fw_offsets.h 995cc95cf87e2c0efe83d97875f1ddbbb8e757d2bf3ade0a57b1259a568ff20d`,
  `main-aio.c 9c922420f3bbd9e1da662cf31b3383514d3b02ac05388b86c9b17cccc425d0bf`,
  `kernel.bin 8a47e42986021abf81f557ee3af908ce8ca01d196917e8c0eba182c570351b17`.
  (`magic.h 513d35364ef4661116800493b026dec862674225aa57db19c255f12362145043`,
  `ps4-kexec-common/kernel.c f394ac62c24bce2b1580402356be987571dbe4892b1e5baf641de89c4d8af5d0`.)
- Relatório anterior **não sobrescrito** (hash e mtime em §1).
- Escrita nova, só em `EXPERIMENTAL_AUDIT/`: os scripts e
  resultados listados em §12. O `scan_kernel_map_refs_fw1400.json`
  (run 1) fica como registo da run com o bug da §2.2, marcado como
  substituído por `validate_m3_out.json`.
- Itens herdados do relatório anterior e **não** revalidados aqui
  (permanecem como estavam): high inclusivo vs exclusivo do
  allocator; `PAGE_SIZE`/`PAGE_SHIFT`; valor original `0x03` dos
  patches em 1352 (sem dump 1352).

## 12. Artefatos (todos em `.../INTEGRACAO_V252_FW1400_20261130/EXPERIMENTAL_AUDIT/`)

| Arquivo | SHA256 | Conteúdo |
|---|---|---|
| `scan_kernel_map_refs_fw1400.py` | `f8dd54229f2aa5c3e829a12a7674b942b1fb5058fe27ce4324cec5137f7b5646` | Scan M1+M2+M3 (reproduzível; `assert` no SHA256 do dump). M3 tem o bug da §2.2 na run 1 — corrigido no código atual |
| `scan_kernel_map_refs_fw1400.json` | `891d35adaecf9f12e068df791c2e93610b18392550843be6a905708300497bfa` | Output da run 1: M1=M2=303, `confirmed: 0` (bug §2.2). **Substituído** por `validate_m3_out.json`; M1/M2 continuam válidos |
| `validate_m3.py` | `1aeac53cd6c41828462ba6124418adbfa9fb6867c9cc5e708c3e6b0cb183d38d` | Validador standalone M3 (agrupamento por âncora ModRM + fluxo linear + janelas de contexto) |
| `validate_m3_out.json` | `56580eb847ba4f4d519e69358d7a6df1cbfc5c6c4d497e458030343014fde6d8` | **Resultado autoritativo M3**: 151 confirmados, 0 rejeitados, janelas de contexto, correção 0x55da7f aplicada |
| `classify_lea.py` | `ee1fc6ab7b9c2a0edf46a1fed1bc8139911a47d77cd7435b6ca3ba9300c2fa79` | Classificador dos 142 LEA (janela de 6 instr.; inclui o patch 0x55da7f) |
| `classify_lea_out.json` | `70b254625b6b19bfb3f27155221d59678ed7d6c37cdcd7cbcbc31b1039b91428` | Classificação: 70 DEREF+CALL, 46 DEREF, 1 ARG/STORE, 25 OTHER; alvos de `call` |
| `recheck_other.py` | `965e612f0a79f5d216835be4e5a7d2b5ad2c61b52a0c489c008c16455951ca8e` | Re-checagem dos 26 restantes com janela de 14 instr. |
| `recheck_other_out.json` | `beba03cff9eabe8b066eb368fead25c6a8d7f97de3d02949e4c7a8049d6e7270` | 15 DEREF-LATER, 11 STILL-OTHER (resolvidos em §5) |
| `full_objdump_kernelmap_grep.txt` | `25a892d044ad390d15c0e6e0b2d7d1a948a98e5df6e5c531b262e6c767bb4341` | M4: as 151 linhas `# 0x22d1d50` do objdump linear do dump inteiro |
| `scan_kernel_map_refs_fw1400.log`, `classify_lea.log`, `recheck_other.log` | — | Logs de execução (sem hash registado; conteúdo resumido neste relatório) |

Reprodução (no WSL, somente leitura do dump):

```bash
cd '.../INTEGRACAO_V252_FW1400_20261130/EXPERIMENTAL_AUDIT'
python3 scan_kernel_map_refs_fw1400.py '/mnt/c/Users/<usuario>/Desktop/projeto do meu pai/14.00/kernel.bin' scan_kernel_map_refs_fw1400.json
python3 -u validate_m3.py        # validação M3 + janelas de contexto
python3 -u classify_lea.py      # classificação dos 142 LEA
python3 -u recheck_other.py     # janela alargada p/ os 26 restantes
objdump -D -b binary -m i386:x86-64 '/mnt/c/Users/<usuario>/Desktop/projeto do meu pai/14.00/kernel.bin' | grep '# 0x22d1d50'  # M4
```

## 13. Tabela final atualizada — entrada 1400

| Offset | Campo | Status | Confiança |
|---|---|---|---|
| 0x1c0 | xfast_syscall | PASS | Alta |
| 0x2E07C0 | printf_off | PASS | Alta |
| 0x466540 | kmem_alloc | PASS | Alta |
| 0x22D1D50 | kernel_map | **PASS** | **Alta** (identificação estática; residual de runtime em §10) |
| 0x46660C | patch1 | PASS | Alta |
| 0x466614 | patch2 | PASS | Alta |
| 0x3A2E40 | pstate | PASS | Alta |
| 0x24D780 | kmem_alloc_contig (contexto) | PASS | Alta |
| 0x466710 | kmem_free (contexto) | PASS | Alta |

**Resultado: 7 de 7 offsets PASS, 0 PENDENTE, 0 FAIL.** O próximo
passo recomendado continua a ser o do relatório anterior (§8, item
2): tratar o `-120` reconstruindo o `linux.elf` a partir da
`fw_offsets.h` v25.2 com a entrada 1400 — agora sem o bloqueio do
`kernel_map` — mantendo o gate fail-closed e o NO-GO para
hook/payload/instalação/teste em hardware até decisão do usuário.

## Apêndice A — Lista completa das 151 referências RIP-relativas a 0x22D1D50 (ordenadas)

```
0x9fb2, 0x3c9a8, 0x3d039, 0x3d307, 0x565ac, 0x5834f, 0x583a7, 0x6188c, 0x61c2a, 0x71e22, 0xac282, 0x14ae55, 0x14aed9, 0x17e7cc, 0x1abc8b, 0x1ac2b7, 0x1ac4a1, 0x1e23e3, 0x1e2ad5, 0x1e43fe, 0x1e4b41, 0x1ffa56, 0x1ffb01, 0x211da9, 0x2128c8, 0x217424, 0x217e76, 0x217f17, 0x24d373, 0x24d3da, 0x24d725, 0x24d896, 0x24dab7, 0x27ea5c, 0x27eaf0, 0x27eb89, 0x27ed2c, 0x27f9f1, 0x2815b5, 0x281631, 0x285f99, 0x2860db, 0x28edfd, 0x2af9f4, 0x2f93b8, 0x369456, 0x369a67, 0x377497, 0x378847, 0x378992, 0x3a4602, 0x3a46df, 0x3a47b2, 0x3a48a7, 0x3a4ded, 0x3a4fbf, 0x3a5450, 0x3b5d65, 0x3b5f4d, 0x3b6158, 0x3b61bb, 0x3c5f99, 0x3c6049, 0x3c616d, 0x4275c9, 0x427932, 0x42cc16, 0x45624c, 0x466441, 0x4664e4, 0x466592, 0x4665e8, 0x466b3b, 0x46716c, 0x4671b2, 0x467231, 0x4672f7, 0x4ad874, 0x4adc0f, 0x4be21e, 0x4be2d0, 0x4be3b7, 0x4cb3b1, 0x4cb599, 0x4cc179, 0x4cc20d, 0x4cc22d, 0x4cc875, 0x4ccb26, 0x4ce104, 0x4ce2df, 0x4d8eec, 0x4d8f55, 0x4d901c, 0x4d9082, 0x4d9674, 0x4d969d, 0x4da60c, 0x4daf48, 0x4daffb, 0x4db0ae, 0x4db161, 0x4db214, 0x4db4c8, 0x4db51c, 0x4df84f, 0x4dfc97, 0x516c96, 0x519b38, 0x51a50e, 0x51b38b, 0x521959, 0x521a39, 0x521cef, 0x524937, 0x55d92f, 0x55d99f, 0x55da7f, 0x55daef, 0x55e0d8, 0x56d402, 0x56d620, 0x56d648, 0x56d670, 0x56d698, 0x56d6c0, 0x56d6e8, 0x56d710, 0x57a357, 0x57a9e4, 0x57aac6, 0x582e5a, 0x5c4c3c, 0x5c4ca1, 0x5c4eb0, 0x5c4f7d, 0x5c4ff1, 0x5c536f, 0x5c5764, 0x5c58c0, 0x5c923a, 0x5c92ce, 0x5c946e, 0x5cb682, 0x5cb805, 0x5cb8f0, 0x5cbb03, 0x60ae83, 0x60b52b, 0x677377
```

As 9 não-LEA (CMP/MOV) estão detalhadas em §4; as 142 LEA estão
classificadas em §5. O detalhe por endereço (instrução, resolução,
janela de contexto) está em `validate_m3_out.json`; a classificação
por LEA em `classify_lea_out.json` e `recheck_other_out.json`.

