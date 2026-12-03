# Ata 04 — Integração Hardware-Firmware e Ajustes de Bancada

- **Data:** 2026-11-24
- **Participantes:** Equipe de Eletrônica, Energia, Estruturas e Firmware
- **Objetivo:** Resolver anomalias encontradas na placa física montada e consolidar os testes de integração `5.1` a `5.22`.

## 1. Pautas Discutidas
- Diagnóstico de travamento `IllegalInstruction` no núcleo 1 da placa ESP32 atual (defeito de 1 bit na cache do núcleo 1, registrado em `7.3`).
- Divergências entre o esquema conceitual e a placa perfurada montada: pinos dos encoders invertidos (`VP/VN` na roda esquerda), troca de `XSHUT` esquerdo/frontal (`16` e `17`) e ausência do shunt do INA226 no caminho principal da bateria.
- Necessidade de evitar conflitos de merge na edição paralela do documento `7.5 - Testes de integração.md`.

## 2. Decisões Tomadas
- Fixar `espressif32@7.1.3`, rodar Arduino e Wi-Fi no **Núcleo 0** e executar a navegação/Flood Fill no **Núcleo 1 em IRAM** (`NUCLEO1`), com verificação automática via `nucleo1_verificar.py`.
- Atualizar `src/firmware/src/pinos.h` para refletir a placa real e adicionar `corrente_estimada_ma` opcional no contrato de telemetria (`4.4.7`), além de fallback sem BNO085 usando encoders.
- Adotar documentação modular em `docs/integracao/5.X-*.md` com consolidação automática via `scripts/consolidar_integracao.py`.

## 3. Encaminhamentos
- Finalizar aprovação dos testes `5.1` a `5.22` e validar corridas completas nos labirintos físicos.
