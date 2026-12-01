#pragma once

#include <stdint.h>

#include "controle_movimento.h"
#include "labirinto.h"
#include "modo_automatico.h"

// O que o RoboFisico precisa do hardware. No ESP32, o main.cpp implementa com
// os sensores e os motores (e aproveita ler() para manter a telemetria, a
// bateria e o console em dia durante o movimento); nos testes, um robô
// simulado com física simples.
class HardwareRobo
{
public:
    virtual ~HardwareRobo() {}
    // Um ciclo: atualiza sensores e motores e devolve a leitura. Quem chama
    // fica em laço nisso enquanto o robô se move.
    virtual EntradaMovimento ler() = 0;
    virtual void aplicar(const SaidaMovimento &s) = 0;
    // Os 3 VL53L0X respondendo (o BNO085 é opcional: sem ele, rumo pelos encoders).
    virtual bool sensoresOk() = 0;
    // A corrida foi interrompida de fora (botão, console, bateria): parar já.
    virtual bool abortado() = 0;
    // Chamado a cada ciclo de movimento, para log (CT-SE07). Opcional.
    virtual void observar(const ControleMovimento &) {}
};

// Um passo pedido pelo flood fill (mover), para o log do console: de onde a
// falha veio, sem garimpar o status de 1 s (Fase 0, 25/11/2026).
enum TipoMovimento : uint8_t
{
    MOVIMENTO_RETA,
    MOVIMENTO_GIRO_E_RETA,
    MOVIMENTO_RE
};

struct RegistroMovimento
{
    TipoMovimento tipo;
    Direcao pedido;            // direção que o flood fill pediu
    bool ok;                   // o que mover() devolveu
    EstadoMovimento resultado; // último estado do controle
    float rumoAntes, rumoDepois;
    int32_t pulsosE, pulsosD;  // variação dos encoders no passo
    uint16_t recuperacoes;     // recuperações dentro do passo
    uint16_t distanciasFim[3]; // esquerda, frente, direita no fim
    uint32_t duracaoMs;
    uint32_t numero;           // 1, 2, 3... desde o boot: registro novo para o console
    // Conferência do giro pelas paredes: ' ' não conferiu, '-' sem parede para
    // conferir, 'g' girou, 'n' não girou (desfez), 'd' leitura não decidiu (vale o encoder).
    char conferencia;
};

const char *nomeTipoMovimento(TipoMovimento t);

// O robô de verdade para o modo automático: vira com o giroscópio (ou os
// encoders), anda uma célula com o controle de movimento e lê as paredes com
// os VL53L0X parados no centro da célula.
class RoboFisico : public InterfaceRobo
{
public:
    // Depois de parar, espera a mediana dos VL53L0X (5 leituras de ~33 ms)
    // trocar as leituras do caminho pelas do centro da célula.
    static const uint16_t ESPERA_SENSORES_MS = 200;
    // Giro bloqueado (encostou ou pivotou): manobra isso (ré ou frente) e
    // tenta girar de novo, até MAX_TENTATIVAS_GIRO vezes no total.
    static constexpr float RECUO_MM = 30;
    // centralizarPelosSensores: corrige o lado a partir desse desvio; desvio
    // maior que o máximo é leitura que não decide (parede de outra célula).
    static constexpr float CENTRALIZAR_LATERAL_MM = 25; // giros normais deixam menos que isso
    static constexpr float LATERAL_MAXIMO_SENSORES_MM = 70;
    static constexpr float LEITURAS_CONCORDAM_MM = 8;
    // Depois de um giro, centraliza pelos sensores se a odometria indicar mais que isso de lado.
    static constexpr float SUSPEITA_LATERAL_MM = 20;
    // deslocarDeLado: ângulo da diagonal.
    static constexpr float DESLOCAR_GRAUS = 30;
    // Ré que bateu: anda isso para a frente antes de girar (solta a traseira).
    static constexpr float SOLTAR_CONTATO_MM = 15;
    // Ré com o robô mais torto que isso segue o próprio rumo (não endireita recuando).
    static constexpr float RE_TORTA_GRAUS = 8;
    // Conferência da ré pela parede da frente: até essa distância antes da ré
    // a leitura depois (+180 mm) é confiável; mais longe, só a parede chegando
    // RE_NAO_ANDOU_MM mais perto diz que a ré não andou.
    static const uint16_t FRENTE_CONFERE_RE_MM = 120;
    // A ré de uma célula vai em etapas disso, endireitando entre elas.
    static constexpr float RE_ETAPA_MM = 60;
    static const uint8_t RE_ETAPAS_MAX = 6; // inclui a repetição depois de bater
    // Lados não batem com o mapa no fim da ré: recua mais isso, até tantas vezes.
    static constexpr float RE_AJUSTE_MM = 20;
    static const uint8_t RE_AJUSTE_PASSOS = 4;
    // Quanto os sensores dos lados ficam à frente do centro do robô (simulador: 20 mm).
    static constexpr float SENSOR_LADO_ADIANTE_MM = 20;
    // Antes do giro com parede atrás: avança isso, se a frente tiver mais que
    // FRENTE_LIVRE_AVANCO_GIRO_MM livres (a traseira sai do canto de trás).
    static constexpr float AVANCO_ANTES_DO_GIRO_MM = 25;
    static const uint16_t FRENTE_LIVRE_AVANCO_GIRO_MM = 150;
    static const uint16_t RE_NAO_ANDOU_MM = 20;
    // alinharPelaFrente: varredura de ALINHAR_PASSOS giros de ALINHAR_PASSO_GRAUS
    // em volta do rumo; só com a parede da frente mais perto que isso.
    static const uint8_t ALINHAR_PASSOS = 7;
    static constexpr float ALINHAR_PASSO_GRAUS = 5;
    static const uint16_t ALINHAR_FRENTE_MAX_MM = 150;
    // Meia-volta (meiaVolta): ré até a parede da frente ficar a centro + recuo;
    // o recuo cresce a cada rodada até o máximo; no máximo tantas rodadas.
    static const uint16_t RECUO_MEIA_VOLTA_MM = 20;
    static const uint16_t RECUO_MEIA_VOLTA_PASSO_MM = 15;
    static const uint16_t RECUO_MEIA_VOLTA_MAX_MM = 60;
    static const uint8_t MAX_RODADAS_MEIA_VOLTA = 8;
    static const uint8_t MAX_TENTATIVAS_GIRO = 10; // era 4: desistia com o giro quase saindo (pedido da equipe, 24/11/2026)
    // Depois de 3 tentativas sem o giro avançar isso, desiste (roda morta, preso).
    static constexpr float PROGRESSO_MINIMO_GIRO_GRAUS = 5;
    // Manobra para a frente só com a frente mais longe que isso.
    static const uint16_t FRENTE_LIVRE_MANOBRA_MM = 70;
    // Lado mais perto que isso na manobra do giro: ré (no centro, 58-71 mm).
    static const uint16_t LADO_PERTO_MANOBRA_MM = 40;
    // Giro que parou (bloqueado ou tempo esgotado) faltando até isso: vale.
    static constexpr float QUASE_NO_RUMO_GRAUS = 10;
    // Giro de 90° com parede do lado da varredura (até a referência do centro +
    // PAREDE_NA_VARREDURA_MM): gira num ponto afastarNaVarreduraMm (parâmetro
    // do controle, da geometria do robô) mais longe dela (ver girarPara);
    // ANGULO_DESVIO_GRAUS antes do contato (~27° em (1,1)).
    static const uint16_t PAREDE_NA_VARREDURA_MM = 15;
    static constexpr float ANGULO_DESVIO_GRAUS = 25;
    // Giro de 90° com parede na frente: recua até a frente ler a referência do
    // centro + isso, para o canto da frente passar (ver girarPara).
    static const uint16_t FOLGA_FRENTE_GIRO_MM = 20;
    // Ré máxima antes do giro com parede na varredura (sai da célula além disso).
    static constexpr float RECUO_MAXIMO_GIRO_MM = 42;
    // Manobra que andou menos que isso: preso desse lado, tenta o outro.
    static constexpr float MANOBRA_MINIMA_MM = 5;
    // Andar bloqueado: a próxima tentativa exagera o desvio lateral nisso.
    static constexpr float EMPURRAO_LATERAL_MM = 15;
    // Bloqueios seguidos no mesmo passo: o empurrão cresce até isso (cabe no corredor).
    static constexpr float EMPURRAO_LATERAL_MAX_MM = 45;
    // Empurrão lateral depois de n bloqueios seguidos: 15, 30, 45, 45...
    static float empurraoLateral(uint8_t bloqueiosSeguidos);
    // Confirmação do giro pelos sensores (confirmarGiro): só paredes até esse
    // alcance contam; erro médio até 1,5 x a tolerância decide "girou" ou
    // "não girou" (numa leitura só, sem varredura: corrida 822).
    static const uint16_t ALCANCE_CONFIRMACAO_MM = 400;
    static const uint16_t ALCANCE_NAO_GIROU_MM = 150; // hipótese "não girou": só parede da própria célula
    static constexpr float TOLERANCIA_CONFIRMACAO_MM = 30;
    static constexpr float ERRO_MAXIMO_CONFIRMACAO_MM = 150;
    // Mais longe que isso do centro (pelos encoders), sentir() não marca nada.
    static constexpr float FORA_DO_CENTRO_MM = 40;
    // Parede lida a mais que isso além da referência do centro do sensor: não marca.
    static const uint16_t PAREDE_AMBIGUA_MM = 40;
    // Mais longe que isso do centro (ao longo da direção atual), volta antes de girar.
    static constexpr float CENTRALIZAR_ANTES_DO_GIRO_MM = 8;
    // Com alinharAntesDoGiro, ajuste antes do giro só pela odometria até isso.
    static constexpr float AJUSTE_ODOMETRIA_MAX_MM = 30;
    // No sentir, mais longe que isso do centro pela parede da frente: acerta antes de ler os lados.
    static constexpr float CENTRALIZAR_NO_SENTIR_MM = 18;
    // Mais torto que isso em relação ao corredor, os sensores leem as paredes
    // na diagonal: sentir() não marca nada (o mapa ficaria errado).
    static constexpr float ALINHADO_GRAUS = 15;
    // Giro maior que isso troca a parede que a frente vê (desliga a correção pelo fundo).
    static constexpr float TROCA_FRENTE_GRAUS = 45;
    // Saldo de leituras de cada parede (+1 viu parede, -1 viu aberto), até ±isso:
    // o mapa segue o saldo (> 0 parede, senão aberto), então uma leitura errada
    // não fica para sempre e poucas leituras certas a desfazem.
    static const int8_t MAX_SALDO_PAREDE = 3;
    // Alinhamento pelas paredes dos lados (alinharPelasParedes): reto, E + D é
    // a soma das referências do centro, esteja o robô mais para um lado ou para
    // o outro. Passou disso mais que a tolerância (~20° de erro), o rumo dos
    // encoders errou. Os dois lados só contam até a referência + ALCANCE.
    static const uint16_t TOLERANCIA_ALINHAMENTO_MM = 8;
    static const uint16_t ALCANCE_ALINHAMENTO_MM = 80;
    static constexpr float SONDA_ALINHAMENTO_GRAUS = 10; // giro curto que descobre o sentido
    static constexpr float MAX_ALINHAMENTO_GRAUS = 40;   // o robô não cabe mais torto que isso entre duas paredes

    RoboFisico(HardwareRobo &hw, ControleMovimento &controle, Direcao orientacaoInicial = NORTE)
        : hw_(hw), controle_(controle), inicial_(orientacaoInicial) {}

    void definirOrientacaoInicial(Direcao d) { inicial_ = d; }

    bool calibrar() override;
    void sentir(Labirinto &mapa) override;
    bool mover(Direcao d) override;
    uint32_t agoraMs() override { return hw_.ler().agora_ms; }
    const RegistroMovimento &ultimoRegistro() const { return registro_; }

    // Movimentos soltos, para a bancada (CT-SE05 a CT-SE07) e para o mover().
    bool girarPara(float rumoGraus);
    // Parede na frente, reto diante dela (até FRENTE_RETA_TOLERANCIA_MM da referência):
    // chega aproximarAntesDoGiroMm além do centro. true se havia parede para se aproximar.
    bool aproximarDaFrente();
    bool recuarCelula(Direcao atual);
    void endireitar();
    void centrarPelaFrente();
    bool meiaVoltaNoBeco();
    bool alinharPelaSaida(float deGraus, float ateGraus, uint16_t limiarMm);
    bool procurarSaidaGirando(float alvo);
    bool jaNaSeguinte(Direcao d);
    void procurarPassagem(Direcao d);
    int8_t paredeConhecida(int16_t x, int16_t y, Direcao d) const;
    bool ladosBatemComOMapa(Direcao frente, Direcao rumo);
    // Meia-volta persistente: abre espaço e gira de 90 em 90 até completar.
    bool meiaVolta(float rumoGraus);
    // Uma célula de ré, sem girar (meia-volta num corredor, ver mover).
    // Recoloca no centro da célula pelo que os sensores veem.
    // limiteLateral: só corrige o lado acima disso (normal: CENTRALIZAR_LATERAL_MM).
    void centralizarPelosSensores(float limiteLateral = CENTRALIZAR_LATERAL_MM);
    // Recuperação da reta que bateu: o vão de passagem é estreito (~2 cm de cada
    // lado), 15 mm fora já pega a pilastra; recentraliza a partir disso.
    static constexpr float CENTRALIZAR_FINO_MM = 8;
    // Antes do giro de 90°: frente até isso da referência do centro = robô reto diante dela.
    static const uint16_t FRENTE_RETA_TOLERANCIA_MM = 15;
    // Parede na frente: alinha pela perpendicular e re-referencia o rumo.
    bool alinharPelaFrente();
    // De lado (+ = direita) sem mudar o rumo, em diagonal.
    bool deslocarDeLado(float mm, float eixo);
    // Bateu: anda SOLTAR_CONTATO_MM no sentido oposto (sentido +1 frente, -1 ré).
    void soltarContato(float rumoGraus, float sentido);
    bool andarSoltando(float mm, float rumoGraus);
    // voltarSeFalhar: bloqueou no meio, volta ao ponto de partida (posição conhecida).
    bool andarMm(float mm, float rumoGraus, float lateralInicialMm = 0, bool corrigirPeloFundo = false,
                 bool voltarSeFalhar = true, bool passagemLivre = false);

    // Direção física do robô agora, pelo rumo estimado.
    Direcao direcao() const { return direcaoDe(controle_.rumo(), inicial_); }
    EstadoMovimento ultimoResultado() const { return ultimo_; }
    uint16_t recuperacoes() const { return recuperacoes_; } // voltas ao centro depois de bloqueio (RF16-S)
    uint16_t rumosCorrigidos() const { return rumosCorrigidos_; } // giros corrigidos pelos sensores
    uint16_t leiturasTortas() const { return leiturasTortas_; } // sentir() sem marcar, robô torto ou fora do centro
    // Relocalização depois de um passo com problema (recuperação, giro que a
    // conferência desfez ou não decidiu, bloqueio): o robô fica "em dúvida", e o
    // próximo sentir() esquadreja pela parede da frente, centraliza e compara as
    // paredes que vê com o mapa nos 4 rumos da célula (nunca troca de célula).
    bool emDuvida() const { return duvida_; }
    void marcarDuvida() { duvida_ = true; } // o próximo sentir() relocaliza
    uint16_t relocalizacoes() const { return relocalizacoes_; } // pose do mapa corrigida pelas paredes
    // Uma pose candidata: 3 leituras decididas que o mapa sabe e batem (acertos)
    // ou não batem (erros). Pública para o teste.
    void avaliarPose(const Labirinto &mapa, uint8_t x, uint8_t y, Direcao frente, const int8_t lido[3],
                     uint8_t &acertos, uint8_t &erros) const;
    // sentir() em dúvida sem decidir: depois de tantos, aceita a pose do mapa.
    static const uint8_t DUVIDAS_MAX = 2;
    // Sem calibração da frente, a primeira parada no centro de uma célula com
    // parede na frente (pelos encoders) ensina a distância de referência.
    bool aprendeuFrente() const { return aprendeuFrente_; }
    // Quanto o robô está fora do centro da célula, nos eixos do mapa (mm,
    // x para Leste, y para Norte). O próximo mover() compensa.
    float desvioX() const { return desvioX_; }
    float desvioY() const { return desvioY_; }

private:
    bool executar();
    bool confirmarGiro(const uint16_t antes[3], Direcao frenteAntes, Direcao frenteAgora, float rumo);
    void esperar(uint16_t ms);
    bool alinharPelasParedes(const EntradaMovimento &e);
    float somaDosLados(); // espera assentar e mede
    float somaDosLados(const EntradaMovimento &e) const; // E + D, ou -1 sem as duas paredes

    HardwareRobo &hw_;
    ControleMovimento &controle_;
    Direcao inicial_;
    void definirDesvio(Direcao d, float longitudinal, float lateral);
    float desvioAo(Direcao d) const;
    void somarDesvio(Direcao d, float mm);
    void somarDesvioPeloRumo(float mm);
    bool quaseNoRumo(float rumoGraus);

    EstadoMovimento ultimo_ = MOV_OCIOSO;
    RegistroMovimento registro_ = {};
    uint32_t passosFeitos_ = 0;
    uint8_t bloqueiosSeguidos_ = 0; // andar bloqueado seguidas vezes (empurraoLateral)
    uint8_t naoGirouSeguidos_ = 0;  // conferência "não girou" seguidas (confirmarGiro)
    static const uint8_t NAO_GIROU_MAX = 1; // a 2ª seguida vale o encoder
    static const uint8_t MEIA_VOLTA_TENTATIVAS = 3; // por giro de 90° da meia-volta no beco
    // Depois da meia-volta, alinha pela saída do beco: varre ±isso em passos de
    // tanto; a frente "vê longe" a partir de FRENTE_LONGE_MM.
    static constexpr float ALINHAR_SAIDA_MAX_GRAUS = 30;
    static constexpr float ALINHAR_SAIDA_PASSO_GRAUS = 5;
    // Além da parede da própria célula (o limiar do detector de parede). Era
    // 250: saída para uma célula com parede no fim lê ~200-235 mm e o robô
    // achava que não via a saída, girava procurando e saía torto (corrida das
    // 19:14, 30/11/2026, beco (1,2): 34 s).
    static const uint16_t FRENTE_LONGE_MM = 150;
    // Meia-volta que não mostra a saída: continua girando à esquerda até isso.
    static constexpr float PROCURAR_SAIDA_MAX_GRAUS = 120;
    // Depois de um giro de 90° para um lado livre, frente abaixo disso = giro
    // incompleto: varre ±ALINHAR_GIRO_MAX_GRAUS procurando onde ela vê livre.
    static const uint16_t FRENTE_LIVRE_GIRO_MM = 150;
    static constexpr float ALINHAR_GIRO_MAX_GRAUS = 45;   // no sentido do giro
    static constexpr float ALINHAR_GIRO_CONTRA_GRAUS = 10; // no sentido contrário
    // Recuperação da reta que falha (robô de verdade): rodadas, tolerância da
    // frente "no centro" para concluir que já está na célula seguinte, e
    // varredura para achar o meio da passagem.
    static const uint8_t RECUPERACAO_TENTATIVAS = 3;
    static const uint16_t JA_NA_SEGUINTE_TOLERANCIA_MM = 20;
    static constexpr float PROCURAR_PASSAGEM_GRAUS = 25;
    EntradaMovimento ultimaEntrada_ = {}; // última leitura de executar()/esperar()
    bool executarPasso(Direcao d); // o passo de mover(), sem o registro
    uint16_t recuperacoes_ = 0;
    uint16_t leiturasTortas_ = 0;
    uint16_t rumosCorrigidos_ = 0;
    uint16_t ladosNaBatida_[2] = {0, 0}; // esquerda e direita no instante do último bloqueio andando
    bool aprendeuFrente_ = false;
    float percorridoTotal_ = 0; // ida e volta do último andarMm
    float desvioX_ = 0, desvioY_ = 0;

    // Paredes lidas pelo sentir(), cada uma contada uma vez (o Sul de uma
    // célula é o Norte da de baixo): índice de indiceParede().
    enum Vista : uint8_t { NUNCA_LIDA, LIDA, ATRAVESSADA };
    static const uint16_t TOTAL_PAREDES = MAX_LARG * MAX_ALT * 2;
    int8_t saldoParede_[TOTAL_PAREDES] = {};
    uint8_t vistaParede_[TOTAL_PAREDES] = {};
    uint8_t celulaX_ = 0, celulaY_ = 0;
    bool celulaConhecida_ = false; // celulaX_/Y_ valem (sentir desde o último mover)
    bool duvida_ = false;
    uint8_t duvidasSeguidas_ = 0;
    uint16_t relocalizacoes_ = 0;
    // 1 parede, 0 aberto, -1 não decide (fora do centro, pilastra).
    void lerLados(const EntradaMovimento &e, int8_t lido[3]) const;
    bool relocalizar(Labirinto &mapa); // false: continua em dúvida
    bool foraDaPartida(const EntradaMovimento &e) const;
    bool longitudinalPelaFrente(const EntradaMovimento &e, float &mm) const;
};
