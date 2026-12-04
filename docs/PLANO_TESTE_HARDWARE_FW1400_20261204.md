# PLANO DE TESTE EM HARDWARE — Android TV 13 para PS4 FW 14.00, Belize B0

**Status deste documento: PLANO PARA REVISÃO — NÃO É AUTORIZAÇÃO DE EXECUÇÃO.**
**Data:** 2026-12-04
**Alvo:** PS4 Slim CUH-2015A, Belize B0, firmware 14.00, GoldHEN
**Loader:** base v25.2 (ps4-linux-loader)
**Árvore:** `INTEGRACAO_V252_FW1400_20261130` (em `C:\Users\<usuario>\Desktop\projeto do meu pai\Android tv 13\`)
**NO-GO: permanece TRUE.** Este plano não altera o NO-GO. Ele só existe para o usuário revisar e decidir, com autorização específica separada, se/when o teste acontece.

Nenhuma etapa deste plano foi executada. Nenhum payload/PKG foi gerado para este plano, nenhum código foi alterado para este plano, nenhum teste no console foi feito. Tudo abaixo é descrição de passos futuros.

---

## 1. Objetivo e escopo

### 1.1 O que este teste prova (se for aprovado e executado)

1. Se o erro `-120` (`ATV_RC_UNSUPPORTED_FIRMWARE`) desaparece quando o `linux.elf` embutido passa a conter a entrada 1400 na `fw_table` — isto é, se a segunda busca do `boot-payload.c` (`find_offsets_by_fw(1400)`) deixa de retornar NULL.
2. Se o `kernel_map` 0x22D1D50, validado estaticamente por 151 referências RIP-relativas no dump, se comporta em runtime como `vm_map_t *` — a única prova que o dump estático não pode dar — observando se `kmem_alloc(*kernel_map)` funciona sem travar nem corromper.
3. Se o rendezvous SMP + trampoline + invalidação global de TLB da cópia experimental se comporta no Orbis real, ou se trava / aborta de forma observável e registrada.
4. Se o boot do Linux/Android TV 13 chega ao Android (tela, logs) no FW 14.00 Belize B0, ou em que ponto exato ele para, com log.

### 1.2 O que este teste NÃO prova

- Não prova que o Android TV 13 funciona bem no dia a dia (Wi-Fi, vídeo, áudio, apps, estabilidade) — só prova (ou reprova) o caminho de boot.
- Não prova que o Android TV 16 funciona — este plano é do Android TV 13, loader v25.2. O ATV16 tem árvore e PKG próprios e não entra neste teste.
- Não prova segurança SMP geral, nem ausência de deadlock em todas as condições — prova apenas o que acontecer na(s) tentativa(s) registrada(s), com os logs coletados.
- Não prova nada sobre FW 14.02: 1402 não tem entrada validada em `fw_offsets.h` v25.2 e não entra neste teste.
- Teste host-only (761/761, 74/74, 35/35, 25/25) **não** é prova de hardware. Este plano existe justamente porque essa lacuna só se fecha no console.

### 1.3 Fora de escopo, explicitamente

- Testar no disco principal do PS4.
- Escrever na partição do sistema / UFS2 sem verificação RW/RO explícita antes.
- Remover o gate fail-closed da árvore de produção.
- Promover código de `EXPERIMENTAL_AUDIT` para produção durante o teste.
- Testar em outro modelo/southbridge (Aeolia, Baikal) ou outro firmware.

---

## 2. Pré-condições obrigatórias — checklist

Nenhum passo da seção 4 começa sem todos os itens marcados. Se um item falhar, o teste é abortado antes do console.

### 2.1 Evidência offline (já cumprida — re-conferir na véspera)

| # | Item | Evidência atual | Como re-conferir |
|---|---|---|---|
| P1 | Offsets FW14.00 7/7 PASS | `FASE_VALIDACAO_OFFSETS_FW1400_20261203.md` + `..._CONTINUACAO.md`: entrada `{1400, 0x1c0, 0x2E07C0, 0x466540, 0x22D1D50, 0x46660C, 0x466614, 0x3A2E40}`; kernel_map 151 refs RIP-relativas, 3 métodos | Re-rodar os scripts em `EXPERIMENTAL_AUDIT/` (scan_kernel_map_refs, validate_m3, classify_lea) e comparar hashes |
| P2 | Wrapper `kernel_alloc_contig_range()` com mocks 74/74 | `FASE_FECHAMENTO_PENDENTES_FW1400_20261204.md` §2: GCC 13.3.0 e Clang 18.1.3, logs idênticos | Re-rodar `run_fw14_alloc_contig_mock_test.sh` nos dois compiladores |
| P3 | Trampoline: decisão detour emulado | Mesmo relatório §3: 25/25, decisão MANTER detour emulado, sem VA reservado | Re-rodar `run_fw14_trampoline_va_decision_test.sh` |
| P4 | Builds offline PASS | GCC 13.3.0, Clang 18.1.3 e GCC fail-closed, exit 0, zero warnings; `kexec.bin` GCC `e2f2f89c…`, Clang `748ed19d…`; GNU_STACK RW (`-z,noexecstack`) | Rebuild em staging e comparar hashes byte a byte |
| P5 | Suite host completa 761/0 | `run_fw14_host_only_suite.sh`: 761 PASS / 0 FAIL em GCC e Clang | Re-rodar a suite completa |
| P6 | High inclusivo → exclusivo | Implementado 2026-12-03 em staging, verificado, cobertura host de borda; API interna high_inclusive, conversão para high_exclusive com overflow verificado antes de `kmem_alloc_contig` | Re-rodar teste de alloc (P2) — já cobre os casos de borda |
| P7 | PAGE: `ORBIS_PAGE_SIZE/SHIFT/MASK` 16 KiB/14 vs `PTE_SHIFT` 12 | Separação feita em staging; amostragem alinhada a 16 KiB | Revisar diff em `FASE_INTEGRACAO_SMP_TRAMPOLINE_FW1400_20261203.md` §2 |

### 2.2 Pendentes que bloqueiam o GO hoje (ver §8)

| # | Pendente | Por que bloqueia |
|---|---|---|
| B1 | Prova de runtime do `kernel_map` | É exatamente o que só o hardware pode dar — mas o plano precisa de um critério observável no console para ela (ver §4, passo 5), senão o teste não distingue "funcionou" de "não travou por acaso" |
| B2 | Rendezvous sem timeout | CPU ausente trava os participantes com `boot_control_lock` retido; sem timeout, uma falha vira travamento sem saída limpa — o plano precisa do timeout de observação e do procedimento de desligamento forçado (§6) |
| B3 | Sem rollback seguro após `SHUTTING_DOWN` | Depois desse ponto não há retry via ABORT; a única recuperação documentada é reinicialização completa — o plano precisa tratar isso como ponto de não-retorno (§4, passo 6) |
| B4 | `thread+0x3fc` provisório | Identificado por comportamento do handler, sem nome simbólico; se o campo for outro, o nesting crítico pode estar errado — observar no log qualquer anomalia de critical section |
| B5 | TLB teardown: semântica FreeBSD não provada no Orbis além de disassembly | O teardown assume teardown nativo em todas as CPUs; se a semântica Orbis divergir, o sintoma é instabilidade pós-boot — registrar no log |
| B6 | Trampoline vivo sem tratamento de RIP interrompido | Decisão atual é manter detour emulado justamente por isso; qualquer mudança para trampoline vivo exige prova nova e re-aprovação — fora deste plano |
| B7 | Suporte a espaços em `BUILD_DIR` | Pendente por limitação do GNU make; mitigação é usar caminho sem espaços — verificar o caminho de build antes de gerar o artefato (§3) |

### 2.3 Hardware e material (conferir na véspera, com o console desligado)

| # | Item | Critério |
|---|---|---|
| H1 | HDD reserva, vazio ou com backup completo | **Obrigatório.** Nunca o disco principal. O HDD reserva deve estar com backup/imagem restaurável antes do teste (ver §6.3) |
| H2 | Disco principal removido / guardado | O disco com os dados do usuário não pode estar no console durante o teste |
| H3 | PKG original b132 disponível | `Android-TV-for-PS4-1.1-b132.pkg` (3.123.380.224 bytes) guardado fora do console, para reversão. Verificar tamanho antes do teste |
| H4 | PKG de teste (a preparar, §3) com hash registrado | Hash SHA256 anotado no relatório de preparação; se o hash não bater, não instalar |
| H5 | Pendrive FAT/exFAT vazio, para logs | Para receber `AndroidTV-PS4-logs` (`launcher-boot.log`, `hardware.txt`). Testar o pendrive antes |
| H6 | Acesso físico ao PS4 | Botão power, cabo HDMI, DualShock 4 por USB, TV/monitor. Sem acesso remoto ao console |
| H7 | GoldHEN ativo no 14.00, BinLoader porta 9090 | Confirmar no menu GoldHEN → Servers antes de abrir o app |
| H8 | Tempo reservado sem interrupção | Prever pelo menos 1 hora por tentativa, mais tempo de análise de log entre tentativas. Não fazer o teste com pressa |
| H9 | Dump e relatórios à mão | `14.00/kernel.bin` (44.040.192 bytes, SHA256 `8a47e42986021abf81f557ee3af908ce8ca01d196917e8c0eba182c570351b17`), `fw_offsets.h`, este plano impresso/anotado |

### 2.4 Regra de ouro

**Se qualquer item de §2.1, §2.2 ou §2.3 não estiver marcado, o teste não começa.** Não existe "testar para ver se o item era necessário". O item existe porque a falha dele já foi documentada.

---

## 3. Artefato a ser preparado ANTES do console — passos, não execução

Nada desta seção foi executado para este plano. Os passos abaixo são o que deve ser feito — e registrado — antes de qualquer ida ao console.

### Passo 3.1 — Escolher o caminho de correção do -120 (um só)

Duas opções, mutuamente exclusivas. Escolher uma e registrar a escolha com justificativa.

| Opção | O que faz | Vantagem | Risco |
|---|---|---|---|
| A (recomendada) | Reconstruir o `linux.elf` embutido a partir da `fw_offsets.h` v25.2 com a entrada 1400 | Corrige a causa raiz (a segunda busca); a tabela passa a ser a mesma validada 7/7 | Rebuild do ELF precisa ser re-validado por parse completo (passo 3.2) |
| B (contorno) | Portar para o `boot-payload.c` do ATV16/ATV13 o desvio hardcoded do candidate ATV13 — só para 1400, nunca para 1402 | Menor mudança de código | Deixa a tabela errada no ELF; o desvio esconde a divergência em vez de corrigi-la; exige revisão do desvio a cada mudança de tabela |

**Proibido:** copiar o ELF monolítico de `PAYLOADS_PS4_FW1400` direto para o PKG — ABI antigo, sem protocolo staged QUERY/ARM/CANCEL e sem filtro ICC por tipo de mensagem.

### Passo 3.2 — Re-parsear o novo `linux.elf` e confirmar a tabela

1. Localizar `fw_table` no novo ELF (no ELF antigo: símbolo em 0x44d000, 21 × 64 bytes).
2. Confirmar: **21 entradas + sentinela zero** (a 21ª é a 1400), na ordem crescente de firmware, terminando em 1400.
3. Confirmar byte a byte que as 20 primeiras entradas são idênticas às do ELF anterior (como foi verificado entre o `linux.elf` do ATV16 e o `linux-1024mb.elf`).
4. Registrar SHA256 do novo `linux.elf` e do PKG gerado a partir dele.
5. Se o parse não bater, **parar aqui** — não ir ao console com tabela divergente.

### Passo 3.3 — Re-rodar os testes host sobre o artefato novo

1. Suite completa `run_fw14_host_only_suite.sh` em GCC e Clang — critério: 761/761, sem regressão.
2. Teste de roteamento de firmware (1400 e 1402): 1400 deve rotear para a entrada validada; 1402 deve continuar fail-closed (sem alias).
3. Teste de `find_offsets_by_fw(1400)` contra o novo ELF: deve retornar a entrada, não NULL — é o teste direto do -120 em host.
4. Registrar logs com data/hora e hashes. Qualquer FAIL aborta a preparação.

### Passo 3.4 — Empacotar e registrar

1. Gerar o PKG de teste **somente** a partir do artefato validado em 3.2–3.3.
2. Anotar: nome do arquivo, tamanho, SHA256, `release.json` correspondente (`console_tested: false` até o teste).
3. Guardar o PKG original b132 separado, com hash conferido (H3).
4. **Não instalar nada neste passo.** A instalação só acontece no §4, com o usuário presente e com o GO dado.

### Passo 3.5 — Ponto de verificação pré-console (a confirmar no código do launcher, antes da execução)

Antes de ir ao console, confirmar no código-fonte do launcher/payload — e anotar neste plano, como adendo — os seguintes pontos, que **não foram re-verificados nesta leitura** e não podem ser assumidos:

- Como a chave EAP é extraída e onde ela é guardada.
- Qual partição UFS2 é aberta para os dados do Android e como o `data.img` é criado.
- Onde fica o ponto de verificação RW/RO antes de qualquer escrita (ver §4, passo 7).
- Onde o launcher escreve `launcher-boot.log` e `hardware.txt` no pendrive.

Se algum desses pontos não for localizável no código, o passo correspondente do §4 **não é executado** — é registrado como pendente e o teste para ali.

---

## 4. Passo a passo no console — com ponto de parada e critério de abort em cada passo

Ordem estrita. Não pular passos. Em cada passo, se o critério de abort for atingido, executar o §6 correspondente e **não** tentar de novo sem analisar o log (§6.4).

Tempo de observação: aguardar o tempo indicado em cada passo antes de declarar falha. Não desligar o console por impaciência.

| Passo | Ação | Sucesso esperado | Critério de abort (parar aqui) | Tempo de espera |
|---|---|---|---|---|
| 1 | Instalar o HDD reserva no console; guardar o disco principal fora do console | Console liga normalmente no Orbis, sem erro de disco | Qualquer erro de disco / tela de reparo | — |
| 2 | Ligar o PS4, ativar o GoldHEN no 14.00 | GoldHEN ativo, menu acessível | GoldHEN não ativa / kernel panic na ativação | 2 tentativas, depois abortar o dia |
| 3 | Confirmar GoldHEN → Servers → BinLoader porta 9090 ligado | BinLoader ligado | BinLoader indisponível (erro 61 no launcher depois) — desligar/ligar o toggle uma vez; se persistir, abortar | — |
| 4 | Instalar o PKG de teste pelo Package Installer (USB exFAT ou FTP para `/data/pkg/`) | Instalação conclui sem erro | CE-36244-9 (download incompleto — conferir tamanho/SHA256 e baixar de novo), erro 12 (memória — reiniciar, GoldHEN, reabrir), qualquer outro código — anotar o código exato e abortar | Aguardar a conclusão; não cancelar no meio |
| 5 | Plugar o pendrive FAT/exFAT **antes** de abrir o app | Pendrive reconhecido | Pendrive não reconhecido — trocar de pendrive/porta; sem log não há teste útil | — |
| 6 | Abrir o Android TV | App abre; observar a tela | **-120 reaparece** (o objetivo do teste é justamente esse ponto) — anotar, coletar o log e abortar a tentativa; **tela preta sem log por mais de 10 minutos** na primeira abertura — anotar e abortar; **kernel panic / desligamento** — abortar imediatamente e ir para §6.2 | Primeira abertura: até 10 minutos. Aberturas seguintes: até 2 minutos |
| 7 | Se o app passar do -120: observar a extração da chave EAP e a abertura da partição de dados (UFS2) | Chave extraída, partição aberta, `data.img` criado | **Qualquer escrita antes da verificação RW/RO explícita** — abortar imediatamente; erro na extração da chave ou na abertura da partição — anotar a mensagem exata e abortar | Aguardar o tempo do app; não forçar |
| 8 | Se o Android subir: observar tela inicial / setup | Tela do Android visível, navegação responde ao DualShock 4 por USB | Tela preta com log gerado — coletar log e abortar; travamento total por mais de 5 minutos sem mudança no log — abortar | Até 5 minutos após o boot |
| 9 | Coletar os logs do pendrive (`AndroidTV-PS4-logs`: `launcher-boot.log`, `hardware.txt`) | Logs presentes e legíveis | Logs ausentes — anotar como falha de coleta (o teste fica inconclusivo, não "passou") | — |
| 10 | Fechar o app pelo PS, desligar o console normalmente | Console volta ao Orbis normalmente | Travamento no fechamento — anotar, desligamento forçado (§6.2) | — |

**Regra de não-repetição:** no máximo **2 tentativas por dia**, com análise de log entre elas. Nunca repetir a mesma tentativa sem mudar algo documentado (ou sem entender o log).

---

## 5. Riscos por passo — probabilidade / impacto honestos

Probabilidade é estimativa qualitativa baseada no estado atual (host-only, sem prova de runtime). Impacto é sobre o console/dados do usuário.

| Risco | Onde | Probabilidade | Impacto | Mitigação |
|---|---|---|---|---|
| -120 persiste (tabela errada no ELF rebuild) | Passo 6 | Média | Baixo (só o teste falha; nada é escrito) | Passo 3.2 (re-parse) antes do console; log coletado |
| Tela preta / sem sinal (Baikal não é o caso aqui, mas driver de vídeo) | Passo 6–8 | Média | Baixo–médio | HDMI reconectado; log no pendrive mesmo com tela preta; não é o southbridge deste console (Belize B0) |
| Travamento no rendezvous SMP (CPU ausente, sem timeout) | Passo 6–7 | Média | Alto (console trava; `boot_control_lock` retido) | Tempo de observação definido; desligamento forçado (§6.2); HDD reserva; nunca disco principal |
| `kernel_map` inválido em runtime → `kmem_alloc` falha / corrompe | Passo 6–7 | Baixa–média | Alto (alocação errada pode corromper memória do kernel) | Validação estática 7/7 já feita; observar o primeiro `kmem_alloc` no log; abort no primeiro erro de alocação |
| Rollback impossível após `SHUTTING_DOWN` | Passo 7–8 | Baixa | Alto (só reinicialização completa recupera) | Tratar como ponto de não-retorno; não tentar ABORT depois dele; desligamento forçado e restauração (§6) |
| Escrita UFS2 sem verificação RW/RO (partição de dados corrompida) | Passo 7 | Baixa | Alto (dados do Android / partição corrompida) | Verificação RW/RO explícita antes de qualquer escrita (§4 passo 7, §3.5); HDD reserva; backup prévio |
| Instalação do PKG corrompe / trava | Passo 4 | Baixa | Médio | Hash conferido antes (H4); PKG original guardado; remoção do PKG (§6.2) |
| Perda de dados do usuário | Qualquer | Baixa **se** o HDD reserva for usado | Catastrófico | **HDD reserva obrigatório (H1/H2).** Sem ele, o teste não acontece |
| Brick do console | Qualquer | Muito baixa (não há escrita no firmware do PS4 neste teste) | Catastrófico | Não há flash de firmware neste plano; o risco residual é travamento, não brick — mesmo assim, HDD reserva e acesso físico |

**Risco que este plano NÃO mitiga:** o comportamento do alocador e do rendezvous no Orbis real é desconhecido até o teste. É exatamente por isso que o teste existe — e por isso ele é feito no HDD reserva, com rollback.

---

## 6. Plano de recuperação / rollback completo

### 6.1 Antes de cada tentativa (preparação de rollback)

1. Backup/imagem do HDD reserva pronta para restauração (ferramenta e mídia à mão, testada antes do primeiro teste).
2. PKG original b132 guardado, com hash conferido.
3. Pendrive de logs vazio e testado.
4. Anotar: data/hora, hash do PKG de teste, versão do GoldHEN, o que mudou desde a tentativa anterior (ou "nada mudou" — nesse caso, não repetir).

### 6.2 Durante / após falha — procedimento por sintoma

| Sintoma | Ação imediata | Depois |
|---|---|---|
| -120 / erro com código na tela | Anotar o código exato, fotografar a tela, coletar o log | Não repetir; analisar o log (§6.4) |
| Tela preta, console responde (LED, controle) | Aguardar o tempo do passo 6; se nada mudar, fechar o app pelo PS | Coletar o log do pendrive |
| Travamento total (sem resposta) | **Desligamento forçado:** segurar o botão power até desligar; aguardar 30 segundos; ligar de novo no Orbis | Verificar se o Orbis volta normal; coletar o log, se houver |
| Kernel panic / desligamento sozinho | Não ligar de novo imediatamente; aguardar 1 minuto; ligar no Orbis | Anotar a hora e o que estava na tela; coletar o log |
| Erro de disco / tela de reparo | Não aceitar reparo que apague dados; desligar | Restaurar o HDD reserva a partir do backup (§6.3) |
| Suspeita de escrita errada na partição de dados | Parar imediatamente; não abrir o app de novo | Restaurar o HDD reserva; analisar o log antes de qualquer nova tentativa |

### 6.3 Restauração do HDD reserva

1. Remover o HDD reserva do console.
2. Restaurar a imagem/backup pré-teste (a mesma preparada em §6.1).
3. Verificar a restauração (o HDD volta ao estado pré-teste).
4. Só então recolocar o HDD e considerar nova tentativa — depois da análise do log (§6.4).

### 6.4 Regra de análise de log — obrigatória entre tentativas

1. Copiar `launcher-boot.log` e `hardware.txt` do pendrive para o PC **antes** de qualquer nova tentativa.
2. Ler o log e identificar o ponto exato da falha (código, função, offset, mensagem).
3. Registrar no PROGRESSO.md: data, tentativa nº, o que aconteceu, o que o log diz, o que muda na próxima tentativa.
4. **Sem log analisado, não há nova tentativa.** Repetir sem analisar é o modo mais rápido de repetir o mesmo erro e de perder a evidência.

### 6.5 Reversão total (voltar ao estado anterior ao projeto)

1. Remover o PKG de teste do console.
2. Restaurar o HDD reserva (ou recolocar o disco principal original, guardado em H2).
3. Confirmar que o console volta ao Orbis 14.00 com GoldHEN normalmente.
4. Registrar a reversão no PROGRESSO.md.

---

## 7. Critérios de GO e NO-GO explícitos

### 7.1 GO para o teste (todos precisam estar verdadeiros)

- [ ] G1 — Pré-condições §2.1 re-conferidas na véspera (P1–P7 com evidência).
- [ ] G2 — Artefato preparado conforme §3, com re-parse da tabela (21 entradas + sentinela) e testes host re-rodados sem regressão.
- [ ] G3 — Pontos do §3.5 confirmados no código (EAP, partição UFS2, `data.img`, verificação RW/RO, local dos logs) e anotados como adendo a este plano.
- [ ] G4 — HDD reserva com backup restaurável, disco principal guardado, PKG original com hash conferido, pendrive de logs testado, acesso físico garantido.
- [ ] G5 — Usuário leu este plano, entendeu os riscos do §5 e o rollback do §6, e deu **autorização específica separada** para esta tentativa (não basta a autorização geral de desenvolvimento).
- [ ] G6 — Tempo reservado sem interrupção (pelo menos 1 hora por tentativa + análise de log).

### 7.2 NO-GO — o teste não acontece se qualquer um for verdadeiro

- [ ] N1 — Qualquer item de §2.1 falhou na re-conferência.
- [ ] N2 — O re-parse da tabela (§3.2) divergiu, ou os testes host regrediram (§3.3).
- [ ] N3 — Algum ponto do §3.5 não foi localizável no código.
- [ ] N4 — Não há HDD reserva, ou o disco principal está no console.
- [ ] N5 — Não há autorização específica separada do usuário para esta tentativa.
- [ ] N6 — O gate fail-closed foi removido da produção sem registro e re-aprovação.

### 7.3 Quem decide o GO

**O usuário — e só ele.** A decisão de GO é uma autorização específica separada, dada depois de ler este plano, e vale para **uma** tentativa (ou para o número de tentativas que ele explicitar). A autorização geral para desenvolvimento offline não é GO para hardware. Nenhum agente decide GO sozinho.

### 7.4 Critérios de sucesso / fracasso do teste em si (depois do GO)

- **Sucesso total:** -120 some, Android sobe, logs sem erro de alocação/rendezvous, fechamento normal.
- **Sucesso parcial (informativo):** -120 some mas o boot para depois, **com log** que identifica o ponto exato — o teste cumpriu o objetivo de localizar o próximo bloqueio.
- **Fracasso informativo:** -120 persiste, **com log** — prova que a correção do ELF não foi suficiente e aponta o próximo passo.
- **Inconclusivo:** sem log, ou log ausente — o teste deve ser refeito (após corrigir a coleta), não declarado como passado nem como reprovado.

---

## 8. Lista de pendentes que bloqueiam o GO hoje

| # | Pendente | Estado | O que falta para fechar |
|---|---|---|---|
| B1 | Prova de runtime do `kernel_map` | Bloqueia o GO pleno | Só fecha no hardware — por isso o plano precisa do critério observável do §4 passo 5; sem ele, o GO é condicional |
| B2 | Rendezvous sem timeout | Bloqueia o GO pleno | Definir timeout de observação e procedimento de desligamento forçado (já neste plano, §4/§6); timeout no código continua pendente |
| B3 | Sem rollback seguro após `SHUTTING_DOWN` | Bloqueia o GO pleno | Tratar como ponto de não-retorno neste plano; rollback por código continua pendente |
| B4 | `thread+0x3fc` provisório | Observação | Sem nome simbólico; observar anomalias de critical section no log |
| B5 | TLB teardown, semântica FreeBSD não provada no Orbis | Observação | Observar instabilidade pós-boot no log; prova além de disassembly pendente |
| B6 | Trampoline vivo sem tratamento de RIP interrompido | Fora deste plano | Decisão atual: manter detour emulado; mudança exige prova nova e re-aprovação |
| B7 | Suporte a espaços em `BUILD_DIR` | Mitigado | Usar caminho sem espaços; suporte real pendente (GNU make) |
| B8 | Pontos do §3.5 (EAP, UFS2, `data.img`, RW/RO, logs) | **A confirmar** | Confirmar no código do launcher antes do GO; se não localizável, o passo não é executado |
| B9 | Artefato §3 (rebuild do `linux.elf` + re-parse + testes) | **A preparar** | Não executado para este plano; é o pré-requisito G2 |

**Conclusão honesta:** o GO pleno ainda não está liberado hoje. O que este plano permite é o usuário revisar, decidir o que falta fechar, e — se quiser — autorizar a preparação do artefato (§3) como próximo passo, mantendo o NO-GO para o console até G1–G6 estarem marcados.

---

## Referências (arquivos lidos para escrever este plano)

- `INTEGRACAO_V252_FW1400_20261130/PROGRESSO.md` (raiz e integração, atualização 2026-12-04)
- `INTEGRACAO_V252_FW1400_20261130/REAVALIACAO_FASE_FW1400_20261203.md`
- `INTEGRACAO_V252_FW1400_20261130/FASE_VALIDACAO_OFFSETS_FW1400_20261203.md`
- `INTEGRACAO_V252_FW1400_20261130/FASE_VALIDACAO_OFFSETS_FW1400_20261203_CONTINUACAO.md`
- `INTEGRACAO_V252_FW1400_20261130/FASE_INTEGRACAO_SMP_TRAMPOLINE_FW1400_20261203.md`
- `INTEGRACAO_V252_FW1400_20261130/FASE_FECHAMENTO_PENDENTES_FW1400_20261204.md`
- `INTEGRACAO_V252_FW1400_20261130/fw_offsets.h:52` — entrada 1400
- `~/android-tv16-dev/06_RESULTADO_FINAL/release.json` — PKG rebuild `Android-TV-for-PS4-16-FW1400-rebuild-20261201.pkg`, SHA256 `bba655cf78fbe8dfdeac14c9e92c0a7ad99f61e8b2bf3f2aee2ae64c90e6f4e0`, `console_tested: false`, `public_release_ready: false`
- Dump: `14.00/kernel.bin`, 44.040.192 bytes, SHA256 `8a47e42986021abf81f557ee3af908ce8ca01d196917e8c0eba182c570351b17`
- PKG original: `Android-TV-for-PS4-1.1-b132.pkg`, 3.123.380.224 bytes

*Documento preparado somente para revisão. Nenhuma etapa foi executada, nenhum payload/PKG foi gerado, nenhum código foi alterado, nenhum teste no console foi feito.*
