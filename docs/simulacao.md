# Simulação e Validação de Algoritmos

Antes de executar corridas no labirinto físico, o **Micromouse Grupo 2** valida navegação, controle e telemetria em duas camadas complementares de simulação no computador:

1. **Simulação embarcada em C++ (`PlatformIO native` + Unity):** valida Flood Fill, detecção de paredes, controle de movimento e física simplificada do robô.
2. **Simulador de Telemetria em Python (`src/backend/simulador.py`):** valida o protocolo WebSocket, persistência no PostgreSQL, dashboard React e suíte E2E Playwright.

---

## 1. Simulação de Firmware e Física (`src/firmware/test/`)

A lógica pura do firmware fica isolada em `src/firmware/lib/` e é compilada nativamente no PC (sem ESP32) com o ambiente `native` do PlatformIO:

| Arquivo / Módulo | Papel na Simulação |
|---|---|
| `src/firmware/test/desenhos_labirintos.h` | Mapas de referência (4×4, 8×4, 12×4 e cenários com laços/becos) |
| `src/firmware/test/robo_simulado.h` | Simulação lógica de pose, leitura de paredes e avanço célula a célula |
| `src/firmware/test/robo_fisico_simulado.h` | Modelo físico simplificado: dinâmica dos motores, encoders, giroscópio, 3 sensores VL53L0X e colisão |
| `src/firmware/test/test_floodfill/` | Testes unitários do algoritmo Flood Fill |
| `src/firmware/test/test_modo_automatico/` | Testes da máquina de estados autônoma (exploração, retorno e corrida rápida) |
| `src/firmware/test/test_movimento/` | Execução completa de corrida usando `robo_fisico_simulado.h` |
| `src/firmware/test/test_calibracao_giro/` | Validação da rotina de calibração de giro |
| `src/firmware/test/test_filtro/`, `test_bateria/`, `test_crc16/`, `test_telemetria/` | Filtros de sensores, cálculo de bateria, CRC-16 e buffer de retransmissão |

### Como executar
```bash
cd src/firmware
pio test -e native
```
*(Requer compilador `gcc`/`g++` instalado; no Windows, MinGW no `PATH`.)*

---

## 2. Simulador de Telemetria e Labirinto Web (`src/backend/simulador.py`)

O script `src/backend/simulador.py` emula o comportamento de rede de um ESP32 enviando quadros `<JSON>|<CRC16>` via WebSocket para o backend FastAPI, seguindo exatamente [`docs/4.4.7 - Contrato de Telemetria.md`](./4.4.7%20-%20Contrato%20de%20Telemetria.md).

### O que ele permite testar sem o robô físico
- Criação e encerramento de corridas (`inicio` / `fim`) em labirintos 4×4, 8×4 e 12×4.
- Renderização de paredes, posição, orientação e `valor_flood` em tempo real no `MazeMap`.
- Simulação determinística com `--semente` (garante o mesmo labirinto e trajetória entre execuções).
- Cenários de falha: pacote corrompido (`CT-S03`), bateria crítica (`CT-S05`), queda/reconexão de rede (`CT-S06`) e tentativa abortada (`CT-S08`).

### Como executar manualmente (com backend e frontend ativos)
```bash
cd src/backend
python simulador.py --semente 42
```

### Como é usado na suíte E2E (`src/e2e/`)
O Playwright (`src/e2e/`) aciona automaticamente o `simulador.py` na velocidade real (sem `--intervalo`) contra um banco PostgreSQL separado (`micromouse_e2e`) e portas próprias (`18000` e `15173`):

```bash
cd src/e2e
npx playwright test
```
