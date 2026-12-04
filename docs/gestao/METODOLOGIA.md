# Metodologia de Trabalho e Fluxo de Desenvolvimento

Este documento define o fluxo de trabalho, a organização da equipe, o padrão Git/GitHub e a rotina de revisão e testes do **Micromouse — Grupo 2 (PI1 2026.2)**.

---

## 1. Organização da Equipe e Cadência

A equipe multidisciplinar (17 integrantes distribuídos entre **Estruturas**, **Energia**, **Eletrônica** e **Software**) opera com acompanhamento semanal alinhado às aulas práticas da disciplina e ao quadro Kanban no **GitHub Projects**:

- **Planejamento e Revisão (Semanal):** revisão das entregas da semana, atualização do status das *issues* no GitHub Projects e redistribuição de gargalos entre as frentes.
- **Execução por Frentes e Integração:** cada subsistema avança em suas entregas e converge nos marcos de integração registrados em [`docs/integracao/`](../integracao/README.md).
- **Rastreabilidade:** toda atividade técnica deve possuir uma *issue* vinculada, *milestone* correspondente (ex.: `AP18 - Testes de Integração`, `AP20 - Encerramento`) e *labels* de área/tipo.

---

## 2. Fluxo Git, Branches e Pull Requests

### 2.1. Branches principais
- `main`: branch estável com documentação consolidada e código validado para apresentação.
- `develop`: branch de integração contínua das entregas de desenvolvimento.

### 2.2. Nomenclatura de branches de trabalho
Crie sempre uma branch específica a partir da base atualizada (`main` ou `develop`, conforme o fluxo da entrega):

| Prefixo | Uso | Exemplo |
|---|---|---|
| `feat/` | Nova funcionalidade em firmware, backend ou frontend | `feat/218-painel-tempo-real` |
| `fix/` | Correção de bug ou ajuste técnico | `fix/219-labirinto-fechado-saida` |
| `docs/` | Documentação, atas, relatórios e evidências | `docs/291-consolidar-7.5` |
| `test/` | Testes unitários, E2E ou validação integrada | `test/robo-integrado` |
| `chore/` | Organização do repositório, CI/CD e scripts | `chore/162-estrutura-repositorio-ci` |

### 2.3. Padrão de Commits
Adota-se o padrão **Conventional Commits** em português ou inglês, de forma objetiva e no imperativo:

```text
<tipo>(<escopo>): <descrição curta>
```

Exemplos reais do projeto:
- `feat(firmware): robô completa o labirinto sem BNO085`
- `fix(firmware): ajusta pinagem dos encoders e XSHUT`
- `docs(gestao): adiciona metodologia, roadmap e ADRs do projeto`
- `test(e2e): adiciona evidências do CT-S04 com robô real`

### 2.4. Pull Requests e Code Review
1. Todo PR deve preencher o modelo em [`.github/PULL_REQUEST_TEMPLATE.md`](../../.github/PULL_REQUEST_TEMPLATE.md), vinculando a *issue* com `Refs #NNN` ou `Closes #NNN`.
2. **Regra de ouro para documentação de integração:** nunca editar [`docs/7.5 - Testes de integração.md`](../7.5%20-%20Testes%20de%20integração.md) manualmente; edite apenas o arquivo modular em `docs/integracao/5.X-*.md` e consolide via `py scripts/consolidar_integracao.py`.
3. **Limite de tamanho no Git:** não versionar arquivos maiores que **5 MB** (vídeos devem ser hospedados externamente e referenciados por link) nem artefatos locais (`.env`, `banco.db`, `.pio/`, `node_modules/`).
4. **Revisão:** ao menos 1 revisão de colega da frente afetada (ou da gerência em PRs transversais) antes do *merge*, além da aprovação do pipeline de CI (`.github/workflows/ci.yml`).

---

## 3. Rotina de Testes de Software e Bancada Embarcada

A rotina contínua de testes automatizados e de bancada concentra-se na frente de **Software (Firmware, Backend, Frontend e E2E)**:

| Camada | Ferramenta / Ambiente | O que valida | Comando principal |
|---|---|---|---|
| **Firmware (lógica pura)** | PlatformIO `native` + Unity (`src/firmware/test/`) | Labirinto, Flood Fill, modo automático, filtros, CRC16, buffer e física simulada | `pio test -e native` |
| **Firmware (bancada ESP32)** | PlatformIO `src/firmware/src/bancada/` | Barramento I2C, VL53L0X, BNO085, encoders, núcleo 1 e diagnóstico | `pio run -e <teste> -t upload` |
| **Firmware (verificação IRAM)** | Scripts Python no build (`nucleo1_verificar.py`) | Garante que funções do núcleo 1 não caiam em flash/bit defeituoso | Automático no `pio run -e esp32dev` |
| **Backend** | `pytest` (`src/backend/tests/`) | Protocolo, WebSocket, corridas, logs, restrições e exportação CSV | `pytest` |
| **Frontend** | Vitest + Testing Library + oxlint (`src/frontend/`) | Componentes (`MazeMap`, `ConnectionAlert`), `Dashboard` e tipagem/build | `npm test && npm run lint && npm run build` |
| **E2E (Simulado)** | Playwright + `simulador.py` (`src/e2e/`) | Fluxo ponta a ponta CT-S01 a CT-S17 com banco `micromouse_e2e` isolado | `npx playwright test` |
| **E2E (Robô real)** | Playwright (`playwright.robo-real.config.ts`) | Latência e recepção Wi-Fi reais do ESP32 | `npx playwright test -c playwright.robo-real.config.ts` |

### Boas práticas para testes de software
- **Nunca usar `sleep` fixo** em testes E2E: aguardar estado observável via `expect(...).toHaveText(...)` ou `expect.poll(...)`.
- **Reprodutibilidade:** usar `--semente` no `simulador.py` e rodar testes novos com `--repeat-each 5` antes de abrir o PR.
- **Segurança elétrica na bancada de firmware:** nunca conectar bateria LiPo e cabo USB simultaneamente no ESP32; utilizar o console Wi-Fi (`console_wifi.py`) ou OTA (`esp32dev_ota`) quando alimentado por bateria.
