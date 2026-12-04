# Micromouse — Grupo 2 (PI1 2026.2)

Projeto Integrador de Engenharia 1 (UnB / FCTE — 2026.2, orientação da Prof.ª Juliana Petrocchi Rodrigues): desenvolvimento de um robô autônomo estilo **Micromouse** (dimensões máximas de **16,5 × 16,5 cm**) capaz de explorar e resolver labirintos desconhecidos (**4×4**, **8×4** e **12×4** células de 18 cm) com **telemetria em tempo real** em um sistema web.

---

## Arquitetura Resumida

- **Estruturas (`mec/`):** chassi em 3 patamares com espaçadores M3, suportes impressos em 3D para motores N20, rodas de 34 mm e *ball caster*.
- **Energia e Eletrônica (`hw/`):** bateria LiPo 2S (7,4 V), step-downs MP1584, monitor INA226, ESP32-DEVKIT-V1, driver DRV8833, 3× sensores ToF VL53L0X, IMU BNO085 e encoders.
- **Firmware (`src/firmware/`):** C++ (PlatformIO / Arduino-ESP32), **Núcleo 0** para sensores, motores e WebSocket (5 Hz, `<JSON>|<CRC16>`) + OTA, e **Núcleo 1 (IRAM)** para mapeamento e **Flood Fill**.
- **Sistema Web (`src/backend/`, `src/frontend/`, `src/e2e/`):** API Python 3.13 / FastAPI + PostgreSQL 16 (SQLAlchemy 2 + Alembic), painel React 19 + Vite (Canvas 2D) e suíte E2E Playwright (`CT-S01` a `CT-S17`).

Veja o diagrama completo ponta a ponta em [`docs/arquitetura-sistema.md`](docs/arquitetura-sistema.md).

---

## Estrutura do Repositório

| Pasta | Conteúdo | Documentação |
|---|---|---|
| `docs/` | Documentação de projeto, gestão, arquitetura, testes e evidências | [`docs/README.md`](docs/README.md) |
| `docs/gestao/` | Metodologia, roadmap técnico, ADRs, checklist de apresentação e atas | [`docs/gestao/METODOLOGIA.md`](docs/gestao/METODOLOGIA.md) |
| `mec/` | Modelos CAD (SolidWorks/STEP/STL), desenhos técnicos e evidências estruturais | [`mec/README.md`](mec/README.md) |
| `hw/` | Diagrama de blocos, esquemático elétrico, datasheets e testes de bancada | [`hw/README.md`](hw/README.md) |
| `src/firmware/` | Firmware ESP32, bibliotecas de navegação/controle, testes unitários e simulados | [`src/firmware/README.md`](src/firmware/README.md) |
| `src/backend/` | API FastAPI, WebSocket, persistência PostgreSQL e simulador de telemetria | [`src/backend/README.md`](src/backend/README.md) |
| `src/frontend/` | Painel web em React 19 + Vite (mapa do labirinto, alertas, histórico e logs) | [`src/frontend/README.md`](src/frontend/README.md) |
| `src/e2e/` | Testes ponta a ponta com Playwright e simulador | [`src/e2e/README.md`](src/e2e/README.md) |

---

## Guia Rápido de Execução

### 1. Banco de Dados e Back-end
```bash
cd src/backend
docker compose up -d
python -m venv .venv
# Linux/macOS: source .venv/bin/activate | Windows: .venv\Scripts\activate
pip install -r requirements-dev.txt
cp .env.example .env
alembic upgrade head
uvicorn app.main:app --host 0.0.0.0 --port 8000
```

### 2. Front-end
```bash
cd src/frontend
npm ci
npm run dev
```
Acesse `http://localhost:5173`.

### 3. Simulador (sem o robô físico) e Testes E2E
```bash
# Simular uma corrida no terminal (com backend e frontend rodando)
cd src/backend && python simulador.py --semente 42

# Rodar suíte E2E completa
cd src/e2e && npx playwright test
```

### 4. Firmware (ESP32 e Testes Nativos)
```bash
cd src/firmware
pio test -e native            # testes unitários e de física simulada no PC
pio run -e esp32dev -t upload # compila e grava no ESP32 (com bateria desligada)
```

---

## Documentação Essencial

- **Gestão e Operação:** [`Metodologia`](docs/gestao/METODOLOGIA.md) · [`Roadmap`](docs/gestao/ROADMAP.md) · [`Decisões Técnicas (ADRs)`](docs/gestao/DECISOES_TECNICAS.md) · [`Checklist de Apresentação`](docs/gestao/CHECKLIST_APRESENTACAO.md) · [`Atas`](docs/gestao/atas/README.md)
- **Engenharia:** [`Arquitetura Sistêmica`](docs/arquitetura-sistema.md) · [`Contrato de Telemetria`](docs/4.4.7%20-%20Contrato%20de%20Telemetria.md) · [`Simulação`](docs/simulacao.md) · [`Testes de Integração`](docs/integracao/README.md)
- **Equipe e Escopo:** [`1 - TAP`](docs/1%20-%20TAP.md) · [`2 - Requisitos`](docs/2%20-%20Requisitos.md) · [`5 - Cronograma`](docs/5%20-%20Cronograma.md) · [`6 - Orçamento`](docs/6%20-%20Orçamento.md)

> [!IMPORTANT]
> Não versionar arquivos maiores que **5 MB** no Git (vídeos devem ser hospedados externamente e referenciados por link) e nunca subir `.env`, `credenciais.h`, `banco.db` ou pastas de build.
