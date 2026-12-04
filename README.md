# Android TV 13 para PS4 — Firmware 14.00 (Belize B0)

> **Build de teste, não oficial.** Este projeto é um porte experimental do
> Android TV 13 para o PS4 com firmware 14.00, baseado no loader
> ps4-linux-loader v25.2. Não é um lançamento oficial do ps4-linux nem do
> projeto Android TV for PS4. Use por sua conta e risco — leia a seção
> [Riscos](#riscos-que-permanecem) antes de qualquer teste no console.

## English summary

Experimental port of Android TV 13 to PS4 firmware 14.00 (Slim CUH-2015A,
Belize B0), based on ps4-linux-loader v25.2. The original package failed to
install with error **-120** (`ATV_RC_UNSUPPORTED_FIRMWARE`): the embedded
`linux.elf` had a 20-entry firmware table ending at 1352, with no 1400
entry. This project rebuilds `linux.elf` with the 1400 entry, removes the
FW14 fail-closed gates (by explicit owner decision), and packages a test PKG.
Test attempt 1 was reported working by the owner on 2026-12-04 (no logs
confirmed yet). **Test build only — not a public release.**

## Console testado

- PS4 Slim **CUH-2015A**, southbridge **Belize B0**, firmware **14.00**, GoldHEN
- Erro original: instalação do PKG falhava com código **-120**

## O erro -120 e a causa

O payload faz duas buscas de firmware independentes. A primeira (imagem
kexec) passava para 1400; a segunda — `find_offsets_by_fw()` dentro do
`linux.elf` embutido — falhava e devolvia o mesmo -120. O `linux.elf`
original tinha uma `fw_table` com 20 entradas (505 … 1352) e um sentinela
zero, **sem a entrada 1400**. A entrada correta já existia no `fw_offsets.h`
do v25.2 limpo, mas não tinha sido aplicada ao ELF embutido.

Entrada 1400 adicionada:

```c
{1400, 0x1c0, 0x2E07C0, 0x466540, 0x22D1D50, 0x46660C, 0x466614, 0x3A2E40}
```

Ordem dos campos: `fw_ver, xfast_syscall, printf, kmem_alloc, kernel_map,
patch1, patch2, pstate`. Detalhes e validação em
`docs/FASE_VALIDACAO_OFFSETS_FW1400_20261203.md` e
`docs/FASE_VALIDACAO_OFFSETS_FW1400_20261203_CONTINUACAO.md`.

## O que foi feito

1. **Validação dos offsets FW 14.00 contra o dump do kernel — 7/7 PASS.**
   `xfast_syscall` 0x1c0, `printf` 0x2E07C0, `kmem_alloc` 0x466540,
   `patch1` 0x46660C, `patch2` 0x466614, `pstate` 0x3A2E40 e `kernel_map`
   0x22D1D50 (este último com 151 referências RIP-relativas no dump,
   confirmado por 3 métodos independentes). Evidência estática não prova o
   conteúdo em runtime.
2. **Reconstrução do `linux.elf` com a entrada 1400** — 337.472 bytes,
   SHA256 `f01db6e55ed8239856c06af5550fce56b48b3c3add3075783eb2eb355e307ec0`.
   Blobs kexec 505–1352 reutilizados byte a byte do ELF original; só o blob
   1400 (15.240 bytes) é código novo. Tabela: 21 entradas + sentinela.
   `find_offsets_by_fw(1400)`: **15/15 PASS em GCC 13.3.0 e 15/15 PASS em
   Clang 18.1.3** (antes retornava NULL → -120). 1402 continua NULL
   (fail-closed).
3. **Remoção das travas fail-closed de FW14** — por decisão explícita do
   proprietário, após aviso dos riscos (ver `docs/FASE_REMOCAO_TRAVAS_FW1400_20261204.md`).
   Removidos os gates de `kernel_hook_install` e de `sys_kexec` (EINVAL) na
   produção, no staging e no `android-tv-dev`. Builds de produção: GCC e
   Clang exit 0, sem strings de recusa. Suite host completa pós-remoção:
   **761/761 em GCC e Clang** (771/771 após o artefato de teste).
   O teste fail-closed antigo foi aposentado e substituído por um teste que
   afirma o novo comportamento (`tests/run_fw14_gates_removed_test.sh`).
4. **PKG de teste empacotado** — `Android-TV-for-PS4.pkg`,
   3.123.511.296 bytes,
   SHA256 `830bdd0a32558394f22f043c0c614d17e84ae1d3bf5ffc5ee346ed8a08c5802e`,
   Content ID `IV0000-ATVX13001_00-PS4ANDROIDTV0000`.
   `console_tested: false` e `public_release_ready: false` no `release.json`
   original — **é um PKG de teste, não de produção**.
   O PKG **não está neste repositório** (3,1 GB, acima dos limites do
   GitHub): veja [Como obter o PKG](#como-obter-o-pkg).

## Status do teste no console

- **Tentativa 1 (2026-12-04): o proprietário relatou que funcionou
  ("funcinou").** Instalação com o HDD reserva instalado no console.
  **Ainda sem confirmação por logs**: `launcher-boot.log` e `hardware.txt`
  não foram analisados, e não foi confirmado se Wi-Fi, controle e imagem
  funcionam, nem o comportamento de outros apps. O app +SBT, instalado
  depois pela Play Store, instala mas fecha ao abrir — diagnóstico em
  andamento (possível variante de celular só-ARM em vez da variante de TV
  x86_64; ver `docs/`).
- Máximo de 2 tentativas de teste por dia, com análise de log entre elas
  (plano em `docs/PLANO_TESTE_HARDWARE_FW1400_20261204.md`).

## Como compilar

Pré-requisitos: GCC 13.3.0 e/ou Clang 18.1.3, GNU make, ps4-payload-sdk e
o toolchain do ps4-kexec (ver README do upstream).

```sh
# a partir da pasta do loader (src/, quando disponível — ver abaixo)
make            # GCC
make CC=clang   # Clang
```

Detalhes dos builds e dos fixes de Makefile (flags `-Wl`/`-pie` movidas de
CFLAGS para LDFLAGS; `lretq` → bytes; `memcpy.c` incluído): ver
`docs/FASE_REMOCAO_TRAVAS_FW1400_20261204.md`.

Teste host do lookup de firmware (não precisa do console):

```sh
bash tests/run_fw14_find_offsets_test.sh   # espera-se 15/15 PASS em GCC e Clang
```

## Como testar no console

> ⚠️ **Antes de abrir o Android TV, desabilite o HDR do PS4:**
> **Configurações > Som e Tela > Configurações de Saída de Vídeo > HDR >
> Desligado.** (Informação do proprietário, 2026-12-04, após o teste 1.)

1. Desabilite o HDR do PS4 como indicado acima.
2. Copie o PKG para um USB exFAT ou envie para `/data/pkg/` e instale com
   o Package Installer do GoldHEN.
3. Plugue um pendrive FAT/exFAT vazio para os logs (`AndroidTV-PS4-logs`).
4. Abra o Android TV for PS4 e aguarde até 10 minutos na primeira vez.
5. Se travar, desligue forçadamente, aguarde 30 s e analise
   `launcher-boot.log` e `hardware.txt` **antes** de qualquer nova tentativa.

O plano completo, com critérios de abort por etapa e recuperação, está em
`docs/PLANO_TESTE_HARDWARE_FW1400_20261204.md`. Nota: esse plano, escrito
antes do teste 1, exigia o HDD reserva; por decisão do proprietário
(2026-12-04), essa exigência foi retirada das instruções atuais — o
documento em `docs/` é mantido como registro histórico do plano original.

## Riscos que permanecem

Estes riscos foram avisados ao proprietário e **aceitos, não resolvidos**:

- Rendezvous SMP sem timeout: se uma CPU não responder, o PS4 trava com o
  lock retido, sem volta por software.
- Sem rollback seguro após `SHUTTING_DOWN`.
- `kernel_map` sem prova de runtime (só evidência estática do dump).
- `thread+0x3fc` ainda provisório.
- TLB teardown assume semântica FreeBSD, não provada no Orbis além de
  disassembly.
- Escrita UFS2 sem verificação RW/RO confirmada.
- Trampoline ao vivo: sem VA executável provado e sem tratamento provado
  de RIP interrompido — o detour é mantido emulado, não é linkado na
  instalação (ver relatório de fechamento nos docs).
- Suporte a espaços em `BUILD_DIR` pendente (limitação do GNU make).

## Como obter o PKG

O PKG de teste (3,1 GB) não cabe no GitHub: o push é limitado a 100 MB
por arquivo e a Release a 2 GB por asset. Quando a Release
`v1.0-test-fw1400` for publicada, o PKG será distribuído em partes de
950 MB com SHA256 de cada parte e do arquivo inteiro, com instruções para
juntar e verificar:

```sh
# Linux/macOS
cat Android-TV-for-PS4.pkg.part-* > Android-TV-for-PS4.pkg
sha256sum Android-TV-for-PS4.pkg
# esperado: 830bdd0a32558394f22f043c0c614d17e84ae1d3bf5ffc5ee346ed8a08c5802e
```

```bat
:: Windows
copy /b Android-TV-for-PS4.pkg.part-1 + Android-TV-for-PS4.pkg.part-2 + Android-TV-for-PS4.pkg.part-3 + Android-TV-for-PS4.pkg.part-4 Android-TV-for-PS4.pkg
certutil -hashfile Android-TV-for-PS4.pkg SHA256
```

## Créditos e licença

- Base: [ps4-linux/ps4-linux-loader](https://github.com/ps4-linux/ps4-linux-loader)
  (v25.2), com o kexec de fail0verflow/ps4-kexec e o ps4-payload-sdk.
- Porte para FW 14.00, validação de offsets, remoção das travas e artefato
  de teste: trabalho documentado em `docs/` (dezembro de 2026).
- **Licença: ver `LICENSE-NOTE.md`.** O repositório upstream não tem
  arquivo de licença na raiz (o kexec aninhado é BSD); as alterações deste
  projeto são oferecidas sob GPL-2.0 (`LICENSE`), e a dúvida está registrada
  — se o mantenedor do upstream esclarecer a licença, este repositório será
  ajustado.

## O que NÃO está neste repositório

- O PKG de teste (ver acima) e nenhum binário grande.
- `kernel.bin` / dumps de firmware, chaves, segredos ou dados pessoais.
- Pastas de backup e arquivos temporários de build.
- O código-fonte completo do loader ainda está pendente de upload
  (ver `src/README.md`): este repositório já contém os relatórios, os
  testes host, o script de remoção das travas e a documentação da entrada
  1400. O código-fonte modificado será adicionado em `src/` assim que o
  acesso ao PC de desenvolvimento for restabelecido.

## Estrutura

```
.
├── README.md
├── LICENSE / LICENSE-NOTE.md
├── .gitignore
├── docs/      relatórios das fases e plano de teste de hardware
├── tests/     teste host de find_offsets_by_fw(1400) e teste pós-remoção
├── tools/     script de remoção das travas FW14 (documenta cada remoção)
├── patches/   entrada 1400 da fw_table, documentada
└── src/       código-fonte modificado (pendente de upload — ver src/README.md)
```
