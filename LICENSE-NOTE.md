# Nota de licença — leia antes de redistribuir

## O que foi apurado

- O repositório upstream **ps4-linux/ps4-linux-loader** (v25.2) **não tem
  arquivo de licença na raiz**, conforme apurado em 2026-12-04 a partir de
  duas fontes independentes que inspecionaram o repositório. O kexec
  aninhado (`fail0verflow/ps4-kexec`) tem licenciamento BSD. O kernel Linux
  é GPL-2.0. Ferramentas OpenOrbis são GPLv3.
- Ou seja: **não há uma licença única e clara do upstream para reutilizar**.
  A instrução original deste projeto era "usar a mesma licença do upstream;
  se não encontrar, usar GPL-2.0 e registrar a dúvida" — é o que foi feito.

## O que este repositório faz

- As **alterações e a documentação produzidas neste projeto** (entrada 1400
  da `fw_table`, remoção das travas, relatórios, testes e scripts em
  `tools/`) são oferecidas sob a **GNU General Public License v2.0**
  (arquivo `LICENSE`).
- O código-base do upstream é apenas referenciado por link
  (https://github.com/ps4-linux/ps4-linux-loader) e **não é redistribuído
  aqui em sua totalidade** até que a licença seja esclarecida.
- **Nenhum binário do loader, nenhum dump de firmware, nenhuma chave e
  nenhum arquivo da Sony** é distribuído neste repositório.

## Dúvida registrada (pendente)

Se o mantenedor do upstream publicar uma licença ou esclarecer os termos,
este repositório será ajustado para segui-la — inclusive trocando a licença
das alterações, se necessário. Quem for reutilizar este trabalho deve fazer
sua própria auditoria de licenças arquivo a arquivo antes de redistribuir
um binário combinado.
