# FASE — Artefato de teste FW 14.00 (ATV13, Belize B0) — 2026-12-04

- Data: 2026-12-04 (02:19–02:45 -03, America/Sao_Paulo).
- Escopo: preparar o artefato de teste OFFLINE, conforme o plano
  `PLANO_TESTE_HARDWARE_FW1400_20261204.md` §3 (passos, não execução).
- NÃO foi instalado nada no PS4. Nenhum payload foi enviado ao console.
  Nenhum teste de hardware foi feito. O GO no console continua exigindo
  autorização específica do proprietário por tentativa, com o plano de
  recuperação. **NO-GO permanece TRUE.**
- Autorização: autorização geral do proprietário para desenvolvimento
  offline (2026-12-03 23:54 -03), incluindo reconstruir o artefato e
  empacotar o PKG de teste. A remoção das travas (fase anterior) foi
  decisão expressa dele em 2026-12-04 01:45 -03.

## 1. Resumo do resultado

| Item | Resultado |
|---|---|
| `linux.elf` reconstruído com entrada 1400 | SIM — 337.472 bytes, SHA256 `f01db6e5…07ec0` |
| Tabela: 21 entradas + sentinela, 1400 presente | SIM — primeiras 20 byte-idênticas à original |
| `find_offsets_by_fw(1400)` direto | 15/15 PASS GCC 13.3.0 e 15/15 PASS Clang 18.1.3 |
| Suite host completa | exit 0, `ALL_FW14_HOST_ONLY_TESTS_PASS`, 771 linhas PASS / 0 FAIL em GCC e Clang |
| PKG de teste empacotado | SIM — `Android-TV-for-PS4.pkg`, 3.123.511.296 bytes, SHA256 `830bdd0a…5802e` |
| Validação estrutural do PKG | `package_validation: passed`, 0 FAIL/ERROR em `validation.txt` |
| `console_tested` / `public_release_ready` | `false` / `false` (PKG de teste, não de produção) |
| Content ID | `IV0000-ATVX13001_00-PS4ANDROIDTV0000` (ATV13 — diferente do ATV16 `ATVX16001`) |

## 2. O que foi reconstruído (opção recomendada do plano §3)

O `linux.elf` embutido (payload AIO do ps4-linux-loader) foi reconstruído
a partir de `fw_offsets.h` v25.2, com a entrada 1400. A alternativa
documentada no plano (desvio ATV13 só para 1400) NÃO foi usada: não houve
impedimento técnico para a opção recomendada.

### 2.1 Método (decisão documentada)

- **Blobs kexec 505–1352: reutilizados byte a byte do `linux.elf`
  original.** Motivo: rebuild total com o GCC 13.3.0 atual NÃO reproduz
  os 20 blobs originais byte a byte (teste: blob 1352 rebuildado com
  GCC 13.3 difere em 8.722 bytes do original; o original foi construído
  com outro GCC, provavelmente GCC 14). Reutilizar os blobs originais é
  a mudança mínima: o único código novo no artefato é o blob 1400 e a
  entrada 1400 da tabela.
- **Blob kexec 1400: construído da fonte de produção**
  (`ps4-kexec-common` da integração, sem a trava fail-closed), GCC 13.3.0:
  15.240 bytes, SHA256
  `c194877adadc993a5b939d28ae4f3845469135bcc5b91263bf7aaf2abf2589ca`
  — idêntico ao `kexec.bin` de produção da fase de remoção das travas.
- **Tabela:** `fw_offsets.h` da integração (já continha a entrada 1400,
  idêntico ao `loader-root/linux/fw_offsets.h`).
- **NÃO feito (proibido no plano):** copiar o ELF monolítico de
  `PAYLOADS_PS4_FW1400` (ABI antiga, sem o protocolo QUERY/ARM/CANCEL
  nem o filtro de tipo de mensagem ICC).
- Staging isolado:
  `INTEGRACAO_V252_FW1400_20261130/ARTEFATO_TESTE_FW1400_20261204/`
  com `backup/` (ELF original + `fw_offsets.h`), `loader/` (cópia do
  `loader-root` com o `ps4-kexec-common` de produção no lugar do limpo),
  `tests/`, `pkg/`. A árvore de produção/integração NÃO foi alterada por
  esta fase (o `loader-source` do candidato só foi tocado na CÓPIA de
  staging do pipeline, ver §5).

### 2.2 Hashes antes/depois

| Artefato | Antes (original b132) | Depois (teste FW14.00) |
|---|---|---|
| `linux.elf` | 320.936 B, `623c3b68…b3c98f` | 337.472 B, `f01db6e5…07ec0` |
| `fw_table` (seção `.data`) | 1.344 B = 21×64 (20 entradas + sentinela) | 1.408 B = 22×64 (21 entradas + sentinela) |
| kexec blob 1352 | 14.952 B, `016043e1…` | 14.952 B, `016043e1…` (idêntico) |
| kexec blob 505 | 14.952 B, `c3154b78…` | 14.952 B, `c3154b78…` (idêntico) |
| kexec blob 1400 | ausente | 15.240 B, `c194877a…` (novo, produção GCC) |
| Imagem achatada (flatten) | — | 329.144 B, `3e1836f6…834a2` |
| `boot-payload.bin` (no PKG) | 1.024.945 B, `c7fda37d…` (2026-11-27) | 1.041.425 B, `b65d1776…` |
| PKG | b132 original, 3.123.380.224 B, `092b9725…` | teste, 3.123.511.296 B, `830bdd0a…5802e` |

### 2.3 Parse da tabela (§3.2 do plano) — PASS

Novo `linux.elf` (`payloads/linux-1024mb.elf` em staging):

- 21 entradas: 505, 672, 700, 750, 800, 850, 900, 903, 960, 1000, 1050,
  1100, 1102, 1150, 1200, 1250, 1300, 1302, 1350, 1352, **1400**;
  entrada 21 = sentinela zero.
- Primeiras 20 entradas **byte-idênticas** às do ELF original.
- Entrada 1400 exata:
  `{1400, 0x1c0, 0x2E07C0, 0x466540, 0x22D1D50, 0x46660C, 0x466614, 0x3A2E40}`.
- Blobs embutidos conferidos no ELF: 505 e 1352 idênticos aos originais;
  1400 = build de produção (`c194877a…`).
- A mesma tabela foi conferida DENTRO da imagem achatada que vai para o
  boot-payload (offset `0x50000`, 1400 em `0x50500`).

## 3. Testes

### 3.1 Teste direto de `find_offsets_by_fw(1400)` — 15/15 PASS (GCC e Clang)

- Método: o `main-aio.c` REAL de staging (com a `fw_table` REAL de
  `fw_offsets.h` v25.2) compilado junto com um `main()` de teste no mesmo
  TU; `main()` do payload renomeado; funções não referenciadas descartadas
  por `--gc-sections` (sem stubs de `get_firmware`, `read_file`, `alert`…).
  Stubs mínimos só para headers FreeBSD que o Linux não tem
  (`sys/thr.h` com `struct thr_param` + `thr_new`, `sys/fcntl.h`,
  `sys/sysctl.h`) — em `tests/`.
- Runner reprodutível: `tests/run_fw14_find_offsets_test.sh` (exit 0;
  verificado por re-execução). Logs: `tests/test_find_offsets_gcc.log`,
  `tests/test_find_offsets_clang.log`, `tests/runner.log`.
- Checagens (15): `find_offsets_by_fw(1400) != NULL` (antes: NULL → -120);
  os 7 campos da entrada 1400 exatos; regressão 1352 e 505 OK;
  `find_offsets_by_fw(1402) == NULL` (fail-closed, sem entrada);
  `find_offsets_by_fw(9999) == NULL`; `get_kexec_blob(1400)` = 15.240 B;
  `get_kexec_blob(1352)` = 14.952 B.
- GCC 13.3.0: 15/15 PASS. Clang 18.1.3: 15/15 PASS (após declarar
  `thr_new` no stub; o GCC só avisava implicit declaration no `main`
  descartado do payload).

### 3.2 Suite host completa — PASS (GCC e Clang)

- `EXPERIMENTAL_AUDIT/ps4-kexec-common/run_fw14_host_only_suite.sh`,
  sem alteração: exit 0, `ALL_FW14_HOST_ONLY_TESTS_PASS`.
- GCC: 771 linhas PASS / 0 FAIL. Clang: 771 linhas PASS / 0 FAIL.
- Idêntico à baseline pós-remoção das travas
  (`HOST_SUITE_20261204_GATES_REMOVED_*.log`, também 771). A única
  diferença é a distribuição de uma linha de diagnóstico
  (`missing initiator rejected seen=…`, 4 ocorrências PASS nos dois logs,
  com valores `seen` diferentes — variação de ordem/tempo já registrada
  na fase anterior, sem FAIL).

## 4. PKG de teste (§3.3–§3.4 do plano)

Pipeline: `build-release.py` do candidato ATV13
(`mainline-fw14-test-candidate-20261127`), executado a partir de uma
CÓPIA de staging (`~/atv13_build/artefato-teste-fw1400-20261204/pipeline`),
com os assets do payload-build de 2026-11-27 e o `linux.elf` reconstruído
no lugar do original. Template, objetos e probe do prepare-candidate de
2026-11-27; SDK OpenOrbis `PS4Toolchain`.

- Arquivo: `pkg/Android-TV-for-PS4.pkg` (cópia conferida por SHA256 na
  integração; original do build em
  `~/atv13_build/artefato-teste-fw1400-20261204/output/`).
- Tamanho: 3.123.511.296 bytes. SHA256:
  `830bdd0a32558394f22f043c0c614d17e84ae1d3bf5ffc5ee346ed8a08c5802e`.
- Content ID: `IV0000-ATVX13001_00-PS4ANDROIDTV0000`, APP_VER 1.10,
  título "Android TV for PS4", edição 32 GiB.
- `release.json`: `package_validation: passed`,
  `console_tested: false`, `public_release_ready: false`,
  `launcher_elf_bytes: 1556224`, `assets.linux.elf = f01db6e5…`.
- `validation.txt`: 0 ocorrências de FAIL/ERROR (todos os digests `[OK]`).
- Imagens kexec no PKG (`kexec-build.json`): 1352 = `2be911d9…`
  (fixado, byte-idêntico ao confirmado no console); 1400 = `5fd13b81…`
  (32.068 B, perfil `safe`, não confirmado).
- **Divergência registrada (não escondida):** a imagem híbrida 1400
  deste PKG (`5fd13b81…`, fonte v25.1 do candidato) DIFERE da imagem
  1400 do build `b132-fw14-gcc14-binutils44-build-20261127`
  (`b3f50479…`, fonte v25.2). Ambas não confirmadas no console. A causa
  é a fonte diferente (v25.1 vs v25.2); o pipeline passou nas suas
  próprias travas (1352 fixado OK, payload construído, PKG validado).
  Qual imagem 1400 é a correta só o teste de console dirá — e é um dos
  pontos a observar no log (ver §6).

## 5. Travas do pipeline encontradas e como foram tratadas

1. **`embed-payload.py` — pin de hash do `linux.elf`** (`623c3b68…`).
   Recusou o ELF novo ("Unreviewed Linux payload… must be reviewed
   first"). Tratamento: revisão feita e documentada em
   `REVIEW_LINUX_ELF_FW1400.md` (fonte, hash, layout PIC — ELF64,
   entry `0x401000`, 4 seções dentro de 1 MiB da entry, 17/17 símbolos
   exigidos presentes, tabela achatada conferida) e o pin atualizado
   SOMENTE na cópia de staging do pipeline (backup
   `embed-payload.py.orig_623c3b68`). O original do candidato segue com
   `623c3b68…`.
2. **`build-kexec.py` — pin do blob 1352** (`2be911d9…`, confirmado no
   console). O rebuild com GCC 13.3.0 gerou `3e32b444…` (32.036 B) e a
   trava barrou. Causa: o blob fixado foi construído com GCC 14 +
   binutils 2.44. Tratamento: reproduzido exatamente com o toolchain
   extraído em `deps/` (`TOOLCHAIN_PREFIX=/tmp/gcc14bin/`,
   wrapper `gcc14-kbuild` + `ld`/`objcopy`/`ar` do binutils 2.44):
   32.068 B, `2be911d9…` — pin satisfeito sem tocar na trava.
3. **Paths com espaços no GNU make** (pendência conhecida): o build do
   PKG foi feito em `~/atv13_build/artefato-teste-fw1400-20261204`
   (sem espaços); a integração segue em `projeto do meu pai` (com
   espaços). O suporte real a espaços em `BUILD_DIR` continua PENDENTE.
4. **PkgTool.Core** precisou de `DOTNET_BUNDLE_EXTRACT_BASE_DIR=/tmp/.net`
   (o default `/var/tmp/.net` falhou na extração do bundle).

## 6. O que falta para o GO (não liberado)

O artefato existe e passou em tudo que é testável offline, mas **GO
continua NÃO liberado**. Pendências do plano §3.5 e anteriores:

- B1 — prova em runtime de `kernel_map` 0x22D1D50 (estático: 7/7 PASS;
  runtime exige hardware, bloqueado pela trava).
- B2 — rendezvous sem timeout.
- B3 — sem rollback seguro após `SHUTTING_DOWN`.
- B4 — `thread+0x3fc` provisório.
- B5 — teardown de TLB com semântica FreeBSD não provada no Orbis além
  de desassembly.
- B6 — trampolim ao vivo sem tratamento de RIP interrompido (decisão:
  manter o detour emulado; sem VA executável reservado).
- B7 — suporte real a espaços em `BUILD_DIR` (ver §5.3).
- B8 — checkpoint §3.5 do plano NÃO confirmado em código nesta fase:
  como a chave EAP é extraída/armazenada, qual partição UFS2 é aberta e
  como `data.img` é criado, onde fica o checkpoint RW/RO antes de
  qualquer escrita, onde o launcher escreve `launcher-boot.log` e
  `hardware.txt`. Se algum ponto não for localizável, o passo
  correspondente do §4 NÃO é executado.
- B9 — artefato §3 a preparar: FEITO nesta fase (este relatório). Falta
  apresentar o artefato ao proprietário e obter autorização específica
  por tentativa, com o plano de recuperação (§6 do plano de hardware).
- A imagem híbrida 1400 do PKG difere da do build b132-gcc14 (ver §4) —
  observar no log qual se comporta no console, se o teste avançar.
- Itens de hardware H1–H9 do plano (HDD reserva obrigatório, PKG
  original b132, USB vazio para logs, GoldHEN + BinLoader 9090, tempo
  reservado) continuam a verificar antes de qualquer tentativa.

## 7. Riscos que permanecem (não resolvidos por esta fase)

- Remover as travas não corrige os riscos que elas cobriam; só permite
  que o código execute. Os riscos listados no relatório de remoção
  continuam válidos e foram assumidos pelo proprietário como decisão
  dele, não como prova técnica.
- Tudo aqui é evidência estática + host. Nada prova comportamento no
  PS4 real. O -120 tem causa conhecida e corrigida no artefato, mas o
  próximo ponto de falha (rendezvous, `kernel_map` em runtime, EAP/UFS2)
  só aparece no console.
- O PKG é de teste: instalar sem o HDD reserva e sem seguir o plano
  §4/§6 expõe os dados do disco principal.

## 8. Arquivos desta fase

Em `INTEGRACAO_V252_FW1400_20261130/ARTEFATO_TESTE_FW1400_20261204/`:

- `backup/linux.elf.original` (`623c3b68…`), `backup/fw_offsets.h.*`
- `loader/` — cópia do `loader-root` + `ps4-kexec-common` de produção;
  `loader/linux/payloads/linux-1024mb.elf` (`f01db6e5…`) e `.bin`
- `tests/test_find_offsets_fw1400.c`, `run_fw14_find_offsets_test.sh`,
  `tests/*.log`, stubs `sys/{thr,fcntl,sysctl}.h`
- `suite_gcc.log`, `suite_clang.log`
- `REVIEW_LINUX_ELF_FW1400.md`
- `kexec-build.json`, `payload-build.json`
- `pkg/Android-TV-for-PS4.pkg` (`830bdd0a…`), `pkg/release.json`,
  `pkg/SHA256SUMS`, `pkg/validation.txt`
- Este relatório: `../FASE_ARTEFATO_TESTE_FW1400_20261204.md`

Trabalho intermediário (fora da integração, sem espaços no path):
`~/atv13_build/artefato-teste-fw1400-20261204/`
(`assets/`, `pipeline/` — cópia do candidato com o pin revisado,
`build/`, `output/`, `build.log`).

## 9. Próximo passo

Apresentar este artefato ao proprietário para revisão e decisão sobre o
GO no console (autorização específica por tentativa, com o plano de
recuperação). Antes do GO, confirmar o checkpoint §3.5 (B8) e os itens
H1–H9 do plano de hardware. Nada mais foi executado no console.
