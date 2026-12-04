# Código-fonte modificado — incluído

Os arquivos-fonte modificados do loader estão neste diretório, copiados
do PC de desenvolvimento em 2026-12-04, com hashes conferidos.

## Estrutura

| Caminho | Origem |
|---|---|
| `production/` | Integração — código de produção (travas FW14 removidas por decisão do proprietário, 2026-12-04) |
| `staging/` | `EXPERIMENTAL_AUDIT/` — staging com SMP/trampoline/TLB |
| `android-tv-dev/` | Cópia de desenvolvimento `~/android-tv-dev/linux/` |

## Arquivos principais e hashes (SHA256, 2026-12-04)

| Arquivo | Hash |
|---|---|
| `production/fw_offsets.h` (entrada 1400) | `995cc95cf87e2c0efe83d97875f1ddbbb8e757d2bf3ade0a57b1259a568ff20d` |
| `production/main-aio.c` | `9c922420f3bbd9e1da662cf31b3383514d3b02ac05388b86c9b17cccc425d0bf` |
| `production/ps4-kexec-common/kernel.c` | `8243bab0cce25c01f0308123fb4f01d233b20ebf634bda7832b94d1a9ddb42e6` |
| `production/ps4-kexec-common/kexec.c` | `8a79320ab01d7fbe26af5297cd18894422dfe4705b95a3ffaba09352f6c9cda0` |
| `production/ps4-kexec-common/linux_thunk.S` | `a977e05b5fcaf936f24cfd4773891c87b31765ce346089b7f98e26ee88922e77` |
| `production/ps4-kexec-common/memcpy.c` | `e50b5979b1b5df0bcbffe8a0711a4c1e8dc81205ca1bf0f45a59932f0b99392c` |
| `production/ps4-kexec-common/Makefile` | `e01e5dd2554b869823b3990087426937ecf1f76066ed7e94f819d17e87c943e0` |
| `staging/ps4-kexec-common/kernel.c` | `3c83774bf83a717d10ac8deac3e42f3f9ae3e6c9f27a55e91fc76732d80d73c4` |
| `android-tv-dev/ps4-kexec-common/kernel.c` | `74757cbd55b8b0aa66f4063fd2b639f2b83c696f0165cc95a3b09d8c98e98f3a` |

Detalhes de cada mudança: ver `docs/FASE_REMOCAO_TRAVAS_FW1400_20261204.md`.

## O que NÃO está aqui (de propósito)

- `kernel.bin` / dump de firmware do console (44.040.192 bytes, SHA256
  `8a47e42986021abf81f557ee3af908ce8ca01d196917e8c0eba182c570351b17`)
- PKG de teste (3.123.511.296 bytes) — vai para a Release em partes, ver
  o README principal.
- Backups, logs e arquivos pessoais.

## Para reproduzir

- `patches/fw1400-entry.md` — a entrada exata da tabela e o método de
  reconstrução do `linux.elf`.
- `tools/remove_gates.py` — script que remove as 10 travas, com cada padrão
  conferido exatamente 1 vez antes de escrever.
- `tests/test_find_offsets_fw1400.c` — teste host direto de
  `find_offsets_by_fw(1400)` contra a `fw_table` real.
- `docs/` — relatórios completos de cada fase, com hashes antes/depois.
