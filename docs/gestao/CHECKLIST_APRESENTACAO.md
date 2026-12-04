# Checklist Pré-Teste e Pré-Apresentação (Laboratório)

Lista de verificação operacional para validar o **Micromouse Grupo 2** antes das sessões de teste em pista e da **apresentação final no laboratório dos professores**.

---

## 1. Inspeção Mecânica e Estrutural (`mec/`)
- [ ] Dimensões externas dentro do limite máximo de **16,5 × 16,5 cm** (com folga para giro nas células de 18 cm).
- [ ] Parafusos M3, porcas, espaçadores de nylon (15 mm e 30 mm) e suportes dos motores N20 firmes (sem folgas).
- [ ] Rodas de 34 mm limpas (boa aderência no chão preto do labirinto) e sem atrito com o chassi.
- [ ] Esfera deslizante (*ball caster*) girando livremente e nivelando o chassi.
- [ ] Sensores **VL53L0X** alinhados (frontal e laterais) e sem obstrução mecânica ou cabos soltos na frente das lentes.
- [ ] Bateria LiPo 2S bem fixada, mantendo o centro de gravidade estável e sem risco de desconexão durante giros.

---

## 2. Energia e Segurança Elétrica (`hw/`)
- [ ] **Regra de segurança:** cabo USB **desconectado** antes de ligar a bateria LiPo 2S.
- [ ] Bateria LiPo 2S carregada (ideal entre **7,8 V e 8,4 V**; nunca operar abaixo de **6,4 V**).
- [ ] Reguladores step-down **MP1584** fornecendo tensão estável para a placa/ESP32 e atuadores.
- [ ] Chave liga/desliga funcionando corretamente e sem aquecimento anormal nos fios ou no driver **DRV8833**.

---

## 3. Firmware e Calibração (`src/firmware/`)
- [ ] Firmware atualizado gravado no ESP32 (`pio run -e esp32dev -t upload` ou via OTA `esp32dev_ota`), com `nucleo1_verificar.py` aprovado.
- [ ] `include/credenciais.h` configurado com o SSID **2,4 GHz** e o IP correto do notebook que rodará o servidor (observação: não usar hotspot do celular se o notebook estiver por ancoragem USB).
- [ ] Teste rápido via console Wi-Fi (`python console_wifi.py <IP>`) ou serial:
  - [ ] Comando `c` (calibração): 3× VL53L0X respondendo valores coerentes, tensão da bateria coerente, encoders zerando, motores respondendo.
  - [ ] Comando `l` (log de erros): sem erros críticos pendentes no boot.
  - [ ] Comando `z` (zerar yaw) validado quando usando BNO085, ou modo sem BNO085 verificado.
- [ ] Botão **BOOT** (`pino 0`) testado para iniciar/encerrar corrida de forma autônoma na pista.

---

## 4. Sistema Web e Telemetria (`src/backend/` e `src/frontend/`)
- [ ] Banco PostgreSQL 16 ativo (`docker compose up -d` em `src/backend/`) e migrações aplicadas (`alembic upgrade head`).
- [ ] Backend iniciado aceitando conexões na rede local:
  ```bash
  uvicorn app.main:app --host 0.0.0.0 --port 8000
  ```
- [ ] Frontend iniciado (`npm run dev` em `src/frontend/`) ou build servido, com `.env.local` apontando para o IP local da máquina quando necessário.
- [ ] Firewall do Windows/Linux liberando a porta **8000** (HTTP/WebSocket) e **8266** (caso utilize OTA).
- [ ] Nenhuma corrida anterior presa com status `em_andamento` no banco antes de iniciar a demonstração.
- [ ] Fluxo de apresentação validado: criar corrida no painel → iniciar robô (`i` ou botão BOOT) → conferir atualização em tempo real no `MazeMap` → encerrar (`f`) e conferir persistência no Histórico/Exportação CSV.

---

## 5. Kit de Bancada para Levar ao Laboratório
- [ ] Robô montado + bateria LiPo 2S carregada (+ carregador **Imax B3 Pro**).
- [ ] Notebook com backend, banco Docker e frontend já testados na rede combinada.
- [ ] Roteador / ponto de acesso Wi-Fi 2,4 GHz dedicado (se o Wi-Fi do laboratório isolar clientes).
- [ ] Cabo USB (apenas para emergência/gravação com bateria desligada), chave Phillips/Allen M3, fita isolante/enforca-gato e multímetro.
- [ ] Peças sobressalentes disponíveis (jumper, parafuso M3, sensor ou roda reserva, se houver).
