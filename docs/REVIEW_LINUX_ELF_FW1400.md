# Revisão do linux.elf FW14.00 — trava de embed-payload.py

Data: 2026-12-04. Artefato de teste ATV13 FW 14.00 Belize B0.
Trava: `embed-payload.py` só aceitava o ELF original
(`EXPECTED=623c3b68…`, 320.936 bytes). A mensagem da trava exige revisão
de fonte/hash/layout PIC antes de aceitar outro ELF. Esta é essa revisão.
O pin foi atualizado SOMENTE na cópia de staging do pipeline
(`artefato-teste-fw1400-20261204/pipeline/embed-payload.py`);
o original em `mainline-fw14-test-candidate-20261127/embed-payload.py`
permanece com `623c3b68…` (backup: `embed-payload.py.orig_623c3b68`).

## Fonte
- `main-aio.c`, `fw_detect.c`, `fw_offsets.h` v25.2 (limpo) da pasta de
  integração, com a entrada 1400 já presente em `fw_offsets.h`.
- Blobs kexec 505–1352: extraídos byte a byte do `linux.elf` original
  (hashes conferidos, idênticos).
- Blob kexec 1400: construído da fonte de produção (`ps4-kexec-common`
  sem a trava fail-closed, removida por decisão do proprietário em
  2026-12-04), GCC 13.3.0, 15.240 bytes, SHA256
  `c194877adadc993a5b939d28ae4f3845469135bcc5b91263bf7aaf2abf2589ca`
  (idêntico ao build de produção da fase de remoção das travas).
- PROIBIDO e não feito: copiar o ELF monolítico de `PAYLOADS_PS4_FW1400`.

## Hash
- Novo `linux.elf`: 337.472 bytes, SHA256
  `f01db6e55ed8239856c06af5550fce56b48b3c3add3075783eb2eb355e307ec0`.
- Original: 320.936 bytes, SHA256
  `623c3b68592437b612ede22a4fc1a6f1eef6b17c4b16a1270100ece04cb3c98f`.

## Layout PIC (mesmas checagens que flatten() impõe)
- ELF64 little-endian, x86-64, ET_DYN; entry `0x401000`; shentsize 64.
- Seções `.text` (320.123 B), `.rodata` (1.387 B), `.data` (1.408 B),
  `.bss` (56 B, zero): 4 seções encontradas, todas a menos de 1 MiB da
  entry, menor endereço == entry. PASS.
- Imagem achatada: 329.144 bytes, SHA256
  `3e1836f6837f17ec80639228449488f6c9a786c5e27cd201cf6332e4e58834a2`.
- `fw_table` dentro da imagem achatada (offset `0x50000`): 21 entradas
  (505…1400) + sentinela zero; 1400 =
  `{1400, 0x1c0, 0x2E07C0, 0x466540, 0x22D1D50, 0x46660C, 0x466614, 0x3A2E40}`.
  Primeiras 20 entradas byte-idênticas às do ELF original. PASS.
- 17/17 símbolos exigidos por `embed-payload.py` presentes
  (`get_firmware`, `normalize_fw_ver`, `find_offsets_by_fw`,
  `get_kexec_blob`, `get_sb_id`, `kernel_main`, `kexec`, `kexec_load`,
  `pack_kexec_args`, `g_fw`, `g_kexec_s`, `g_kexec_e`, `errno`,
  `evf_open`, `evf_cancel`, `evf_close`, `kill`). PASS.

## Teste funcional (host)
- `find_offsets_by_fw(1400)` com o `main-aio.c` e a `fw_table` reais:
  15/15 PASS em GCC 13.3.0 e 15/15 PASS em Clang 18.1.3
  (antes: NULL → -120; 1402 e firmwares desconhecidos seguem NULL,
  fail-closed).
- Suite host completa: exit 0, `ALL_FW14_HOST_ONLY_TESTS_PASS`,
  771 linhas PASS / 0 FAIL em GCC e Clang (igual à baseline pós-remoção).

## Limites desta revisão
- A revisão é estática + host. NÃO prova comportamento no PS4 real.
- `kernel_map` 0x22D1D50 tem prova estática forte, mas sem prova em
  runtime; rendezvous sem timeout; sem rollback seguro após
  SHUTTING_DOWN; `thread+0x3fc` provisório; escrita UFS2 sem
  confirmação RW/RO. Ver `FASE_ARTEFATO_TESTE_FW1400_20261204.md`.
- Este artefato é de TESTE (`console_tested=false`). GO no console
  exige autorização específica do proprietário por tentativa.
