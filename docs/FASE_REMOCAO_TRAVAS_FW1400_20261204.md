# FASE — Remoção das travas FW14.00 (2026-12-04)

Data: 2026-12-04
Alvo: PS4 Slim CUH-2015A, Belize B0, FW 14.00 — Android TV 13, loader base v25.2
Decisão: remoção de TODAS as travas por decisão explícita do proprietário,
após aviso dos riscos, registrada nesta fase. Os riscos NÃO foram resolvidos
pela remoção e NÃO são apresentados como resolvidos em lugar nenhum.

## 1. O que foi removido

Backup antes de qualquer edição:
`INTEGRACAO_V252_FW1400_20261130/BACKUP_REMOCAO_TRAVAS_20261204/`
(`prod/`, `staging/`, `android-tv-dev/`, `docs/`,
`SHA256SUMS_BEFORE.txt` / `SHA256SUMS_AFTER.txt`).

10 ocorrências de gate fail-closed, cada padrão conferido exatamente 1 vez
antes de escrever, diffs mínimos, CRLF preservado em todos os arquivos:

| Árvore / arquivo | O que foi removido |
|---|---|
| Produção `ps4-kexec-common/kernel.c` (linhas 184–194) | Gate de `kernel_hook_install` que recusava todo hook inline em FW14.00 |
| Produção `ps4-kexec-common/kexec.c` (linhas 126–133) | Gate de `sys_kexec` que retornava EINVAL antes de GPU, alocação ou hook |
| Staging `EXPERIMENTAL_AUDIT/ps4-kexec-common/kernel.c` (linha 416 + `#endif`) | Exclusão do contexto SMP para FW14.00 |
| Staging `.../kernel.c` (linhas 533–551) | Recusa em `kernel_hook_install_with_commit` para FW14.00 |
| Staging `.../kernel.c` (linhas 678–684) | Recusa em `kernel_hook_remove` para FW14.00 |
| `~/android-tv-dev/linux/ps4-kexec-common/kernel.c` (linha 355 + `#endif`) | Exclusão do contexto SMP para FW14.00 |
| `~/android-tv-dev/.../kernel.c` (linhas 449–461) | Recusa em `kernel_hook_install` para FW14.00 |
| `~/android-tv-dev/.../kernel.c` (linhas 522–528) | Recusa em `kernel_hook_remove` para FW14.00 |
| `main-aio.c` (integração e android-tv-dev) | Nenhum gate FW14 — nada a remover |

Cada remoção deixou um comentário `NOTE 2026-12-04 (owner decision)` no
lugar, citando este relatório e listando os riscos que permanecem.

Correção de erro no meio do trabalho: a primeira passada converteu os dois
arquivos de produção de CRLF para LF (diff gigante). Ambos foram restaurados
do backup e as edições foram refeitas em modo bytes, preservando CRLF. Os
diffs finais são mínimos e exatos. Também foram removidos 4 `#endif` órfãos
que a remoção deixou no fim das funções de install/remove (staging e
android-tv-dev) — sem isso o código não compilaria.

Mantido de propósito: as validações de segurança FW14 do caminho SMP novo no
staging — site ICC, commit atômico obrigatório e span relocável — não são o
gate fail-closed e foram mantidas. O `kernel_hook_install()` simples (commit
NULL) continua recusando FW14 no staging por exigir commit; o caminho usado
por `kexec.c` passa commit, então funciona. A validação
"refusing non-ICC FW14 patch site" permanece no staging.

Verificação: nenhum texto de recusa FW14 restante nos 4 arquivos
(`grep` por fail-closed / refusal retorna 0 ocorrências, fora os comentários
NOTE); `gcc -E` com PS4_14_00 passa nos 3 arquivos principais.

### Discrepância honesta de hashes (registrada, não escondida)

O `SHA256SUMS_AFTER.txt` escrito às 01:44 na rodada anterior confere com os
arquivos de produção (`kernel.c` `5bb0fe78…`, `kexec.c` `8a79320a…`), mas NÃO
confere com os `kernel.c` de staging (`62ec1638…` no arquivo, `3c83774b…`
medido agora) e de android-tv-dev (`220ec039…` no arquivo, `74757cbd…`
medido agora). Os diffs contra o backup BEFORE mostram exatamente as
remoções de gate e nada mais, portanto os arquivos atuais são os
pós-remoção corretos e o arquivo AFTER estava desatualizado para esses dois
arquivos (provavelmente escrito antes da restauração CRLF / limpeza dos
`#endif` órfãos). Hashes finais recomputados e registrados na §6 desta fase;
o arquivo AFTER original foi preservado sem alteração.

## 2. Produção Clang exit 2 — causa identificada e corrigida

O log original se perdeu no restart do WSL (`/tmp` limpo). O build foi
re-rodado e o log capturado em local persistente. A causa NÃO era uma só:
eram 3 defeitos pré-existentes em cadeia, cada um mascarado pelo anterior,
todos no código/Makefiles de produção. Nenhum deles foi introduzido pela
remoção das travas.

### 2.1 `-Wl,...` e `-pie` em CFLAGS — exit 2 no primeiro `-c`

Log: `BUILD_PROD_CLANG_FW14_20261204_RERUN.log`
```
clang: error: -Wl,--no-dynamic-linker,...: 'linker' input unused
[-Werror,-Wunused-command-line-argument]
```
Causa: o Makefile de produção colocava `-pie` e `-Wl,...` em CFLAGS, que
também é usado nos passos `-c`. O Clang com `-Werror` rejeita.
Correção: mesma correção já aplicada no Makefile de staging — `-Wl,...` e
`-pie` movidos de CFLAGS para LDFLAGS, usado só no link de `kexec.elf`;
`-z,noexecstack` mantido no link; `-fPIE` permanece em CFLAGS.
Arquivo: `ps4-kexec-common/Makefile`
`ecbacb3e…` (backup `Makefile.pre_clangfix_20261204.bak`) →
`232d9bc2…` (após mover flags) → `e01e5dd2…` (após §2.3). CRLF preservado,
diff mínimo.

### 2.2 Comparação tautológica em `kernel.c:201` — exit 2 no `kernel.o`

Log: `BUILD_PROD_CLANG_FW14_20261204_FIXED.log`
```
kernel.c:201:36: error: overlapping comparisons always evaluate to true
[-Werror,-Wtautological-overlap-compare]
    if (displacement < -0x80000000 || displacement > 0x7fffffff) {
```
Causa: `displacement` é `s64`, comparado com constantes sem sufixo. O
staging e o android-tv-dev já usam a forma com `LL` no mesmo ponto.
Correção (1 linha, mesma forma já provada nas outras árvores):
`if (displacement < -0x80000000LL || displacement > 0x7fffffffLL) {`
Arquivo: `ps4-kexec-common/kernel.c`
`5bb0fe78…` (backup `kernel.c.pre_clang_ll_20261204.bak`) →
`8243bab0…`. CRLF preservado.

### 2.3 `lretq` rejeitado pelo assembler integrado do Clang — exit 2 em `linux_thunk.S:82`

Log: `BUILD_PROD_CLANG_FW14_20261204_FIXED2.log`
```
linux_thunk.S:82:5: error: invalid instruction mnemonic 'lretq'
```
Causa: o assembler integrado do Clang com `-masm=intel` não aceita o
mnemônico `lretq`; o GNU as aceita. O staging e o android-tv-dev já usam a
forma em bytes no mesmo ponto.
Correção (mesma forma já provada nas outras árvores):
```asm
# LRETQ (REX.W + CB); byte form is accepted by GNU as and LLVM IAS.
.byte 0x48, 0xcb
```
Arquivo: `ps4-kexec-common/linux_thunk.S`
`35cadb3b…` (backup `linux_thunk.S.pre_clang_lretq_20261204.bak`) →
`a977e05b…`. CRLF preservado.
Prova de equivalência de encoding: o `linux_thunk.o` compilado com GCC é
byte-idêntico antes e depois da troca (`cmp` sem diferença), e o `kexec.bin`
GCC permaneceu `c194877a…`.

### 2.4 `memcpy` indefinido no link — exit 1 no link do Clang

Log: `BUILD_PROD_CLANG_FW14_20261204_FIXED3.log`
```
/usr/bin/ld: libkexec.a(linux_boot.o): in function `cpu_quiesce_gate':
linux_boot.c:(.text+0x7b6): undefined reference to `memcpy'
```
Causa: `string.h` define `memcpy` como `static inline` (loop de bytes). O
GCC com `-Os` inlinha todas as chamadas, então nunca precisa do símbolo
externo. O Clang baixa a cópia de tamanho variável em `linux_boot.c:321`
(`memcpy(thunk_copy, &jmp_to_linux, jmp_to_linux_size)`) para uma chamada
externa — e a produção não tinha nenhum `memcpy.o` em SOURCES.
Correção: mesma solução do staging — copiar `memcpy.c` do staging para a
produção (cópia verbatim, SHA256 `e50b5979…` nos dois) e incluí-lo em
SOURCES do Makefile de produção (`acpi.c crc32.c memcpy.c`).
Prova de que a adição é segura para o GCC: o `kexec.bin` GCC permaneceu
`c194877a…` — o `memcpy.o` não é puxado do archive quando nada o referencia.

## 3. Builds de produção pós-remoção — APROVADO

| Build | Resultado | `kexec.bin` SHA256 | `kexec.elf` SHA256 |
|---|---|---|---|
| Produção GCC 13.3.0 | exit 0 | `c194877a…` (15K) | `64b289a6…` |
| Produção Clang 18.1.3 | exit 0 | `ba3610f3…` (21K) | `42a44d7a…` |

Logs persistentes em `EXPERIMENTAL_AUDIT/`:
`BUILD_PROD_GCC_FW14_20261204_FIXED4.log`,
`BUILD_PROD_CLANG_FW14_20261204_FIXED4.log`
(mais `RERUN`, `FIXED`, `FIXED2`, `FIXED3` documentando cada falha
intermediária). GNU_STACK RW nos dois ELFs (`-z,noexecstack` confirmado).
Strings de recusa: 0 ocorrências nos dois binários.
Aviso presente nos dois logs (1 ocorrência cada, do `ld`, pré-existente):
`warning: kexec.elf has a LOAD segment with RWX permissions` — registrado,
não escondido; não é erro.

Staging (carregado da rodada anterior, arquivos inalterados desde então):
GCC `kexec.bin` `e2f2f89c…`, Clang `748ed19d…`, byte-idênticos aos de 03/12.

## 4. Suite host completa pós-remoção — APROVADO, 761/761

`run_fw14_host_only_suite.sh` (staging), GCC e Clang:
- GCC: exit 0, `ALL_FW14_HOST_ONLY_TESTS_PASS`, 761 linhas `PASS`
- Clang: exit 0, `ALL_FW14_HOST_ONLY_TESTS_PASS`, 761 linhas `PASS`
- Logs: `HOST_SUITE_20261204_GATES_REMOVED_GCC.log`,
  `HOST_SUITE_20261204_GATES_REMOVED_CLANG.log` (idênticos salvo o rótulo
  do compilador e um contador diagnóstico `seen=1` vs `seen=2` em um teste;
  ambos PASS)
- Regressão do dump: exit 0, `failures=0`
  (`TEST_DUMP_REGRESSION_20261204_GATES_REMOVED.log`; um aviso avulso
  `file descriptor cannot be a negative integer (-1)` no stderr do harness,
  sem efeito no resultado)

### 4.1 Falhas reais encontradas e corrigidas no caminho (não escondidas)

1. `run_kernel_hook_rip_collector_test.sh` — o bloco final em Python
   afirmava que o hook FW14 "remains blocked"
   (`assert "refusing FW14.00 inline hook" in kernel`). Falhou por desenho
   após a remoção. Aposentado e substituído: agora afirma o comportamento
   novo — recusa FW14 ausente, validação ICC (`refusing non-ICC FW14 patch
   site`) retida, caminho `kernel_hook_install_with_commit` presente, e o
   snapshot RIP continua sem poder autorizar patch posterior. Runner passa
   sozinho e na suite. Backup: `.bak_20261204`
   (`2dc1efac…` → `db76ea97…`).
2. `run_fw14_hook_guard_test.sh` — erro de link: `kernel_hook_remove`
   agora chama `kernel_hook_rendezvous_patch`, que não estava linkado no
   teste (antes o gate compilava esse caminho para fora em FW14). Corrigido
   linkando as TUs reais (`kernel_hook_rendezvous_patch.c`,
   `kernel_hook_rip_collector.c`, `kernel_hook_rip_capture.c`,
   `kernel_hook_rip_capture_entry.S`,
   `kernel_hook_rendezvous_patch_entry.S`) em vez de stub. Passa em GCC e
   Clang standalone. Backup: `.bak_20261204`
   (`12919164…` → `a1cbccaf…`).
3. `run_fw14_failclosed_test.sh` — teste antigo, aposentado por desenho:
   rodado para confirmar, falha com exit 1 como esperado (não encontra as
   strings de recusa). Renomeado para
   `run_fw14_failclosed_test.sh.retired_20261204` (SHA256 `34b3bf2e…`,
   idêntico ao original). Substituído por `run_fw14_gates_removed_test.sh`
   (SHA256 `03f084d0…`), que afirma o comportamento novo: strings de
   recusa ausentes no binário FW14, `sys_kexec` alcança `kernel_alloc_contig`
   / `firmware_extract` / `kernel_hook_install`, `kernel_hook_install`
   alcança `write_protect_disable` / `wbinvd`, e não há retorno EINVAL
   imediato. Resultado: exit 0, PASS
   (`EXPERIMENTAL_AUDIT/TEST_GATES_REMOVED_20261204.log`).
   Referências ao teste antigo existem só em relatórios antigos — histórico
   preservado, sem alteração.

## 5. Arquivos alterados nesta retomada (antes → depois)

| Arquivo | Antes | Depois |
|---|---|---|
| Produção `ps4-kexec-common/Makefile` | `ecbacb3e…` | `e01e5dd2…` |
| Produção `ps4-kexec-common/kernel.c` | `5bb0fe78…` | `8243bab0…` |
| Produção `ps4-kexec-common/linux_thunk.S` | `35cadb3b…` | `a977e05b…` |
| Produção `ps4-kexec-common/memcpy.c` | — (não existia) | `e50b5979…` (cópia verbatim do staging) |
| Staging `.../run_kernel_hook_rip_collector_test.sh` | `2dc1efac…` | `db76ea97…` |
| Staging `.../run_fw14_hook_guard_test.sh` | `12919164…` | `a1cbccaf…` |
| `run_fw14_failclosed_test.sh` | `34b3bf2e…` | aposentado → `.retired_20261204` |
| `run_fw14_gates_removed_test.sh` | — (não existia) | `03f084d0…` (criado) |

Backups das edições desta retomada, ao lado de cada arquivo:
`Makefile.pre_clangfix_20261204.bak`, `kernel.c.pre_clang_ll_20261204.bak`,
`linux_thunk.S.pre_clang_lretq_20261204.bak`,
`run_kernel_hook_rip_collector_test.sh.bak_20261204`,
`run_fw14_hook_guard_test.sh.bak_20261204`.

Intactos e re-verificados: `fw_offsets.h` `995cc95c…`,
`main-aio.c` `9c922420…`, dump `14.00/kernel.bin` (44.040.192 bytes,
SHA256 `8a47e42986021abf81f557ee3af908ce8ca01d196917e8c0eba182c570351b17`).

## 6. O que ficou pendente

- Prova de runtime do `kernel_map` — continua pendente; exige hardware,
  bloqueada pelo gate (agora removido no código, mas o teste em hardware
  continua exigindo decisão específica do usuário).
- Suporte real a espaços em `BUILD_DIR` — pendente (limitação do GNU make).
- Riscos anteriores seguem válidos e NÃO foram resolvidos pela remoção:
  rendezvous sem timeout, sem rollback seguro após `SHUTTING_DOWN`,
  `thread+0x3fc` provisório, TLB teardown com semântica FreeBSD não provada
  no Orbis além de disassembly, escrita UFS2.
- **NO-GO para hardware continua TRUE** até decisão específica do usuário
  por tentativa, conforme o plano
  `PLANO_TESTE_HARDWARE_FW1400_20261204.md`. A autorização geral de
  desenvolvimento offline não é GO para o console. Nenhum payload/PKG foi
  gerado e nada foi testado no PS4 nesta fase.

## 7. Próximo passo

Apresentar este relatório e o plano de hardware ao usuário para revisão e
decisão. Se ele der GO específico para uma tentativa: preparar o artefato
(reconstruir o `linux.elf` embutido com a tabela 1400, re-parsear 21
entradas + sentinela, re-rodar os testes host) e executar o plano no HDD
reserva, com coleta de `launcher-boot.log` / `hardware.txt`.
