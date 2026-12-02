# Roadmap Técnico do Projeto — Micromouse Grupo 2

Este roadmap consolida as fases técnicas do projeto com base nos artefatos reais do repositório e no planejamento macro de [`docs/5 - Cronograma.md`](../5%20-%20Cronograma.md).

---

## Visão Geral das Fases

```text
F1 Iniciação & TAP ──▶ F2 Planejamento & Projeto Conceitual ──▶ F3 Construção por Subsistema
                                                                        │
F5 Apresentação Final & Encerramento ◀── F4 Integração & Validação ◀────┘
```

| Fase | Escopo Principal | Artefatos-Chave no Repositório | Status |
|---|---|---|---|
| **1. Iniciação e Planejamento** | TAP, Requisitos, EAP, Cronograma e Orçamento | [`1 - TAP.md`](../1%20-%20TAP.md), [`2 - Requisitos.md`](../2%20-%20Requisitos.md), [`3 - EAP.md`](../3%20-%20EAP.md), [`5 - Cronograma.md`](../5%20-%20Cronograma.md), [`6 - Orçamento.md`](../6%20-%20Orçamento.md) | Concluída |
| **2. Mecânica e Estruturas** | Chassi em 3 patamares (≤ 16,5 cm), suportes N20, roda boba, CAD e montagem | [`mec/`](../../mec/README.md), [`4.1`](../4.1%20-%20Projeto%20conceitual%20de%20estruturas.md), [`7.1`](../7.1%20-%20Testes%20de%20estrutura.md) | Concluída / Ajustes finais de CAD |
| **3. Energia e Eletrônica** | LiPo 2S (7,4 V), MP1584, INA226, ESP32-DEVKIT-V1, DRV8833, 3× VL53L0X, BNO085, placa perfurada | [`hw/`](../../hw/README.md), [`4.2`](../4.2%20-%20Projeto%20conceitual%20de%20energia.md), [`4.3`](../4.3%20-%20Projeto%20conceitual%20de%20hardware.md), [`7.2`](../7.2%20-%20Testes%20de%20energia.md), [`7.3`](../7.3%20-%20Testes%20de%20hardware.md) | Concluída |
| **4. Controle e Movimento (Firmware)** | Drivers de motores N20, encoders, filtro de mediana nos VL53L0X, calibração de giro e controle PID/alinhamento | [`src/firmware/lib/movimento/`](../../src/firmware/lib/movimento/), [`src/firmware/lib/sensores/`](../../src/firmware/lib/sensores/) | Validada em bancada e pista |
| **5. Mapeamento e Flood Fill** | Representação do labirinto (4×4, 8×4, 12×4), algoritmo Flood Fill no núcleo 1 (IRAM) e máquina de estados autônoma | [`src/firmware/lib/labirinto/`](../../src/firmware/lib/labirinto/), [`src/firmware/lib/navegacao/`](../../src/firmware/lib/navegacao/), [`docs/guias/navegacao-flood-fill.md`](../guias/navegacao-flood-fill.md) | Validada (simulação + corrida real) |
| **6. Telemetria e Sistema Web** | Contrato JSON+CRC16 sobre WebSocket (5 Hz), buffer de queda, backend FastAPI + PostgreSQL 16 + Alembic, painel React 19 | [`4.4.7`](../4.4.7%20-%20Contrato%20de%20Telemetria.md), [`src/backend/`](../../src/backend/README.md), [`src/frontend/`](../../src/frontend/README.md), [`src/e2e/`](../../src/e2e/README.md) | Concluída (`CT-S01` a `CT-S17`) |
| **7. Integração e Apresentação no Lab** | Testes integrados `5.1` a `5.22`, consolidação `7.5`, apresentação nos labirintos (4×4, 8×4, 12×4), avaliação da equipe (`8`) e encerramento (`9`) | [`docs/integracao/`](../integracao/README.md), [`7.5`](../7.5%20-%20Testes%20de%20integração.md), [`8`](../8%20-%20Avaliação%20de%20desempenho.md), [`9`](../9%20-%20Relatório%20de%20encerramento%20do%20projeto.md) | Em andamento (Reta final) |

---

## Detalhamento por Frente Técnica

### Mecânica e Estruturas (`mec/`)
- Projeto conceitual em patamares com espaçadores M3 de nylon (15 mm e 30 mm) respeitando envelope máximo de **16,5 × 16,5 cm**.
- Motores N20 com suporte impresso em 3D, rodas emborrachadas de 34 mm e esfera deslizante (*ball caster*).
- Testes estruturais documentados em `7.1` e integração física (`5.1` a `5.8`).

### Eletrônica e Energia (`hw/`)
- Alimentação por bateria **LiPo 2S (7,4 V nominais / 6,4–8,4 V úteis)** regulada por conversores step-down **MP1584**.
- Sensoriamento com **3× VL53L0X** (multiplexados por pinos `XSHUT`), IMU **BNO085** (orientação/yaw), encoders nos motores N20 e monitor **INA226**.
- Mapeamento físico validado em `src/firmware/src/pinos.h` e `7.3 - Testes de hardware.md`.

### Controle, PID e Navegação (`src/firmware/`)
- **Núcleo 0:** loop Arduino, leitura de sensores, controle de motores via **DRV8833** e tarefa assíncrona de telemetria Wi-Fi (`telemetria_wifi.cpp`) + OTA.
- **Núcleo 1:** tarefa dedicada à atualização de paredes e recálculo do **Flood Fill** (`navegacao_nucleo1.cpp`), protegida em IRAM (`NUCLEO1`).
- **Robustez:** modo automático (`modo_automatico.cpp`) com fallback de giro por encoders caso o BNO085 não esteja disponível, além de detecção de retirada da pista.

### Software de Telemetria (`src/backend/`, `src/frontend/`, `src/e2e/`)
- **Backend (Python 3.13 / FastAPI):** ingestão WebSocket, validação CRC-16, persistência em PostgreSQL 16 (SQLAlchemy 2 + Alembic) e exportação CSV.
- **Frontend (React 19 / Vite):** painel em tempo real com mapa do labirinto em Canvas 2D (`MazeMap`), alertas de conexão/bateria, histórico e logs.
- **Validação E2E (Playwright):** suíte automatizada (`CT-S01` a `CT-S17`) com simulador (`simulador.py`) e cenário dedicado para robô real (`CT-S04`).

### Próximos Marcos (Apresentação Final)
1. Fechar validações finais de pista nos labirintos **4×4**, **8×4** e **12×4** com telemetria ativa.
2. Executar o [`CHECKLIST_APRESENTACAO.md`](./CHECKLIST_APRESENTACAO.md) antes da demonstração no laboratório dos professores.
3. Após a apresentação, preencher a Avaliação de Desempenho da Equipe ([`8 - Avaliação de desempenho.md`](../8%20-%20Avaliação%20de%20desempenho.md)) e finalizar o Relatório de Encerramento ([`9 - Relatório de encerramento do projeto.md`](../9%20-%20Relatório%20de%20encerramento%20do%20projeto.md)).
