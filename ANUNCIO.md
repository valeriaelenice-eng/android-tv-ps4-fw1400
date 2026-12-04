# Divulgação — Android TV 13 para PS4 FW 14.00

Repo: https://github.com/valeriaelenice-eng/android-tv-ps4-fw1400
Release (quando publicada): `android-tv-13-fw1400-v1.0-test` — PKG em 4 partes, juntar e verificar o SHA256.

## O que é

Porte experimental do Android TV 13 para o PS4 Slim CUH-2015A (Belize B0),
firmware 14.00, baseado no ps4-linux-loader v25.2. O PKG original falhava
com o erro **-120** (`ATV_RC_UNSUPPORTED_FIRMWARE`): o `linux.elf` embutido
tinha uma tabela de firmware com 20 entradas, até 1352, sem a entrada 1400.
Este projeto reconstrói o `linux.elf` com a entrada 1400, remove as travas
fail-closed de FW14 (por decisão do proprietário) e empacota um PKG de teste.

**Build de teste, não oficial. Não é um lançamento do ps4-linux nem do
projeto Android TV for PS4. Use por sua conta e risco.**

Teste 1 (2026-12-04): o proprietário relatou que funcionou. Ainda sem
confirmação por logs. Antes de abrir o Android TV, desabilite o HDR do PS4:
Configurações > Som e Tela > Configurações de Saída de Vídeo > HDR >
Desligado.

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

## Texto para Reddit / Discord / fóruns (pt-BR)

**Android TV 13 no PS4 FW 14.00 — erro -120 corrigido (build de teste)**

Consegui fazer o Android TV 13 rodar no PS4 Slim CUH-2015A, firmware 14.00.
O PKG original falhava com o erro -120 porque o `linux.elf` embutido não
tinha a entrada de firmware 1400 na tabela. Reconstruí o ELF com a entrada
1400, removi as travas fail-closed de FW14 e empacotei um PKG de teste —
testei no console e funcionou.

Código aberto e relatórios aqui:
https://github.com/valeriaelenice-eng/android-tv-ps4-fw1400

O PKG (3,1 GB) vai na Release `android-tv-13-fw1400-v1.0-test`, em 4 partes, com SHA256
para conferir. Antes de abrir o Android TV, desabilite o HDR do PS4
(Configurações > Som e Tela > Saída de Vídeo > HDR > Desligado).

É um build de teste, não oficial — leiam os riscos no README antes de
testar. Quem testar, por favor, reporte se funcionou e mande os logs
(`launcher-boot.log` e `hardware.txt`).

## Texto para Reddit / Discord / fóruns (English)

**Android TV 13 on PS4 FW 14.00 — error -120 fixed (test build)**

I got Android TV 13 running on a PS4 Slim CUH-2015A, firmware 14.00. The
original PKG failed to install with error -120 because the embedded
`linux.elf` had no 1400 entry in its firmware table. I rebuilt the ELF with
the 1400 entry, removed the FW14 fail-closed gates, and packaged a test PKG
— tested on the console and it worked.

Open source code and reports:
https://github.com/valeriaelenice-eng/android-tv-ps4-fw1400

The PKG (3.1 GB) is in Release `android-tv-13-fw1400-v1.0-test`, split into 4 parts, with
SHA256 to verify. Before opening Android TV, disable the PS4 HDR
(Settings > Sound and Screen > Video Output Settings > HDR > Off).

This is a test build, not official — please read the risks in the README
before testing. If you try it, please report back and share your logs
(`launcher-boot.log` and `hardware.txt`).

## Texto para X / Twitter (pt-BR, curto)

Android TV 13 rodando no PS4 FW 14.00! Corrigi o erro -120 (faltava a
entrada 1400 na tabela do linux.elf) e publiquei o código aberto:
https://github.com/valeriaelenice-eng/android-tv-ps4-fw1400
Build de teste, não oficial. Lembrem de desligar o HDR do PS4 antes de abrir.

## Texto para X / Twitter (English, short)

Android TV 13 running on PS4 FW 14.00! Fixed install error -120 (missing
1400 entry in the linux.elf firmware table) and published the open source:
https://github.com/valeriaelenice-eng/android-tv-ps4-fw1400
Test build, not official. Remember to turn off PS4 HDR before opening it.

## Tópicos sugeridos para o repo (adicionar em Settings > About)

`ps4`, `ps4-linux`, `android-tv`, `homebrew`, `firmware-14`, `android-tv-13`

## Passos que só o proprietário pode fazer (conta dele)

1. **Release `android-tv-13-fw1400-v1.0-test`**: em
   https://github.com/valeriaelenice-eng/android-tv-ps4-fw1400/releases/new
   — tag `android-tv-13-fw1400-v1.0-test`, título `android-tv-13-fw1400-v1.0-test — Android TV 13 for PS4 FW 14.00 (test build)`,
   subir as 4 partes do PKG como assets. O
   conector do Muse não tem ferramenta de criar Release.
2. **Tópicos**: no repo, engrenagem ao lado de "About" > adicionar os
   tópicos acima.
3. **Fixar no perfil**: no perfil do GitHub, "Customize your pins" >
   escolher `android-tv-ps4-fw1400`.
4. **Postar**: copiar um dos textos acima para Reddit (r/ps4homebrew),
   Discord/Telegram de PS4 homebrew, fóruns e X. O Muse não tem conta
   conectada nessas plataformas para postar pelo usuário.
