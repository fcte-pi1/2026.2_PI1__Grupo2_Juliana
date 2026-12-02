#pragma once

#include <stdint.h>

#include "direcao.h"
#include "filtro_distancia.h" // CELULA_MM (18 cm, TAP e RF01-L) e DIST_MAX_CONFIAVEL

// Controle de movimento célula a célula (RF03-S, RF15-S, RF16-S). Lógica pura,
// sem Arduino: o robô chama atualizar() no laço com os encoders, o yaw e as
// distâncias, e aplica a potência devolvida nos motores. Os testes do
// computador fazem o mesmo com um robô simulado.
//
// Ângulos em graus, positivo = giro à esquerda (como o BNO085), 0 = para onde
// o robô apontava na largada.

// Constantes do robô. Os ganhos e as potências são o ponto de partida achado no
// simulador: AJUSTE NO ROBÔ (comandos F, <, > e U do console).
struct ParametrosMovimento
{
    float pulsosPorMm = 3305.0f / (3.14159265f * 34.0f); // encoder (motores.h) / perímetro da roda
    float larguraEixoMm = 95.0f; // MEDIR: centro a centro das rodas. Só vale sem o BNO085.
    // Larguras efetivas medidas pelo giro (comando Z), por sentido; 0 = larguraEixoMm.
    float larguraEixoDireitaMm = 0;
    float larguraEixoEsquerdaMm = 0;

    // Andar (potência = fração dos 5 V, como Motores::definir). Máximo pedido
    // pela equipe: PWM 50 de 255 com a bateria em 7,9 V = 1,56 V no motor.
    float potenciaMaxima = 0.31f;
    float potenciaMinima = 0.22f;     // abaixo disso o N20 pode não sair do lugar
    float ganhoDistancia = 0.005f;    // potência por mm que falta
    float ganhoRumo = 0.015f;         // potência de giro por grau de erro
    float correcaoMaxima = 0.5f;      // potência de giro máxima andando (0,25 saturava e o robô batia na parede direita)
    float ganhoLateral = 0.4f;        // graus de correção por mm fora do centro
    float correcaoLateralMaxima = 20; // graus (era 12: ~19 mm de correção até a coluna seguinte; depois das manobras de um giro o robô saía 17-32 mm fora e batia nela, labirinto novo 24/11/2026)
    // Sem o BNO085: o rumo medido pelas paredes (variação do erro lateral ao
    // longo de pelo menos baseRumoParedeMm) corrige o rumo dos encoders.
    float baseRumoParedeMm = 50;
    // Quando uma parede lateral aparece ou some, o sensor passa pelo canto e
    // mede valores intermediários. A medida lateral só vale depois de
    // estabilizarParedeMm andados sem trocar de parede nem saltar mais de
    // saltoLateralMm de uma leitura para a outra, e se der no máximo
    // lateralMaximoMm do eixo.
    float estabilizarParedeMm = 40;
    float saltoLateralMm = 8;
    float lateralMaximoMm = 40;
    // Só uma parede ao lado: anda isso mais longe dela que o centro. 0: com 12, em
    // (1,3) do labirinto novo o robô foi para o lado da coluna da passagem seguinte e
    // bateu nela (24/11/2026). Fica o ajuste para labirintos mais folgados.
    float afastadoUmaParedeMm = 0;
    float pesoRumoParede = 0.5f; // 0 = desliga, 1 = confia só na parede
    float toleranciaDistanciaMm = 5;

    // Girar no lugar
    float potenciaGiroMaxima = 0.31f;
    float potenciaGiroMinima = 0.40f; // 0,24: freando, a esquerda (para trás) travava abaixo de ~0,35 no labirinto (24/11/2026)
    // Girando à direita a roda direita vai para trás e precisa de mais: com 0,40
    // ela travava, a outra esperava e o giro saía em trancos (90° em 7,3 s contra
    // 1,2 s à esquerda; labirinto novo, 24/11/2026).
    float potenciaGiroMinimaDireita = 0.52f;
    // Robô maior que o do projeto (o de verdade, ~13 x 14,5 cm): giro de 90° com
    // parede do lado da varredura é feito isso mais longe dela (RoboFisico::
    // girarPara). 0 = no centro (robô do simulador). O main.cpp liga.
    float afastarNaVarreduraMm = 0;
    // Antes de cada giro de 90°, endireita pelos encoders (RoboFisico::
    // endireitar) e avança se houver parede atrás. Só com os encoders
    // calibrados por sentido: o main.cpp liga (pedido da equipe, 29/11/2026).
    bool alinharAntesDoGiro = false;
    // Robô de verdade (main.cpp liga, pedido da equipe, 29/11/2026, corrida 832):
    // de ré, depois de sair do lugar, roda que para de girar = encostou: para na
    // hora, sem reforço nem tranco (o tranco a 0,85 fazia a roda patinar e os
    // encoders contavam o que o robô não andou).
    bool pararReAoTravar = false;
    // O mesmo andando para a frente: depois de sair do lugar, roda que para de
    // girar com potência = resistência (pilastra, parede): para na hora e a
    // recuperação assume (pedido da equipe, 30/11/2026).
    bool pararFrenteAoTravar = false;
    // Meia-volta (beco) girando dois 90° à esquerda, com persistência, em vez
    // de ré; não deu, vai de ré (RoboFisico::meiaVoltaNoBeco).
    bool meiaVoltaGirando = false;
    // Parou pela parede da frente faltando mais que isso para o alvo: não
    // chegou, é bloqueio. 0 = regra antiga (bloqueio só antes da meia célula).
    float chegadaPelaFrenteFaltaMaxMm = 0;
    // Andando, um lado com parede abaixo disso (mesmo com a repulsão) para o
    // movimento como bloqueio. 0 = desligado (o main.cpp liga no robô).
    uint16_t colisaoLateralMm = 0;
    // Giro que trava é aceito se faltar até isso (RoboFisico::quaseNoRumo).
    float quaseNoRumoGraus = 10;
    float ganhoGiro = 0.008f; // potência por grau de erro
    float toleranciaGiroGraus = 2;
    uint16_t assentarGiroMs = 80; // tempo parado dentro da tolerância
    // No giro as duas rodas andam sempre juntas, em sentidos opostos (no
    // próprio eixo). A que se adianta perde potência e a outra ganha
    // ganhoSincronia por mm de diferença. Roda parada: as duas sobem juntas o
    // reforço até trancoGiro, mesmo acima do teto do PWM, só para vencer o atrito
    // parado (chão, 23/11/2026: com PWM até 70 nenhuma roda saía do lugar e,
    // esperando uma pela outra, o robô pivotava numa roda e depois na outra).
    float ganhoSincronia = 0.01f;
    float trancoGiro = 0.6f;
    // As duas rodas travadas há trancoForteAposMs: trancoForte nas duas por
    // trancoForteMs (emenda do piso, robô encostado). 0,85 = ~4,3 V no N20 (6 V nominal).
    float trancoForte = 0.85f;
    uint16_t trancoForteAposMs = 300;
    uint16_t trancoForteMs = 150;
    // Pulso inicial de arranque nos giros (ms): vence o atrito estático das
    // duas rodas juntas antes de uma esperar 120 ms pela outra (F1/F5).
    uint16_t kickstartGiroMs = 20;
    float kickstartGiroPotencia = 0.38f;

    uint16_t tempoMaximoMs = 4000; // por comando
    uint16_t tempoParadoMs = 800;  // com potência e sem pulsos nas duas rodas: bloqueado (colisão)

    // Roda parada com potência (atrito, motor mais duro que o outro): depois de
    // rodaParadaMs sem pulsos, a outra roda espera e a potência da parada sobe
    // reforcoPorSegundo até ela andar (no máximo potenciaArranqueMaxima). O
    // reforço fica aprendido para os próximos movimentos. Sem isso, uma roda
    // gira e a outra não, e o robô pivota em vez de girar no lugar (bancada,
    // 23/11/2026: bateu na parede no primeiro giro).
    uint16_t rodaParadaMs = 120;
    float reforcoPorSegundo = 1.2f;
    float potenciaArranqueMaxima = 0.65f;
    uint16_t esperaMaximaMs = 400; // andando, a roda que anda espera a travada no máximo isso

    // Parede da frente mais perto que isso, girando ou andando: para na hora,
    // calibrado ou não (no centro da célula a parede fica a ~4-6 cm).
    uint16_t distanciaMinimaFrenteMm = 25;
    // Andando para a frente com a frente calibrada: para também quando ela lê
    // menos que frontalCentroMm - isso (calibração no robô), em qualquer avanço (reta, recuperação,
    // manobra). Com 25 o robô só freava encostado e ficava empurrando a parede
    // (30/11/2026, 18:15, (2,2): frente a 24-37 mm por segundos).
    // Era 10: com a aproximação de 15 mm antes do giro (abaixo), o freio tem de
    // ficar além dela. Freia a ~35 mm (referência ~55); o mínimo absoluto (25) continua.
    uint16_t folgaFrenteAndandoMm = 20;
    // Giro de 90° com parede na frente (bifurcação, canto; com alinharAntesDoGiro):
    // antes de girar, chega isso além do centro, mais perto dela. A traseira se
    // afasta das pilastras da passagem de trás (pedido da equipe, 30/11/2026:
    // em (3,0), do Sul para o Oeste, centrado, o giro saía limpo 4 vezes em 14).
    // Menor que folgaFrenteAndandoMm, senão o freio da frente corta a aproximação.
    // Era 8 (giros limpos 70% -> 91%). Pedido da equipe (30/11/2026, 21:19 e
    // 21:25): saindo do beco, em (2,2) do Leste para o Sul, chegava só ~10 mm
    // além do centro (frente 45) e pegava a pilastra; agora 15.
    uint16_t aproximarAntesDoGiroMm = 15;
    // Girando: o sensor da frente fica a ~53 mm do eixo das rodas e passa a
    // ~21-23 mm da parede do lado com o robô 1 cm fora do centro, sem encostar
    // (beco, 24/11/2026): 25 bloqueava o giro ali. Abaixo de 25 só bloqueia se
    // o robô saiu do lugar mais que pivoMaximoMm (pivotando numa roda); abaixo
    // de distanciaMinimaFrenteGiroMm, sempre.
    uint16_t distanciaMinimaFrenteGiroMm = 15;
    float pivoMaximoMm = 10; // giros bons no labirinto: até ~8 mm
    // Girando, um sensor do lado mais perto que isso de uma parede: o canto da
    // frente vai encostar; para antes (no centro da célula os lados leem 58-71
    // mm). 0 = só a frente vigia o giro. (Pedido da equipe, 25/11/2026: os
    // sensores guiam a curva, não só o choque depois.)
    uint16_t distanciaMinimaLadoGiroMm = 20;
    // Andando, parede lateral mais perto que isso da referência (ou abaixo de
    // 35 mm): ativa a correção lateral na hora, sem esperar estabilizarParedeMm,
    // para repulsão imediata antes de raspar na parede/pilastra.
    uint16_t distanciaPerigoLateralMm = 35;

    // Distâncias com o robô no centro da célula e parede do lado, medidas pela
    // calibração 'L' (#279). 0 = sem calibração: o controle usa só os encoders
    // para parar e só as duas paredes juntas para centralizar.
    uint16_t frontalCentroMm = 0;
    // Andando, parede da frente n células depois do destino corrige a distância
    // (até alcanceFundoMm: mais longe o VL53L0X lê curto), se discordar dos
    // encoders em menos de janelaFundoMm.
    uint16_t alcanceFundoMm = 400;
    float janelaFundoMm = 80;
    float alinhadoFundoGraus = 5;
    uint16_t esquerdaCentroMm = 0;
    uint16_t direitaCentroMm = 0;
};

// O que o controle lê a cada ciclo. Distâncias e paredes na ordem dos sensores
// (LadoSensor): esquerdo, frontal, direito.
struct EntradaMovimento
{
    uint32_t agora_ms;
    int32_t encoderEsquerdo; // pulsos, positivo = roda para frente
    int32_t encoderDireito;
    bool yawOk;              // BNO085 respondendo
    float yawGraus;
    uint16_t distancia_mm[3];
    bool parede[3];
};

struct SaidaMovimento
{
    float esquerdo; // -1 a 1, para Motores::definir
    float direito;
    bool frear;     // terminou: freio ativo
};

enum EstadoMovimento : uint8_t
{
    MOV_OCIOSO,
    MOV_ANDANDO,
    MOV_GIRANDO,
    MOV_CONCLUIDO,
    MOV_BLOQUEADO,     // as rodas pararam com potência (colisão) ou parede inesperada na frente
    MOV_TEMPO_ESGOTADO
};

const char *nomeMovimento(EstadoMovimento e);

// Ângulo (graus) da direção d do mapa, contado a partir da orientação inicial.
float anguloDe(Direcao d, Direcao orientacaoInicial);
// Direção do mapa mais perto do ângulo.
Direcao direcaoDe(float graus, Direcao orientacaoInicial);
// Ângulo em (-180, 180].
float normalizarGraus(float graus);

// Quanto o robô está fora do eixo do corredor (mm, + = à direita), pelas
// paredes dos lados: com as duas, a diferença; com uma só, a distância de
// referência da calibração. Devolve de onde veio a medida (0 = sem parede
// para medir, 1 = duas paredes, 2 = só a esquerda, 3 = só a direita).
uint8_t medirLateral(const EntradaMovimento &e, const ParametrosMovimento &p, float &lateral);
// Quanto o robô passou do centro da célula na direção em que aponta (mm),
// pela parede da frente. false sem parede na frente ou sem calibração.
bool medirLongitudinal(const EntradaMovimento &e, const ParametrosMovimento &p, float &longitudinal);

class ControleMovimento
{
public:
    explicit ControleMovimento(const ParametrosMovimento &p = ParametrosMovimento()) : p_(p) {}

    ParametrosMovimento &parametros() { return p_; }
    const ParametrosMovimento &parametros() const { return p_; }

    // Maior variação do yaw aceita entre dois ciclos. Mais que isso é o
    // BNO085 reiniciando (o yaw volta com outra referência): o ciclo usa os encoders.
    static constexpr float SALTO_YAW_GRAUS = 20;
    // pararReAoTravar: só depois de recuar isso (no arranque as rodas ainda não giram).
    static constexpr float RE_SAIU_DO_LUGAR_MM = 15;
    // Vigia lateral (colisaoLateralMm): só depois de andar isso e com o lado
    // pelo menos COLISAO_APROXIMOU_MM mais perto que no começo do movimento.
    static constexpr float COLISAO_DEPOIS_DE_MM = 20;
    static const uint16_t COLISAO_APROXIMOU_MM = 5;

    // Zera a odometria: o robô aponta para rumoGraus agora (na largada, 0).
    void reiniciar(const EntradaMovimento &e, float rumoGraus = 0);
    // Anda mm (negativo = de ré) mantendo o rumo, centralizando nas paredes e
    // parando pela parede da frente quando houver. lateralInicialMm é quanto
    // o robô já está fora do eixo (+ = à direita): sem parede dos lados, o
    // controle corrige pela odometria.
    // corrigirPeloFundo: parado há tempo (leitura da frente assentada), uma
    // parede da frente células adiante corrige a distância (ver comecar()).
    // pararPelaFrente = false: passo de manobra, anda os mm pedidos mesmo com
    // parede à frente (só a parada de segurança vale).
    // passagemLivre: o robô já atravessou essa passagem, não há parede antes do
    // destino; leitura da frente bem mais perto que ele é pilastra vista de
    // lado, não parada (a parada de segurança continua valendo).
    void andar(float mm, float rumoGraus, float lateralInicialMm = 0, bool corrigirPeloFundo = false,
               bool pararPelaFrente = true, bool passagemLivre = false);
    // Gira no lugar até o rumo.
    void girar(float rumoGraus);
    void parar() { estado_ = MOV_OCIOSO; }

    SaidaMovimento atualizar(const EntradaMovimento &e);

    EstadoMovimento estado() const { return estado_; }
    bool terminou() const { return estado_ >= MOV_CONCLUIDO; }
    bool ocupado() const { return estado_ == MOV_ANDANDO || estado_ == MOV_GIRANDO; }

    // Para o log (CT-SE07): rumo estimado, distância andada no comando atual,
    // erro lateral (mm, + = robô à direita do centro) e potência de correção.
    float rumo() const { return rumo_; }
    float percorridoMm() const { return percorrido_; }
    float erroLateralMm() const { return erroLateral_; }
    // Fora do eixo agora (+ = à direita), pelas paredes ou, sem elas, pela odometria.
    float lateralMm() const { return lateral_; }
    bool temReferenciaLateral() const { return temLateral_; }
    float sinalControle() const { return correcao_; }
    // Potência mínima aprendida de cada roda (0 = ainda não travou).
    float reforcoEsquerdo() const { return reforcoE_; }
    float reforcoDireito() const { return reforcoD_; }
    bool paradaPelaFrente() const { return usouFrente_ || usouFundo_; }

private:
    void odometria(const EntradaMovimento &e);
    void comecar(const EntradaMovimento &e);
    SaidaMovimento andando(const EntradaMovimento &e);
    void reforcarRodasParadas(const EntradaMovimento &e, SaidaMovimento &s);
    bool frenteMuitoPerto(const EntradaMovimento &e) const;
    void corrigirRumoPelaParede(const EntradaMovimento &e, uint8_t fonte);
    SaidaMovimento girando(const EntradaMovimento &e);
    bool vigiar(const EntradaMovimento &e); // bloqueio e tempo esgotado
    SaidaMovimento terminar(EstadoMovimento fim);

    ParametrosMovimento p_;
    EstadoMovimento estado_ = MOV_OCIOSO;
    bool comecou_ = false;

    // odometria
    bool temLeitura_ = false;
    int32_t ultimoE_ = 0, ultimoD_ = 0;
    float rumo_ = 0;
    // reforço de arranque de cada roda
    uint32_t ultimoPulsoE_ = 0, ultimoPulsoD_ = 0, ultimoCiclo_ = 0;
    float reforcoE_ = 0, reforcoD_ = 0;
    uint32_t esperaDesde_ = 0; // uma roda travada e a outra esperando desde
    uint32_t ambasParadasDesde_ = 0; // as duas rodas travadas desde
    bool yawAnteriorOk_ = false;
    float yawAnterior_ = 0;
    float avancoUltimo_ = 0; // mm andados no último ciclo (média das rodas)

    // comando atual
    float alvoMm_ = 0;
    float rumoAlvo_ = 0;
    int32_t inicioE_ = 0, inicioD_ = 0;
    uint32_t inicio_ = 0;
    uint32_t ultimoPulso_ = 0;
    uint32_t dentroDesde_ = 0;
    bool dentro_ = false;

    float percorrido_ = 0;
    float erroLateral_ = 0;
    float lateral_ = 0;
    uint8_t fonteRef_ = 0; // referência do rumo pela parede: fonte, lateral e avanço
    float lateralRef_ = 0, avancoRef_ = 0;
    uint8_t fonteAtual_ = 0; // de onde vem a medida lateral agora e onde ela trocou
    float trocaFonte_ = 0;
    float medidaAnterior_ = 0;
    bool temLateral_ = false;
    float correcao_ = 0;
    bool usouFrente_ = false;
    bool usouFundo_ = false; // distância corrigida por uma parede mais adiante
    bool corrigirPeloFundo_ = false;
    bool pararPelaFrente_ = true;
    bool passagemLivre_ = false;
    uint16_t distanciaInicio_[3] = {0, 0, 0}; // leituras no começo do movimento (vigia lateral)
};
