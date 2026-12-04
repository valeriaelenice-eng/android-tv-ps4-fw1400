# Entrada 1400 da fw_table — patch documentado

## O problema

O `linux.elf` embutido no PKG original (build b132, 320.936 bytes) tinha
uma `fw_table` em `0x44d000` com 20 entradas — 505, 672, 700, 750, 800,
850, 900, 903, 960, 1000, 1050, 1100, 1102, 1150, 1200, 1250, 1300, 1302,
1350, 1352 — seguida de um sentinela zero. **Sem a entrada 1400.**
`find_offsets_by_fw(1400)` retornava NULL e o payload devolvia -120
(`ATV_RC_UNSUPPORTED_FIRMWARE`).

## A entrada (de `fw_offsets.h` v25.2 limpo)

```c
{1400, 0x1c0, 0x2E07C0, 0x466540, 0x22D1D50, 0x46660C, 0x466614, 0x3A2E40}
```

Campos: `fw_ver, xfast_syscall, printf, kmem_alloc, kernel_map, patch1,
patch2, pstate`.

| Campo | Valor | Validação contra o dump (FW 14.00) |
|---|---|---|
| `xfast_syscall` | 0x1c0 | PASS |
| `printf` | 0x2E07C0 | PASS |
| `kmem_alloc` | 0x466540 | PASS |
| `kernel_map` | 0x22D1D50 | PASS (151 referências RIP-relativas, 3 métodos) |
| `patch1` | 0x46660C | PASS (byte 0x07) |
| `patch2` | 0x466614 | PASS (byte 0x07) |
| `pstate` | 0x3A2E40 | PASS |

7/7 PASS. Detalhes em
`docs/FASE_VALIDACAO_OFFSETS_FW1400_20261203.md` e
`docs/FASE_VALIDACAO_OFFSETS_FW1400_20261203_CONTINUACAO.md`.
Evidência estática não prova o conteúdo em runtime.

## Método de reconstrução do linux.elf

- Blobs kexec 505–1352: **reutilizados byte a byte** do ELF original.
  Motivo: rebuild total com GCC 13.3.0 não reproduz os blobs originais
  (o blob 1352 rebuildado difere em 8.722 bytes; o original veio de outro
  GCC).
- Único código novo: blob 1400 (15.240 bytes, construído da fonte de
  produção sem travas) + a entrada 1400 da tabela.
- Resultado: 337.472 bytes, SHA256
  `f01db6e55ed8239856c06af5550fce56b48b3c3add3075783eb2eb355e307ec0`.
- Tabela final: 21 entradas + sentinela; as 20 primeiras byte-idênticas à
  original. Conferido também dentro da imagem achatada do boot-payload.
- O ELF monolítico de `PAYLOADS_PS4_FW1400` **não** foi copiado.
- Revisão do ELF novo (fonte/hash/layout PIC, 17/17 símbolos) em
  `docs/REVIEW_LINUX_ELF_FW1400.md`.

## Teste

```sh
bash tests/run_fw14_find_offsets_test.sh
# 15/15 PASS em GCC 13.3.0 e 15/15 PASS em Clang 18.1.3
# find_offsets_by_fw(1402) == NULL (fail-closed, sem entrada)
```
