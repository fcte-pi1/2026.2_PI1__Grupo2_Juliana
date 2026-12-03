# Ata 02 — Requisitos, Arquitetura de Software e Seleção de Hardware

- **Data:** 2026-09-30
- **Participantes:** Líderes e integrantes das frentes de Estruturas, Energia, Eletrônica e Software
- **Objetivo:** Fechar a especificação conceitual dos subsistemas e a arquitetura da solução.

## 1. Pautas Discutidas
- Definição dos componentes principais de hardware e energia: **ESP32-DEVKIT-V1**, **3× VL53L0X**, **BNO085**, **INA226**, driver **DRV8833**, motores **N20 com encoders**, reguladores **MP1584** e bateria **LiPo 2S (7,4 V)**.
- Modelagem estrutural do chassi em 3 patamares com espaçadores M3 e suporte impresso em 3D para os motores.
- Definição da arquitetura de software (`4.4.3`), persistência (`4.4.4`), backlog (`4.4.1`) e roteiro de testes funcionais (`4.4.6`).

## 2. Decisões Tomadas
- Adoção do algoritmo **Flood Fill** no firmware (C++ / PlatformIO) com separação entre lógica pura (`lib/`) e acesso ao hardware (`src/`).
- Adoção da stack web **FastAPI + PostgreSQL 16 + Alembic** no backend e **React 19 + Vite (Canvas 2D)** no frontend.
- Comunicação em tempo real via **WebSocket** com protocolo versionado.

## 3. Encaminhamentos
- Consolidar documentos conceituais `4.1` a `4.4` e `5 - Cronograma.md` / `6 - Orçamento.md`.
- Iniciar prototipação física do chassi/placa perfurada e desenvolvimento dos módulos de software.
