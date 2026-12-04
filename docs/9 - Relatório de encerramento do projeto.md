# Relatório de encerramento do projeto

## Resumo executivo

O projeto **Micromouse 2026.2** (Projeto Integrador 1, UnB/FCTE, Grupo 2) teve como objetivo planejar, construir e validar um robô autônomo capaz de explorar e resolver labirintos desconhecidos sem intervenção humana, integrado a uma aplicação web para acompanhamento da telemetria em tempo real e registro do histórico de corridas. O trabalho foi desenvolvido entre 10/08/2026 e 04/12/2026 por uma equipe de 17 estudantes das áreas de Estruturas, Energia, Eletrônica e Software.

Para atender às restrições de tamanho (até 16,5 × 16,5 cm) e aos requisitos de navegação e monitoramento, o robô foi montado com chassi modular em acrílico e peças impressas em 3D (PLA), microcontrolador ESP32, três sensores laser ToF (VL53L0X), motores N20 com encoders acionados por driver DRV8833, bateria LiPo 2S (7,4 V) com sensor INA226 e regulador step-down MP1584. No software, foram implementados o algoritmo Flood Fill no firmware, atualização OTA via Wi-Fi e um sistema web completo (front-end, back-end e banco de dados) com exportação de relatórios.

Nos testes de integração e validação em pista (24/11 e 30/11/2026), o robô completou 8 corridas autônomas no labirinto 4×4 físico, com recálculo do *Flood Fill* em 44 µs médios (limite de 50 ms), leitura contínua dos três VL53L0X sem falhas no barramento I2C e atualização do painel web com latência média de 72 ms e máxima de 488 ms (limite de 500 ms). Na apresentação final (02/12/2026), o protótipo concluiu **1 dos 3 labirintos avaliados** (dois 4×4 e um 12×4), resolvendo o segundo 4×4 na 2ª tentativa em **45,21 s**, com telemetria gravada nos três desafios a cerca de 5 leituras/s e sem lacunas, incluindo o reenvio de 148 mensagens do buffer local após uma queda de Wi-Fi no primeiro labirinto. Os outros dois percursos não foram concluídos: no primeiro 4×4, o robô perdeu tempo em becos por provável parede falsa ou erro de posição/giro somado à meia-volta lenta; no 12×4, uma porca M3 de fixação do motor caiu durante a corrida, deixando a roda parcialmente solta e patinando. Na parte financeira, o gasto com materiais e serviços chegou a **R$ 1.319,85** frente aos **R$ 796,40** previstos em [6 - Orçamento](./6%20-%20Or%C3%A7amento.md) (aumento de R$ 523,45, ou 65,73%), em função de R$ 131,25 em fretes, custos do labirinto de testes, alterações no chassi e reposições, incluindo um ESP32 queimado durante medições com multímetro.

## Discussão de resultados

Esta seção reúne os resultados da apresentação final, a comparação entre o que foi planejado e o que foi entregue e as lições aprendidas ao longo do semestre.

### Resultados da apresentação final (02/12/2026)

Seguindo os critérios definidos no [Termo de Abertura do Projeto](./1%20-%20TAP.md) (número de tentativas até a resolução de cada labirinto e exibição de telemetria em tempo real), a tabela abaixo resume o desempenho do robô na avaliação final:

| Labirinto | Dimensão | Resultado | Nº de tentativas (telemetria) | Tempos registrados | Telemetria em tempo real | Observações / Causa raiz |
| :---: | :---: | :---: | :---: | :--- | :---: | :--- |
| **Labirinto 1** *(16h49–16h59, executado 2º)* | 4×4 | Não concluído | 4 registros *(3 efetivas + 1 sem largada)* | 104,0 s / 197,6 s / 231,6 s / 4,2 s *(última não saiu da largada)* | Sim (~5 leituras/s, sem lacunas; atraso de até ~28 s com queda de Wi-Fi e reenvio de 148 msgs) | Tentativas encerradas pelo painel (bateria em ~8,1 V). Nas 3 corridas longas, o robô leu parede em `(2,0)` e `(3,0)` e depois leu livre, perdendo cerca de 40 a 50 s no beco em `(2,3)`. Hipótese: parede falsa ou erro de posição/giro somado à meia-volta lenta. |
| **Labirinto 2** *(16h39–16h44, executado 1º)* | 4×4 | **Concluído** | 3 registros | 1ª: 2,2 s *(abortada na largada)*<br>**2ª: 45,21 s *(concluída)***<br>3ª: 137,8 s *(encerrada no painel)* | Sim (~5 leituras/s, sem lacunas; atraso de até ~16 s) | Percurso resolvido de forma autônoma na 2ª tentativa em **45,21 s**, validando navegação e registro completo de telemetria. |
| **Labirinto 3** *(17h21–17h33, executado 3º)* | 12×4 | Não concluído | 4 registros *(3 efetivas + 1 sem largada)* | 59,8 s / 148,8 s / 2,4 s *(não saiu da largada)* / 397,2 s | Sim (~5 leituras/s, sem lacunas) | Durante a corrida, observou-se uma roda parcialmente solta e patinando por perda de contato com o chão; na inspeção posterior, constatou-se a queda de uma porca M3 de fixação do motor. Pelo vídeo e pela montagem, o parafuso usado não deixava fios de rosca sobrando após a porca (além de possível aperto insuficiente em uma remontagem anterior), facilitando o desrosqueamento. |

*Nota sobre os registros:* a banca avaliou dois labirintos 4×4 (sendo o Labirinto 2 executado antes do Labirinto 1) e um 12×4, em vez de um 8×4 como previsto originalmente no TAP. Além das corridas acima, o banco registrou 3 tentativas no 4×4 sem telemetria encerradas em até 6 s (totalizando 10 registros no painel para o 4×4 e 4 para o 12×4). A queda real de Wi-Fi no Labirinto 1 comprovou na prática a tolerância a falhas do buffer local, que armazenou e reenviou 148 mensagens sem perda após a reconexão. Na parte de energia, a bateria manteve boa estabilidade durante toda a apresentação, operando em torno de 7,97 V e 170 mA e encerrando os três labirintos com 78% de carga.

### Planejado x realizado

| **Item** | **Planejado** | **Realizado** |
|:------:|-----------------|---------------|
| **Objetivos** | Resolver autonomamente 3 labirintos desconhecidos na primeira tentativa e entregar sistema web funcional exibindo telemetria em tempo real (trajeto, consumo, velocidade, tempo e status), com armazenamento em banco de dados. | **Parcialmente atingido:** 1 dos 3 labirintos da apresentação foi resolvido autonomamente (Labirinto 2, 4×4, concluído na 2ª tentativa em 45,21 s, além de 8 corridas completas validadas antes da banca em 24/11 e 30/11). Os outros 2 labirintos não foram concluídos: o Labirinto 1 (4×4) por provável parede falsa ou erro de posição/giro somado à meia-volta lenta, e o Labirinto 3 (12×4) por falha mecânica (queda de porca de fixação do motor e patinação da roda). O sistema web de telemetria em tempo real (~5 leituras/s, sem lacunas), persistência, logs e exportação CSV foi entregue e validado nos três desafios. |
| **Prazos** | Execução entre 10/08/2026 e 04/12/2026, com 4 entregas intermediárias: Iniciação/TAP (09/09), Planejamento (30/09), Construção e Testes das Frentes (26/10) e Integração (23/11). | **Cumprido no prazo global do semestre**, mas com aperto na fase de integração física devido a atrasos na entrega e reposição de componentes, defeito mecânico nos motores N20 iniciais (`5.12`) e retrabalhos de hardware (falha do BNO085 na bateria, `5.11`), o que reduziu o tempo disponível para baterias de testes nos labirintos maiores. |
| **Orçamento** | **R$ 90.879,74** no [6 - Orçamento](./6%20-%20Or%C3%A7amento.md), sendo R$ 90.083,34 de mão de obra estudantil estimada (17 alunos × 18 semanas) e R$ 796,40 em materiais e serviços (estimativa inicial de R$ 876,41 no TAP). | **Orçamento de materiais excedido:** o gasto real em materiais e serviços foi de **R$ 1.319,85** (+R$ 523,45 ou +65,73% em relação aos R$ 796,40 previstos em [6 - Orçamento](./6%20-%20Or%C3%A7amento.md), e +R$ 443,44 ou +50,60% frente aos R$ 876,41 do TAP). Esse aumento veio de R$ 131,25 em fretes não considerados na estimativa unitária, variação de preços de componentes (acrílico, BNO085 e espaçadores), inclusão dos materiais do labirinto de testes (MDF, EVA, ímãs, papel vinílico e 25 pedestais 3D), alteração de projeto no chassi (nova base e segundo andar em acrílico, R$ 50,00), compras extras fora do levantamento inicial de Energia/Eletrônica (DRV8833 reserva, kit de cabos e 9 colunas 3D do labirinto) e reposição de 1 ESP32 (R$ 40,99 + R$ 13,00 de frete) após queima acidental com multímetro, quando a ponteira encostou nos pinos `VCC` (8 V) e `IN2` (`GPIO26`) do DRV8833 ao mesmo tempo, jogando 8 V na porta de 3,3 V do ESP32. **Total geral (com mão de obra estimada): R$ 91.403,19**. |
| **Escopo** | Robô ≤ 16,5 × 16,5 cm e massa alvo de 150 g; 3× VL53L0X, IMU BNO085, INA226, motores N20 com encoders, PID completo, *Flood Fill*, OTA e plataforma web completa (exceto autenticação `RF21-S`, já marcada fora do ciclo). | **Majoritariamente entregue com ajustes técnicos:** o firmware (Flood Fill, filtro de mediana, histerese, recuperação de travamentos e OTA) e o sistema web foram entregues conforme especificado. Os principais desvios em relação ao plano inicial foram a massa final de 317,0 g (167 g acima da meta de 150 g, teste `5.7`), a operação sem a IMU BNO085 na bateria (usando apenas encoders e controle proporcional sem termos `Ki`/`Kd`, testes `5.11` e `5.13`), a estimativa de corrente pelas rodas na telemetria por conta da ligação do shunt do INA226 (`5.10`) e a dificuldade de meia-volta de 180° em becos estreitos (`5.13`). |

### Recomendações para projetos futuros

A partir dos problemas enfrentados durante o semestre e na apresentação final, seguem as principais recomendações para próximas equipes:

1. **Fixação mecânica, fiação e fabricação do chassi (Estruturas):**
   - Escolher parafusos com comprimento suficiente para sobrarem fios de rosca além da porca, evitando montagens no limite que facilitam o desrosqueamento, e usar porcas autotravantes (parlock) ou trava-rosca nos pontos sujeitos a vibração, principalmente nos suportes dos motores N20.
   - Fazer uma checagem mecânica obrigatória não só antes da primeira corrida, mas também nos intervalos entre um labirinto e outro, conferindo o aperto de porcas e parafusos após remontagens, o contato das rodas com o piso, a roda boba e o nível da bateria.
   - Planejar o CAD do chassi junto com a Eletrônica antes de fechar a estrutura, reservando um compartimento fechado e acessível para acomodar os fios. Isso evita o uso excessivo de fita adesiva, reduz a exposição dos cabos e diminui o risco de puxar algum fio ao manusear o robô.
   - Avaliar o custo das alterações de projeto antes de fabricar: na segunda versão do chassi, embora o corte em acrílico tenha ficado bom, a reimpressão em 3D teria atendido à mudança por um valor menor do que os R$ 50,00 gastos.
   - Conferir a massa real do conjunto completo (bateria, perfboard, roda boba e cabos) e o espaço para giro de 180° dentro de uma célula de 18 × 18 cm ainda na etapa de projeto conceitual.

2. **Proteção elétrica, bateria e testes sob carga (Eletrônica e Energia):**
   - Utilizar reguladores de tensão mais robustos e incluir proteções básicas no circuito de alimentação (contra inversão de polaridade, sobrecorrente e curtos), além de manter a conferência de continuidade antes de energizar a placa.
   - Prever pontos de teste dedicados na placa ou usar ponteiras isoladas ao medir tensões com multímetro, evitando curtos acidentais entre pinos adjacentes de potência e sinal (como ocorreu entre `VCC` e `IN2` no driver).
   - Planejar melhor o encaixe físico da bateria e a passagem do cabo de ativação dentro do chassi, já que o cabo gerou vários contratempos durante a montagem e o manuseio.
   - Testar os sensores I2C (principalmente IMUs sensíveis como o BNO085) alimentados diretamente pela bateria via regulador sob carga, e não só pelo USB de bancada, para não mascarar instabilidades da linha de 3,3 V.
   - Validar a ligação do resistor *shunt* do INA226 antes da soldagem definitiva da perfboard e testar os motores N20 sob carga assim que chegarem.

3. **Compras, orçamento e contingência (Gerência):**
   - Incluir fretes e uma margem de reserva de 20% a 25% no orçamento inicial de materiais para cobrir queimas acidentais, peças com defeito e alterações de montagem.
   - Centralizar notas fiscais e comprovantes desde a primeira compra em uma planilha compartilhada, mantendo a coluna *Realizado* do [6 - Orçamento](./6%20-%20Or%C3%A7amento.md) atualizada ao longo do semestre.
   - Antecipar a compra de itens críticos e incluir sobressalentes básicos no planejamento (driver de motor, regulador step-down, cabos e fixadores).

4. **Integração e testes em pista (Integração e Software):**
   - Manter práticas que ajudaram bastante na reta final, como a atualização de firmware via OTA (que acelerou os ajustes de calibração), o registro versionado de evidências e a telemetria separada da lógica de navegação.
   - Reservar pelo menos duas semanas para testes no labirinto físico (incluindo 8×4 e 12×4) após fechar o hardware, evitando mudanças estruturais ou elétricas às vésperas da apresentação.

### Questões em aberto

Os pontos abaixo ficaram pendentes ao fim do semestre e ficam como prioridades para uma eventual continuação do projeto:

- **Reforço mecânico e inspeção pós-corrida (`5.6`):** trocar as porcas comuns dos suportes de motor por porcas autotravantes com parafusos mais longos, revisar o nivelamento das rodas em relação à roda boba e concluir a inspeção estrutural após baterias completas.
- **Revisão de massa e giro (`5.5` e `5.7`):** formalizar a revisão da meta de massa (317,0 g frente aos 150 g iniciais) ou redesenhar o chassi para reduzir peso e garantir folga na meia-volta (180°) dentro de becos sem saída.
- **Estabilização do BNO085 (`5.11`) e PID completo (`5.13`):** investigar a causa dos *resets* do BNO085 e da falha de leitura quando alimentado pela bateria (comportamento que ficava mascarado nos testes via USB) e integrar o *yaw* ao controle PID completo (`Kp`, `Ki`, `Kd`).
- **Leitura direta de corrente no INA226 (`5.10`):** corrigir a ligação física do *shunt* na perfboard para substituir a corrente estimada pelas rodas pela medição direta.
- **Testes em pista e rastreabilidade (`5.21` e labirintos maiores):** formalizar o registro da tolerância a falhas de Wi-Fi (validada na prática no Labirinto 1 com o reenvio das 148 mensagens), investigar o descarte de paredes falsas / erro de posição em `(2,0)/(3,0)`, otimizar a meia-volta, testar nos labirintos 8×4 e 12×4 completos e adicionar um campo no banco de dados para registrar o motivo de encerramento das corridas.
- **Fechamento administrativo:** concluir o preenchimento da [8 - Avaliação de desempenho](./8%20-%20Avalia%C3%A7%C3%A3o%20de%20desempenho.md) da equipe.

## Conclusões

O projeto **Micromouse 2026.2** atingiu o objetivo de integrar Estruturas, Energia, Eletrônica e Software em um robô autônomo funcional com monitoramento web em tempo real. Na prática, o grupo validou a navegação autônoma com *Flood Fill* (resolvendo um dos labirintos da apresentação final em 45,21 s), a leitura estável dos sensores laser, a atualização remota via OTA e o sistema web de telemetria com buffer local resistente a quedas de Wi-Fi.

Por outro lado, a não conclusão de dois labirintos na avaliação final (com destaque para a queda da porca do motor no 12×4), os problemas de integração do BNO085 na bateria, a massa acima do previsto e o aumento de 65,73% no orçamento de materiais mostraram onde o processo precisa melhorar. O registro dessas falhas e das suas causas raiz deixa um guia prático de cuidados mecânicos, elétricos e de gestão para as próximas turmas de Projeto Integrador 1.
