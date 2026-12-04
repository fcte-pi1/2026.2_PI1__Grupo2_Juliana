# Arquitetura Sistêmica Integrada

Este documento apresenta a visão ponta a ponta do **Micromouse Grupo 2**, integrando os quatro subsistemas do projeto — **Estruturas**, **Energia**, **Hardware (Eletrônica)** e **Software (Firmware, Back-end e Front-end)** — em uma arquitetura única.

- Detalhes individuais: [`4.1 Estruturas`](./4.1%20-%20Projeto%20conceitual%20de%20estruturas.md) | [`4.2 Energia`](./4.2%20-%20Projeto%20conceitual%20de%20energia.md) | [`4.3 Hardware`](./4.3%20-%20Projeto%20conceitual%20de%20hardware.md) | [`4.4.3 Software`](./4.4.3%20-%20Arquitetura%20da%20Solucao.md) | [`4.4.7 Contrato de Telemetria`](./4.4.7%20-%20Contrato%20de%20Telemetria.md)

---

## 1. Diagrama de Integração Ponta a Ponta

```mermaid
flowchart LR
  subgraph ENERGIA["Energia (hw/ + 4.2)"]
    LIPO["LiPo 2S (7,4 V)"] --> MP["2x MP1584 Step-Down"]
    LIPO --> INA["INA226 (I2C)"]
  end

  subgraph HARDWARE["Hardware & Mecânica (hw/ + mec/)"]
    VL["3x VL53L0X (I2C + XSHUT 16/17/4)"]
    BNO["BNO085 IMU (I2C + INT 19 / RST 18)"]
    ENC["2x Encoders N20 (VP/VN, 34/35)"]
    DRV["DRV8833 (25/26, 27/33, SLEEP 32)"] --> MOT["2x Motores N20 + Rodas 34 mm"]
  end

  subgraph FIRMWARE["Firmware ESP32-DEVKIT-V1 (src/firmware/)"]
    C0["Núcleo 0: Sensores, DRV8833, Wi-Fi/WebSocket (5 Hz), OTA"]
    C1["Núcleo 1 (IRAM): Labirinto + Flood Fill + Modo Automático"]
    C0 <-->|"Filas / Estado em RAM"| C1
  end

  subgraph WEB["Sistema Web (src/backend/ + src/frontend/)"]
    API["FastAPI (REST + WebSocket + CRC16)"]
    DB[("PostgreSQL 16 + Alembic")]
    UI["React 19 + Vite (Canvas 2D MazeMap)"]
    API <--> DB
    API <-->|"WS /ws/painel + REST"| UI
  end

  MP -->|"5 V / 3,3 V"| FIRMWARE
  MP -->|"Alimentação motores"| DRV
  VL --> C0
  BNO --> C0
  INA --> C0
  ENC --> C0
  C0 --> DRV
  C0 <-->|"WS <JSON>|<CRC16> (200 ms) + ack"| API
```

---

## 2. Fluxo de Dados e Responsabilidades por Subsistema

### 2.1. Estruturas (`mec/`)
- **Envelope:** chassi em 3 patamares (base, patamar intermediário de sensores e topo/placa perfurada) respeitando o limite de **16,5 × 16,5 cm** para navegar células de **18 × 18 cm**.
- **Locomoção:** tração diferencial com 2 micromotores N20, rodas emborrachadas de 34 mm e apoio traseiro por esfera deslizante (*ball caster*).
- **Acoplamento:** suportes dos sensores **VL53L0X** alinhados à frente e às laterais para leitura perpendicular às paredes brancas de 5 cm.

### 2.2. Energia (`hw/` e `4.2`)
- **Fonte:** bateria **LiPo 2S (6,4 V a 8,4 V)**.
- **Regulação:** conversores step-down **MP1584** isolam e estabilizam a alimentação lógica (ESP32 e sensores) em relação aos picos de corrente dos motores.
- **Monitoramento:** o módulo **INA226** mede a tensão da bateria e, quando disponível no barramento de shunt, a corrente; na montagem atual, o firmware complementa com `corrente_estimada_ma` calculada pelo modelo dos motores (`4.4.7`).

### 2.3. Hardware e Pinagem Real (`hw/` e `src/firmware/src/pinos.h`)
- **Barramento I2C (`SDA=21`, `SCL=22`):** compartilhado entre os 3 **VL53L0X** (endereços atribuídos no boot via `XSHUT` nos pinos `16`, `17`, `4`), **BNO085** (`INT=19`, `RST=18`) e **INA226**.
- **Atuação e Odometria:** **DRV8833** (`IN1..IN4` nos pinos `25, 26, 27, 33`; `SLEEP=32`) e encoders nos pinos `36/39` (esquerda) e `34/35` (direita).
- **Interface local:** botão `BOOT` (`pino 0`) para iniciar/encerrar corridas sem computador e `LED` (`pino 2`).

### 2.4. Firmware (`src/firmware/`)
- **Separação Dual-Core:**
  - **Núcleo 0:** executa o loop principal do Arduino (`-DARDUINO_RUNNING_CORE=0`), aquisição de sensores, controle de motores/PID e tarefa assíncrona de telemetria Wi-Fi (`telemetria_wifi.cpp`) + OTA.
  - **Núcleo 1 (IRAM):** executa `navegacao_nucleo1.cpp` (atualização de paredes e recálculo do **Flood Fill**), protegido contra o defeito de 1 bit na cache do núcleo 1 por meio da macro `NUCLEO1` e do script `nucleo1_verificar.py`.
- **Independência de Rede (`RNF15-S`):** se o Wi-Fi cair, o robô continua resolvendo o labirinto normalmente e armazena os quadros no `buffer_telemetria` para retransmissão quando a conexão retornar.

### 2.5. Back-end e Persistência (`src/backend/`)
- **FastAPI + Uvicorn:** recebe quadros WebSocket do robô, valida integridade via **CRC-16**, envia `ack`, associa mensagens à corrida em andamento via `num_corrida_robo` e retransmite em tempo real para o painel web.
- **PostgreSQL 16 + SQLAlchemy 2 + Alembic:** armazena `labirinto`, `corrida`, `leitura_telemetria` e `log_evento`, com exportação em CSV (`/exportacao/corridas.csv`, `/exportacao/logs.csv`).

### 2.6. Front-end (`src/frontend/`)
- **React 19 + Vite:** exibe o mapa do labirinto em tempo real via **Canvas 2D** (`MazeMap.jsx`), alertas de conexão e bateria (`ConnectionAlert.jsx`), histórico de corridas e logs de eventos/erros.
