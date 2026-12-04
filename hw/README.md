# Hardware e Eletrônica

Esta pasta reúne os artefatos de **eletrônica e energia** do **Micromouse Grupo 2**: diagrama de blocos, esquemático elétrico, datasheets dos componentes e registros de testes de hardware.

## Arquitetura Eletrônica Resumida
- **Microcontrolador:** ESP32-DEVKIT-V1 (`ESP32-WROOM-32`)
- **Sensores de Distância:** 3× VL53L0X (ToF via I2C `SDA=21`, `SCL=22`, selecionados por `XSHUT` nos pinos `16`, `17` e `4`)
- **Orientação e Odometria:** IMU BNO085 (`I2C`, `INT=19`, `RST=18`) + encoders nos motores N20 (`36/39` esquerda, `34/35` direita)
- **Atuação:** Driver duplo DRV8833 (`25/26`, `27/33`, `SLEEP=32`) + 2× micromotores N20
- **Alimentação:** Bateria LiPo 2S (7,4 V), conversores step-down MP1584 e monitor INA226

> [!WARNING]
> **Não acrescente código-fonte a esta pasta.** O firmware do ESP32 fica em [`src/firmware/`](../src/firmware/) e o mapeamento atualizado dos pinos da placa montada está em [`src/firmware/src/pinos.h`](../src/firmware/src/pinos.h).

---

## Conteúdo desta Pasta

> [!NOTE]
> **Simulações:** Inicialmente foram realizadas simulações básicas de circuitos para elicitação de requisitos, porém os arquivos originais de simulação foram perdidos.

### Diagramas e Esquemáticos

| Arquivo | Descrição |
|---------|-----------|
| [Diagrama de BlocosV2.jpeg](Diagrama%20de%20BlocosV2.jpeg) | Diagrama de blocos do projeto (v2) |
| [Esquemático Elétrico.jpeg](Esquemático%20Elétrico.jpeg) | Esquemático elétrico do circuito |

### Testes e Registros

| Arquivo | Descrição |
|---------|-----------|
| [testes_hardware.csv](testes_hardware.csv) | Testes tabelados de hardware |
| [registro fotografico.pdf](registro%20fotografico.pdf) | Registros fotográficos dos testes práticos |

### Datasheets

| Arquivo | Componente |
|---------|------------|
| [BNO085.PDF](datasheets/BNO085.PDF) | IMU BNO085 |
| [drv8833.pdf](datasheets/drv8833.pdf) | Driver de motor DRV8833 |
| [DS_vl53l0x-1.pdf](datasheets/DS_vl53l0x-1.pdf) | Sensor de distância VL53L0X |
| [esp32-wroom-32_datasheet_en.pdf](datasheets/esp32-wroom-32_datasheet_en.pdf) | Microcontrolador ESP32-WROOM-32 |
| [ina226.pdf](datasheets/ina226.pdf) | Monitor de corrente/potência INA226 |
| [MP1584_r1.0-779241.pdf](datasheets/MP1584_r1.0-779241.pdf) | Regulador de tensão MP1584 |
| [N20-Micro-Speed-Gear-Motor.pdf](datasheets/N20-Micro-Speed-Gear-Motor.pdf) | Micro motor N20 |

## Documentação Relacionada
- [Arquitetura Sistêmica Integrada](../docs/arquitetura-sistema.md)
- [Projeto conceitual de energia](../docs/4.2%20-%20Projeto%20conceitual%20de%20energia.md) e [Testes de energia](../docs/7.2%20-%20Testes%20de%20energia.md)
- [Projeto conceitual de hardware](../docs/4.3%20-%20Projeto%20conceitual%20de%20hardware.md) e [Testes de hardware](../docs/7.3%20-%20Testes%20de%20hardware.md)
- [Pinagem real da placa montada](../src/firmware/src/pinos.h)
