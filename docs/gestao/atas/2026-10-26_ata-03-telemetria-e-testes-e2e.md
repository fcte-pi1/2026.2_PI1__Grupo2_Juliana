# Ata 03 — Contrato de Telemetria, Simulador e Suíte E2E

- **Data:** 2026-10-26
- **Participantes:** Equipe de Software (Firmware, Back-end e Front-end)
- **Objetivo:** Validar o contrato de telemetria ponta a ponta com simulador e testes automatizados antes da integração final no robô físico.

## 1. Pautas Discutidas
- Fechamento do **Contrato de Telemetria (`4.4.7`)**: formato `<JSON>|<CRC16>` a 5 Hz (200 ms), eventos (`inicio`, `fim`, `erro`, `bateria_critica`), `ack` e buffer de retransmissão.
- Validação do simulador Python (`src/backend/simulador.py`) e do ambiente isolado de testes E2E com Playwright (`micromouse_e2e` em portas `18000`/`15173`).
- Registro das evidências dos casos `CT-S01` a `CT-S17` em `docs/evidencias/`.

## 2. Decisões Tomadas
- Manter banco e portas dedicados para E2E para não interferir no banco local de desenvolvimento.
- Exigir execução determinística nos testes E2E (uso de `--semente` e proibição de `sleep` fixo).
- Remover tabela `usuario` e autenticação do escopo do banco (migração `0005`), simplificando a operação no laboratório.

## 3. Encaminhamentos
- Avançar nos testes com o robô físico real (`CT-S04` robô real) e na integração dos sensores ao firmware.
