# Ata 05 — Alinhamento Final de Documentação e Apresentação no Laboratório

- **Data:** 2026-12-01
- **Participantes:** Gerência Geral e representantes das frentes
- **Objetivo:** Organizar a documentação de gestão, arquitetura, simulação e preparação para a apresentação final no laboratório dos professores.

## 1. Pautas Discutidas
- Revisão dos documentos pendentes de gestão e engenharia do projeto (metodologia, roadmap técnico, ADRs, arquitetura sistêmica integrada, simulação e revisão dos `README.md` de todas as pastas).
- Preparação operacional para a demonstração presencial do robô nos labirintos do laboratório (sem caráter competitivo entre equipes, focada em validação autônoma + telemetria em tempo real).
- Definição de que a **Avaliação de Desempenho da Equipe (`8 - Avaliação de desempenho.md`)** será preenchida após a apresentação no laboratório.

## 2. Decisões Tomadas
- Centralizar os documentos de gestão em `docs/gestao/` (`METODOLOGIA.md`, `ROADMAP.md`, `DECISOES_TECNICAS.md`, `CHECKLIST_APRESENTACAO.md` e `atas/`).
- Restringir a rotina contínua de testes de bancada/automatizados documentada na metodologia à frente de **Software**.
- Criar `docs/arquitetura-sistema.md` e `docs/simulacao.md` e atualizar os `README.md` da raiz e das subpastas (`docs/`, `hw/`, `mec/`, `src/firmware/`, `src/backend/`, `src/frontend/`, `src/e2e/`).

## 3. Encaminhamentos
- Abrir PR para a branch `main` com toda a documentação consolidada e revisada.
- Executar o `CHECKLIST_APRESENTACAO.md` na véspera da apresentação no laboratório.
- Preencher `8 - Avaliação de desempenho.md` e `9 - Relatório de encerramento do projeto.md` após a apresentação.
