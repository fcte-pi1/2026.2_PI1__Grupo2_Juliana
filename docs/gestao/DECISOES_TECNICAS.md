# Registro de Decisões Técnicas (ADRs)

Este documento registra as principais decisões arquiteturais e de engenharia identificadas no hardware, firmware e software do **Micromouse — Grupo 2**.

---

## Modelo para Novas Decisões

```markdown
## ADR-XXX — Título da Decisão
- **Status:** Proposta | Aceita | Substituída
- **Contexto:** Qual problema técnico ou restrição motivou a decisão.
- **Decisão:** O que foi escolhido.
- **Alternativas Consideradas:** Outras opções avaliadas.
- **Consequências:** Impactos positivos, limitações e cuidados decorrentes.
```

---

## Decisões Registradas

### ADR-001 — Microcontrolador ESP32-DEVKIT-V1 e Execução Dual-Core Assimétrica
- **Status:** Aceita
- **Contexto:** O robô precisa executar navegação (Flood Fill + controle de motores) em tempo real e, simultaneamente, enviar telemetria via Wi-Fi sem travar o loop de controle. Além disso, testes de bancada (`7.3`, testes `3.11` e `3.18`) identificaram um bit defeituoso na cache de flash do núcleo 1 na placa ESP32 utilizada.
- **Decisão:** Adotar o **ESP32-DEVKIT-V1** com Arduino-ESP32 fixado em `espressif32@7.1.3`, fixar o loop Arduino e a tarefa Wi-Fi/WebSocket no **Núcleo 0** (`-DARDUINO_RUNNING_CORE=0`), e isolar a tarefa de navegação/Flood Fill (`navegacao_nucleo1.cpp`) no **Núcleo 1** executando em **IRAM** (`NUCLEO1`), com verificação automática pós-compilação (`nucleo1_verificar.py`) e flags `-fno-jump-tables -fno-tree-switch-conversion`.
- **Alternativas Consideradas:** Usar apenas o núcleo 0 para tudo (risco de latência na navegação durante reconexões Wi-Fi) ou substituir todo o hardware próximo à entrega.
- **Consequências:** Navegação determinística sem travamentos por cache; toda nova função chamada pelo núcleo 1 deve receber a marcação `NUCLEO1`.

### ADR-002 — Conjunto de Sensores (3× VL53L0X + BNO085 + Encoders + INA226)
- **Status:** Aceita
- **Contexto:** O robô precisa medir paredes frontal e laterais em células de 18 cm, controlar giros de 90°/180° com precisão, medir deslocamento linear e monitorar tensão/corrente da bateria LiPo 2S.
- **Decisão:** Utilizar **3 sensores ToF VL53L0X** no barramento I2C (pinos 21/22) com troca dinâmica de endereço via pinos `XSHUT` (`16`, `17`, `4`), IMU **BNO085** para orientação (yaw), **encoders** nos motores N20 para odometria/PID e **INA226** para leitura energética.
- **Alternativas Consideradas:** Sensores ultrassônicos (baixa resolução angular em corredores estreitos) ou apenas IR analógico (maior sensibilidade à iluminação ambiente).
- **Consequências:** Leituras milimétricas estáveis com filtro de mediana (`filtro_distancia.cpp`). Como o shunt do INA226 não ficou no caminho principal da bateria na montagem física e o BNO085 pode apresentar falhas pontuais, o firmware prevê fallback por **encoders para giro** e **estimativa de corrente** via modelo dos motores (`corrente_estimada_ma`).

### ADR-003 — Atuação com Motores N20 e Driver DRV8833
- **Status:** Aceita
- **Contexto:** Restrição dimensional de 16,5 cm e alimentação por bateria LiPo 2S (7,4 V), exigindo driver compacto de baixa queda de tensão.
- **Decisão:** Utilizar dois micromotores **N20 com redução e encoders** acionados por driver duplo **DRV8833** (pinos `25/26`, `27/33` e `SLEEP` no pino `32`), com pinagem real ajustada em `src/firmware/src/pinos.h` após validação em bancada.
- **Alternativas Consideradas:** Ponte H L298N (muito grande e com queda de tensão elevada) ou TB6612FNG.
- **Consequências:** Conjunto compacto e leve; atenção especial à inversão física documentada dos encoders em relação ao esquema conceitual inicial (`VP/VN` para roda esquerda).

### ADR-004 — Algoritmo de Navegação Flood Fill com Abstração `RoboFisico`
- **Status:** Aceita
- **Contexto:** O robô deve explorar labirintos desconhecidos (4×4, 8×4 e 12×4) a partir de um beco sem saída até o canto diagonalmente oposto, sem intervenção humana.
- **Decisão:** Implementar **Flood Fill** (`src/firmware/lib/navegacao/floodfill.cpp`) desacoplado do hardware por meio da interface `RoboFisico` (`lib/movimento/`). Isso permite testar a lógica inteira no computador com `robo_simulado.h` e `robo_fisico_simulado.h` via PlatformIO `native` + Unity.
- **Alternativas Consideradas:** Seguidor de parede esquerda/direita (não garante caminho mínimo nem resolve labirintos com laços) ou acoplamento direto dos algoritmos aos registradores do ESP32.
- **Consequências:** Alta testabilidade em PC antes de gravar no robô e fácil manutenção das regras de navegação.

### ADR-005 — Protocolo de Telemetria WebSocket (5 Hz) com CRC-16 e Buffer de Queda
- **Status:** Aceita
- **Contexto:** O sistema web precisa exibir posição, paredes, velocidade, bateria e valor do Flood Fill em tempo real, tolerando oscilações de Wi-Fi sem perder dados nem travar o robô.
- **Decisão:** Definir contrato versionado (`docs/4.4.7 - Contrato de Telemetria.md`) sobre **WebSocket** em frames `<JSON>|<CRC16>` a **5 Hz (200 ms)**, com confirmação `ack` e buffer circular para retransmissão (`buffer_telemetria.cpp`).
- **Alternativas Consideradas:** Requisições HTTP REST periódicas (maior overhead de cabeçalhos e latência) ou MQTT com broker adicional.
- **Consequências:** Baixa latência no dashboard, integridade garantida pelo CRC-16 e independência da navegação caso o Wi-Fi caia (`RNF15-S`).

### ADR-006 — Stack Web (FastAPI + PostgreSQL 16 + React 19) e E2E Isolado
- **Status:** Aceita
- **Contexto:** Necessidade de persistência relacional confiável das corridas, exportação CSV e painel interativo em tempo real, com testes automatizados em CI.
- **Decisão:** Backend em **Python 3.13 + FastAPI + SQLAlchemy 2 + Alembic** persistindo em **PostgreSQL 16** (via Docker Compose); Frontend em **React 19 + TypeScript/JSX + Vite** com renderização do labirinto em **Canvas 2D**; suíte E2E em **Playwright** usando banco separado (`micromouse_e2e`) e simulador (`simulador.py`).
- **Alternativas Consideradas:** SQLite em produção (menor aderência a concorrência e restrições de integridade) ou bibliotecas pesadas de gráficos para o labirinto.
- **Consequências:** Suíte E2E determinística e isolada dos dados reais do usuário, com cobertura validada para `CT-S01` a `CT-S17`.
