# Divulgação — Android TV 13 para PS4 FW 14.00

Repo: https://github.com/valeriaelenice-eng/android-tv-ps4-fw1400
Release (quando publicada): `android-tv-13-fw1400-v1.0-test` — PKG em 4 partes, juntar e verificar o SHA256.

## O que é

Porte experimental do Android TV 13 para o PS4 Slim CUH-2015A (Belize B0), firmware 14.00, baseado no ps4-linux-loader v25.2. O PKG original falhava com o erro -120 (`ATV_RC_UNSUPPORTED_FIRMWARE`): o `linux.elf` embutido tinha uma tabela de firmware com 20 entradas, até 1352, sem a entrada 1400. Este projeto reconstrói o `linux.elf` com a entrada 1400, remove as travas fail-closed de FW14 (por decisão do proprietário) e empacota um PKG de teste.

**Build de teste, não oficial. Não é um lançamento do ps4-linux nem do projeto Android TV for PS4. Use por sua conta e risco.**

Teste 1 (2026-12-04): o proprietário relatou que funcionou. Ainda sem confirmação por logs. Antes de abrir o Android TV, desabilite o HDR do PS4: Configurações > Som e Tela > Configurações de Saída de Vídeo > HDR > Desligado.

## PKG de teste

- Arquivo: `Android-TV-for-PS4.pkg` — 3.123.511.296 bytes
- SHA256: `830bdd0a32558394f22f043c0c614d17e84ae1d3bf5ffc5ee346ed8a08c5802e`
- Content ID: `IV0000-ATVX13001_00-PS4ANDROIDTV0000`
- Partes da Release (950 MB cada, exceto a última):

| Parte | Bytes | SHA256 |
|---|---|---|
| `Android-TV-for-PS4.pkg.part00` | 996.147.200 | `bb55080a71adec43fbd65f1e09bb177fc36ac2ce43a476445321776d0e1d3472` |
| `Android-TV-for-PS4.pkg.part01` | 996.147.200 | `75d2d11ff02fc09c80974bb0135e659ecb7792ec7995b0e41b96505f3cf84e15` |
| `Android-TV-for-PS4.pkg.part02` | 996.147.200 | `677b2e5f50baabd89a4043e0cc5a6662e277dd2c588b87a494961be918f22230` |
| `Android-TV-for-PS4.pkg.part03` | 135.069.696 | `c876cb18bb18afd9c1abb545d7e7411f46e9d002e7c5b4aad814d0ddab20b329` |

Juntar no Windows:
`copy /b Android-TV-for-PS4.pkg.part00+Android-TV-for-PS4.pkg.part01+Android-TV-for-PS4.pkg.part02+Android-TV-for-PS4.pkg.part03 Android-TV-for-PS4.pkg`

Juntar no Linux/WSL:
`cat Android-TV-for-PS4.pkg.part0* > Android-TV-for-PS4.pkg`

Depois, conferir o SHA256 do arquivo remontado — tem que dar o valor acima.
