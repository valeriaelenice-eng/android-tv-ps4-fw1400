# FASE — Validação estática dos offsets FW 1400 contra o dump

Data: 2026-12-03
Alvo: PS4 Slim CUH-2015A, Belize B0, FW 14.00
Autor: Muse (assumindo o projeto com autorização total do usuário)
Natureza: somente validação estática e relatório. Nenhum código de produção foi
editado, nenhum payload/PKG foi gerado, nenhum teste em hardware foi feito.
O gate fail-closed de PS4_14_00 NÃO foi removido.

## 1. Fontes e backup

### 1.1 Dump validado

- Caminho: `/mnt/c/Users/<usuario>/Desktop/projeto do meu pai/14.00/kernel.bin`
  (`C:\Users\<usuario>\Desktop\projeto do meu pai\14.00\kernel.bin`)
- Tamanho: 44.040.192 bytes
- SHA256: `8a47e42986021abf81f557ee3af908ce8ca01d196917e8c0eba182c570351b17`
  — conferido novamente nesta fase, antes de qualquer leitura.
- Convenção usada: offset de arquivo = offset do kernel (a mesma usada nas
  auditorias anteriores, ex.: `xxd -s 0x46660c`).

### 1.2 Arquivos de offsets validados

Entrada FW 1400, idêntica nas duas cópias (valores):

```
{ 1400, 0x1c0, 0x2E07C0, 0x466540, 0x22D1D50, 0x46660C, 0x466614, 0x3A2E40 }
```

- `.../Android tv 13/INTEGRACAO_V252_FW1400_20261130/fw_offsets.h`
- `~/android-tv16-dev/01_SOURCE_CLEAN/ps4-linux-loader-v25.2-clean/linux/fw_offsets.h`

As duas cópias são idênticas nos valores; diferem apenas em comentário
(ver §5.1) e em quebra de linha (CRLF vs LF). A entrada 1400 é a linha 52
na cópia limpa v25.2.

### 1.3 Backup (antes de tocar em qualquer arquivo)

Pasta criada nesta fase:

```
.../INTEGRACAO_V252_FW1400_20261130/BACKUP_VALIDACAO_OFFSETS_20261203/
  fw_offsets.h                  (cópia da integração)
  fw_offsets.h.clean-v252       (cópia da fonte limpa v25.2)
  fw_detect.c
  main-aio.c
  SHA256_ANTES.txt
```

SHA256 registrados em `SHA256_ANTES.txt` (antes; nenhum desses arquivos foi
alterado nesta fase, ver §6):

| Arquivo | SHA256 |
|---|---|
| `fw_offsets.h` (integração) | `995cc95cf87e2c0efe83d97875f1ddbbb8e757d2bf3ade0a57b1259a568ff20d` |
| `fw_offsets.h.clean-v252` | `d4dd778917cc3ee027f73b54921f5d696804859355650e1ac4690be6d0ec31bd` |
| `main-aio.c` (integração) | `9c922420f3bbd9e1da662cf31b3383514d3b02ac05388b86c9b17cccc425d0bf` |
| `kernel.bin` (dump FW14.00) | `8a47e42986021abf81f557ee3af908ce8ca01d196917e8c0eba182c570351b17` |

## 2. Método

Para cada offset da entrada 1400: `xxd` (32–64 bytes), `objdump -D -b binary
-m i386:x86-64 --start-address=<off> --stop-address=<off+0x80>` no dump,
e `grep` no código que consome o offset (`main-aio.c`, `fw_detect.c`,
`ps4-kexec-common/kernel.c`, `kernel.h`, `magic.h`).
Comparação de sanidade com a entrada 1352 (deslocamento relativo), com a
ressalva explícita de que só existe dump FW14.00: endereços 1352 lidos
neste dump caem dentro de funções vizinhas e NÃO são bytes de 1352.

Trabalho dividido em três frentes independentes, todas somente-leitura,
consolidadas neste relatório.

## 3. Tabela de validação — entrada 1400

| Offset | Campo | Valor esperado | Bytes no dump | Disassembly / evidência | Status | Confiança |
|---|---|---|---|---|---|---|
| 0x1c0 | xfast_syscall | entrada de syscall | `0f 01 f8 65 48 89 24 25 a8 02 00 00 65 48 8b 24 25 a0 02 00 00 48 81 ec d0 00 00 00 …` | `swapgs; mov %rsp,%gs:0x2a8; mov %gs:0x2a0,%rsp; sub $0xd0,%rsp …` — entrada de syscall x86-64 canônica FreeBSD. Mesmo valor 0x1c0 em todas as versões da tabela. `main-aio.c:258`: só leitura, `kernel_base = get_syscall() - xfast_syscall` (MSR LSTAR 0xC0000082). Nada é escrito em 0x1c0. | PASS | Alta |
| 0x2E07C0 | printf_off | função printf variádica | `55 48 89 e5 53 48 83 ec 58 48 8d 1d d0 c6 47 02 48 89 75 a8 … 48 b8 08 00 00 00 30 00 00 …` | Prólogo `push %rbp; mov %rsp,%rbp; push %rbx; sub $0x58,%rsp`, salva rsi–r9 (varargs), monta va_list, `call 0x2e0830` (vprintf interno, também com prólogo), checagem de stack canary (`jne → call 0x6c8810; ud2`), `ret` em 0x2e0821. Corroborado por `magic.h:715` (`kern_off_printf 0x2E07C0`, bloco `PS4_14_00`). | PASS | Alta |
| 0x466540 | kmem_alloc | função de alocação de 2 args (map, size) → ptr | `55 48 89 e5 41 57 41 56 41 55 41 54 53 48 83 ec 18 4c 8d 2d 48 69 2f 02 48 81 fe ff 7f ff ff 49 8b 45 00 …` | Função completa 0x466540–0x466710 (0x1D0 bytes), `ret` em 0x466660. 2 args: rdi=map, rsi=size arredondado para página (`add $0x3fff; and ~0x3fff`). Compara o map com `kernel_map` 0x22D1D50 por RIP-relativo duas vezes (0x466592 e 0x4665e8), gera flag 0x40000 quando é o kernel_map, chama 0x2f79d0 / 0x2fabe0 / 0x2f8d20, retorna o endereço alocado. Casa com `main-aio.c:272–279`: `kmem_alloc(kernel_base + g_fw->kmem_alloc)` chamado com 2 args `(*kernel_map, tamanho)`. NÃO é kmem_alloc_contig (8+ args, 0x24D780) nem kmem_free (3 args, void, 0x466710). | PASS | Alta |
| 0x22D1D50 | kernel_map | ponteiro vm_map_t válido, dereferenciado | qwords LE: `0xffffc80c04000000`, `0xffffc80c04000198`, `0xffffc80c0423c198`, `0xffffc80c0423c4c8`, `0xffffc80c0423c000`, `0xffffff800f1c8000`, `0x0`, `0x0` | Região é tabela/área de ponteiros do kernel (vizinhos em 0x22D1D40 também `0xffffc80c04…`). `main-aio.c:275–279` dereferencia os 8 bytes como `*kernel_map` e passa a `kmem_alloc`; `ps4-kexec-common/kernel.c:120` faz `RESOLVE(kernel_map)` obrigatório, `kernel.c:158/172` passa `*kern.kernel_map` a `kmem_alloc_contig`/`kmem_free`. Valor repetido em 1150–1400 em `fw_offsets.h` e em `magic.h` (8 seções), e mudou antes de congelar (1000=0x227BEF8 → 1050=0x22A9250 → 1100=0x21FF130 → 1150–1400=0x22D1D50). | PENDENTE | Moderada |
| 0x46660C | patch1 | byte 0x07 (imediato de `mov $7,%r9d`) | `07 00 00 00 6a 00 50 6a 07 e8 06 27 e9 ff …` (32 bytes a partir de 0x46660C) | Dentro de `kmem_alloc` (+0xCC): `0x46660A: mov $0x7,%r9d` — patch1 é o byte baixo do imediato `07 00 00 00`, meio de instrução, não opcode de branch. `main-aio.c:264` escreve `0x07` aqui sem checar antes. Como o byte já é `0x07`, a escrita é no-op neste dump. | PASS | Alta |
| 0x466614 | patch2 | byte 0x07 (imediato de `push $0x7`) | `07 e8 06 27 e9 ff 48 83 c4 20 85 c0 74 3f …` (32 bytes a partir de 0x466614) | Dentro de `kmem_alloc` (+0xD4): `0x466613: push $0x7` — patch2 é o byte do imediato, meio de instrução. Seguido de `call 0x2f8d20` em 0x466615. Os dois `0x07` são dois argumentos de proteção do mesmo `call`. `main-aio.c:265` escreve `0x07` sem checar; já é `0x07`, no-op. | PASS | Alta |
| 0x3A2E40 | pstate | byte 0x01 (imediato de `mov edi,1` antes de `call set_pstate`) | `01 00 00 00 e8 17 9b 11 00 85 c0 74 10 89 c6 48 8d 3d 08 82 44 00 …` | Disassembly alinhado a partir de 0x3A2E00: `0x3A2E3F: mov $0x1,%edi` (imediato em 0x3A2E40–43), `call 0x4bc960` (= `kern_off_set_pstate` 1400 em `magic.h`), `call 0x2e07c0` (= printf 1400). Escrever `0x03` ali transforma em `set_pstate(3)`, exatamente o uso em `main-aio.c:267`. Região junto de `kern_off_kern_reboot = 0x3A2850` (código de shutdown/reboot). | PASS | Alta |

### Contexto adicional verificado (magic.h, não fw_offsets.h)

| Offset | Campo | Bytes / disassembly | Status | Confiança |
|---|---|---|---|---|
| 0x466710 | kmem_free | `55 48 89 e5 48 8d 94 16 ff 3f 00 00 … pop %rbp; jmp 0x300860` — wrapper de 0x20 bytes, 3 args (map, addr, size), arredonda para página. Assinatura usada em `kernel.c:172` e `kernel.h:73`. | PASS | Alta |
| 0x24D780 | kmem_alloc_contig | `55 48 89 e5 0f be 45 18 4d 89 ca … call 0x24d7b0; ret` — wrapper que rearranja 9 args e chama a função real em 0x24d7b0. Usado em `kernel.c:122,155–157`. | PASS | Alta |

## 4. Comparação 1352 → 1400 (deslocamento)

| Campo | 1352 | 1400 | Δ |
|---|---|---|---|
| printf | 0x2E0510 | 0x2E07C0 | +0x2B0 |
| kmem_alloc | 0x466290 | 0x466540 | +0x2B0 |
| kmem_free | 0x466460 | 0x466710 | +0x2B0 |
| pstate | 0x3A2B90 | 0x3A2E40 | +0x2B0 |
| kernel_map | 0x22D1D50 | 0x22D1D50 | 0 |
| kmem_alloc_contig | 0x24D4F0 | 0x24D780 | +0x290 (outra região) |
| patch1 / patch2 rel. a kmem_alloc | +0xCC / +0xD4 | +0xCC / +0xD4 | idêntico |

Deslocamento uniforme de +0x2B0 (688 bytes) em printf/kmem_alloc/kmem_free/
pstate, com kernel_map inalterado — padrão típico de inserção/remoção de
código antes dessas regiões entre firmwares. Fortemente corroborante.
Os offsets relativos patch1/patch2 (+0xCC/+0xD4) são idênticos em todas as
entradas 1150, 1200, 1250, 1300, 1302, 1350, 1352 e 1400.

## 5. Divergências encontradas — documentadas, NÃO corrigidas em produção

### 5.1 Premissa “patch 0x03 vs 0x07” — CORRIGIDA (a premissa, não o código)

**Não existe `patch1_expected` / `patch2_expected` em `main-aio.c` nem em
`fw_offsets.h`** (grep com zero ocorrências nos dois arquivos, nas duas
cópias). `kernel_main()` (`main-aio.c:264–267`, idêntico nas duas cópias)
não lê os bytes atuais, não compara com `0x03` nem com qualquer valor,
não tem ramo de falha:

```c
*(char *)(kernel_base + g_fw->patch1) = 0x07;
*(char *)(kernel_base + g_fw->patch2) = 0x07;
// pstate set before shutdown (needed for PS4 Pro)
*(char *)(kernel_base + g_fw->pstate)  = 0x03;
```

O único `0x03` é o do **pstate** (linha 267), não dos patches.
Consequências:

- A divergência `0x03 vs 0x07` nos patches **não é crítica e não bloqueia
  `kernel_main()`**: como não há comparação, não há como ela fazê-lo
  falhar; ele prossegue para `kmem_alloc` e o lançamento do kexec.
- Em FW14.00 os dois bytes já são `0x07`, logo a escrita é idempotente.
  Semântica plausível (`vm_prot_t`: 3 = READ|WRITE, 7 = READ|WRITE|EXECUTE)
  — o patch adicionaria EXEC para o blob kexec ser executável; em 1400
  ele já está nesse estado.
- O valor original `0x03` em 1352/1350 **não foi verificado diretamente**
  (não há dump 1352 neste trabalho) — fica PENDENTE por inferência
  estrutural apenas.
- O que de fato bloqueia o boot em FW14.00 são os gates fail-closed
  separados (`kernel_hook_install` recusando hook inline e `sys_kexec`
  com boot desabilitado), independentes destes bytes.
- Recomendação: se for criado um validador de assinatura, registrar para
  1400 `patch1/patch2 = 0x07` (já patchado) e manter `pstate` original
  `0x01 → 0x03` como campo separado. Não “corrigir” o kernel.

### 5.2 Rótulo errado em `fw_offsets.h:14`

O comentário diz `kmem_alloc /* kern_off_kmem_free (alloc entry) */`,
mas o valor `0x466540` **não** é `kmem_free` — `kmem_free` é `0x466710`
(`magic.h:721`, confirmado no dump). Nome do campo e valor estão certos;
só o comentário está mal rotulado. Correção sugerida (só em staging,
não aplicada): corrigir o comentário, não o valor.

### 5.3 Erro cosmético em `magic.h:713`

O bloco 1400 (`#elif defined PS4_14_00`, linha 714) é precedido pelo
comentário `// 12.00 & 12.02` — copy-paste. Os defines em si (linhas
715–721) conferem com `fw_offsets.h` e com o dump.

### 5.4 kernel_map — por que PENDENTE, não PASS

- A favor: qword `0xffffc80c04000000` é ponteiro canônico, não-zero,
  alinhado; vizinhos são ponteiros da mesma faixa; `magic.h` (fonte
  independente) traz o mesmo valor nas 8 seções de 11.50 a 14.00;
  bytes conferem com registros anteriores no PC
  (`LOG_EXECUCAO_CODIGO.txt`, mesmos bytes, mesmo SHA256 do dump).
- Contra: o valor é redondo demais (`…04000000`) para um ponteiro de
  struct típico e a região parece uma tabela de ponteiros; um dump
  estático **não prova** que o valor dereferenciado é um `vm_map_t`
  válido em runtime — só o `kmem_alloc` em execução (ou um dump com
  símbolos) prova. Nada nos bytes contradiz o uso, por isso não é FAIL.
- A repetição idêntica em 8 firmwares é também exatamente o padrão de
  um copy-paste nunca revalidado — a repetição por si só não distingue
  os dois casos; o que a distingue aqui é a corroboração externa
  (`magic.h` + bytes do dump + monotonicidade dos vizinhos).

### 5.5 FW 14.02 — sem alias, fail-closed (confirmado)

`fw_detect.c:158` (`normalize_fw_ver`): 1400 passa inalterado
(`default: return raw_fw`). Não há `case 1402` em `fw_detect.c`,
`fw_offsets.h`, `main-aio.c` ou `magic.h`. Um console em 14.02 cairia
no `default`, procuraria a entrada `1402`, não acharia e o loader
recusaria — fail-closed, não corrupção silenciosa. Não promover 1402.

### 5.6 Divergências herdadas, NÃO revalidadas nesta fase

- **High inclusivo vs exclusivo:** relatório anterior
  (`COMPARACAO_FREEBSD90_ORBIS_FW1400_ALLOCATOR_SMP_20261203.md`)
  documenta que o allocator nativo usa `high` exclusivo
  (`pa+size <= high`) enquanto o chamador experimental tratava como
  inclusivo; correção aplicada só em `EXPERIMENTAL_AUDIT`, não em
  produção. Não foi revalidado nesta fase — permanece pendente.
- **PAGE_SIZE / PAGE_SHIFT:** `PAGE_SIZE=0x4000` (16 KiB) e
  `PAGE_SHIFT=12` coexistem em `kernel.h`; amostragem a cada 4 KiB em
  `kernel_contig_mapping_is_linear` vs granularidade Orbis de 16 KiB.
  Não foi revalidado nesta fase — permanece pendente, sem defeito de
  execução demonstrado.
- Estes dois itens não afetam os vereditos da tabela §3, mas travariam
  etapas posteriores (ver §7).

## 6. O que NÃO foi feito nesta fase

- Nenhum arquivo-fonte, header, assembly, offset, Makefile, dump ou
  payload foi alterado. Hashes em §1.3 continuam válidos; nenhum
  arquivo foi regravado (a única escrita nova é este relatório e a
  pasta de backup).
- Gate fail-closed de PS4_14_00 mantido intacto.
- Nenhuma compilação, linkedição, geração de payload/PKG, instalação
  ou teste em hardware. Console não acessado.
- Busca ampla por `patch*_expected` em toda a árvore do projeto
  falhou por quebra de conexão SSH (broken pipe, sem resultado) em
  uma das frentes — a afirmação de inexistência cobre os dois
  `main-aio.c`, os dois `fw_offsets.h` e o `kernel.c` da integração,
  não todo o PC. Busca ampla por `22D1D50`/`3A2E40` teve a mesma
  limitação (cobre a pasta de integração, não todo o PC).

## 7. Resumo

| Resultado | Quantidade |
|---|---|
| PASS | 6 de 7 offsets da entrada 1400 (xfast, printf, kmem_alloc, patch1, patch2, pstate) |
| PENDENTE | 1 de 7 (kernel_map) |
| FAIL | 0 |

**Validado:** a entrada 1400 em `fw_offsets.h` é coerente com o dump
FW14.00 em 6 de 7 campos, com deslocamento uniforme +0x2B0 em relação
a 1352 e offsets relativos de patch idênticos. Os patches já estão no
estado pós-patch (`0x07`) e a escrita do `kernel_main` é no-op; o
`pstate` muda de fato (`0x01 → 0x03`, `set_pstate(1) → set_pstate(3)`).

**Falhou:** nada nesta fase. A premissa anterior de um gate
`patch*_expected == 0x03` bloqueando `kernel_main` foi refutada no
código — não existe tal verificação.

**Pendente:** `kernel_map` (0x22D1D50) — plausível estaticamente, sem
prova de runtime; valor original `0x03` dos patches em 1352 (sem dump
1352); high inclusivo/exclusivo e PAGE_SIZE/PAGE_SHIFT (herdados,
não revalidados aqui).

## 8. Próximo passo recomendado

1. **Confirmar `kernel_map` sem hardware:** buscar no dump referências
   RIP-relativas a `0x22D1D50` (quem carrega/dereferencia esse endereço
   além de `kmem_alloc`), e cruzar com a disassembly de `kmem_alloc`
   (que já compara o map com esse endereço duas vezes). Se as
   referências forem coerentes com `vm_map_t`, elevar para PASS com
   confiança média-alta; se houver referência contraditória, marcar FAIL.
2. **Só então** tratar o `-120`: reconstruir o `linux.elf` embutido a
   partir da `fw_offsets.h` v25.2 com a entrada 1400 (ou portar o
   desvio hardcoded do candidate ATV13 só para 1400), re-parsear o
   novo `linux.elf` confirmando 21 entradas + sentinela, e rodar os
   testes host. Não copiar o ELF monolítico de `PAYLOADS_PS4_FW1400`
   direto para o PKG.
3. Em paralelo (documental, sem tocar em produção): corrigir os
   comentários de `fw_offsets.h:14` e `magic.h:713` numa cópia de
   staging, e registrar a assinatura esperada para 1400
   (`patch1/patch2 = 0x07`, `pstate` original `0x01`).
4. Manter o gate fail-closed e o NO-GO para hook/payload/instalação/
   teste em hardware até que `kernel_map`, high exclusivo e
   PAGE_SIZE/PAGE_SHIFT estejam fechados com evidência — e só então
   submeter o plano de teste físico ao usuário para aprovação.
