#include "robo_fisico.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace
{
// Índice da parede entre (x, y) e o vizinho em d, a mesma vista dos dois
// lados. -1 na borda de baixo ou da esquerda (fora do mapa).
int16_t indiceParede(uint8_t x, uint8_t y, Direcao d)
{
    if (d == SUL)
    {
        if (y == 0)
            return -1;
        y--;
        d = NORTE;
    }
    else if (d == OESTE)
    {
        if (x == 0)
            return -1;
        x--;
        d = LESTE;
    }
    if (x >= MAX_LARG || y >= MAX_ALT)
        return -1;
    return (int16_t)((x * MAX_ALT + y) * 2 + (d == LESTE ? 1 : 0));
}
} // namespace

bool RoboFisico::calibrar()
{
    if (!hw_.sensoresOk())
        return false;
    ultimaEntrada_ = hw_.ler();
    controle_.reiniciar(ultimaEntrada_, 0);
    ultimo_ = MOV_OCIOSO;
    recuperacoes_ = 0;
    rumosCorrigidos_ = 0;
    leiturasTortas_ = 0;
    aprendeuFrente_ = false;
    desvioX_ = desvioY_ = 0;
    bloqueiosSeguidos_ = 0;
    naoGirouSeguidos_ = 0;
    memset(saldoParede_, 0, sizeof(saldoParede_));
    memset(vistaParede_, 0, sizeof(vistaParede_));
    celulaConhecida_ = false;
    duvida_ = false;
    duvidasSeguidas_ = 0;
    relocalizacoes_ = 0;
    return true;
}

void RoboFisico::esperar(uint16_t ms)
{
    uint32_t t0 = hw_.ler().agora_ms;
    for (;;)
    {
        EntradaMovimento e = hw_.ler();
        ultimaEntrada_ = e;
        controle_.atualizar(e); // mantém a odometria em dia
        if (e.agora_ms - t0 >= ms || hw_.abortado())
            return;
    }
}

float RoboFisico::somaDosLados()
{
    esperar(ESPERA_SENSORES_MS);
    return somaDosLados(hw_.ler());
}

float RoboFisico::somaDosLados(const EntradaMovimento &e) const
{
    const ParametrosMovimento &p = controle_.parametros();
    uint16_t esq = e.distancia_mm[0], dir = e.distancia_mm[2];
    // Os dois detectores precisam dizer "parede": um lado aberto vendo a
    // coluna do canto (~100 mm) parecia robô 41° torto e o alinhamento girava
    // em volta de si (corrida 806, 28/11/2026, em (1,0)).
    if (!e.parede[0] || !e.parede[2] || esq == 0 || dir == 0 || esq > p.esquerdaCentroMm + ALCANCE_ALINHAMENTO_MM ||
        dir > p.direitaCentroMm + ALCANCE_ALINHAMENTO_MM)
        return -1;
    return (float)esq + dir;
}

// Sem BNO085 o rumo vem só dos encoders, e uma roda que patina deixa o robô
// torto achando que está reto (corrida 805, 28/11/2026: ~30° em (3,1), bateu
// o canto 10 vezes e desistiu). Entre duas paredes, a soma dos lados dá o
// ângulo (reta / soma = cos), mas não o sentido: gira o ângulo para um lado,
// mede, e se piorou tenta o outro. Onde a soma volta à de reto, o robô está
// na direção cardeal que achava, e o rumo dos encoders é corrigido para ela.
bool RoboFisico::alinharPelasParedes(const EntradaMovimento &e)
{
    const ParametrosMovimento &p = controle_.parametros();
    if (!p.esquerdaCentroMm || !p.direitaCentroMm)
        return false;
    const float reta = (float)p.esquerdaCentroMm + p.direitaCentroMm;
    float soma = somaDosLados(e); // leitura já assentada de quem chama
    if (soma < 0 || soma - reta <= TOLERANCIA_ALINHAMENTO_MM)
        return false;
    const float rumoCardeal = anguloDe(direcao(), inicial_);
    const float rumoInicial = controle_.rumo();
    if (acosf(fminf(1.0f, reta / soma)) * 57.2957795f > MAX_ALINHAMENTO_GRAUS)
        return false; // mais torto que isso não cabe entre as paredes: leitura errada
    // Até 3 rodadas (o ângulo pela soma é aproximado: os sensores não ficam no
    // eixo das rodas), cada uma só se a anterior melhorou, e nunca mais longe
    // que MAX_ALINHAMENTO_GRAUS de onde começou.
    for (uint8_t rodada = 0; rodada < 3 && soma - reta > TOLERANCIA_ALINHAMENTO_MM && !hw_.abortado(); rodada++)
    {
        float graus = acosf(fminf(1.0f, reta / soma)) * 57.2957795f;
        float base = controle_.rumo();
        if (fabsf(normalizarGraus(base - rumoInicial)) + graus > MAX_ALINHAMENTO_GRAUS + SONDA_ALINHAMENTO_GRAUS)
            break;
        // Sonda o sentido com um giro curto: girar o ângulo todo para o lado
        // errado dobra o erro e o canto bate na parede (simulador, 28/11/2026).
        float sonda = fminf(SONDA_ALINHAMENTO_GRAUS, graus);
        controle_.girar(normalizarGraus(base + sonda));
        executar();
        float s = somaDosLados();
        float sinal = s >= 0 && s < soma ? 1.0f : -1.0f;
        controle_.girar(normalizarGraus(base + sinal * graus));
        executar();
        s = somaDosLados();
        if (s < 0 || s >= soma)
            break; // não melhorou: não insiste
        soma = s;
    }
    if (soma < 0 || soma - reta > TOLERANCIA_ALINHAMENTO_MM)
    {
        // Não achou onde fica reto: a leitura não era o robô torto (coluna,
        // parede só de um lado). Volta para onde estava.
        controle_.girar(rumoInicial);
        executar();
        return false;
    }
    ultimaEntrada_ = hw_.ler();
    controle_.reiniciar(ultimaEntrada_, rumoCardeal);
    rumosCorrigidos_++;
    return true;
}

// Desvio do centro da célula na direção d (mm, + = além do centro).
float RoboFisico::desvioAo(Direcao d) const
{
    return desvioX_ * deslocamentoX(d) + desvioY_ * deslocamentoY(d);
}

// Grava o desvio a partir das componentes ao longo de d e à direita de d.
void RoboFisico::definirDesvio(Direcao d, float longitudinal, float lateral)
{
    Direcao r = girarDireita(d);
    desvioX_ = deslocamentoX(d) * longitudinal + deslocamentoX(r) * lateral;
    desvioY_ = deslocamentoY(d) * longitudinal + deslocamentoY(r) * lateral;
}

void RoboFisico::lerLados(const EntradaMovimento &e, int8_t lido[3]) const
{
    const ParametrosMovimento &p = controle_.parametros();
    const uint16_t ref[3] = {p.esquerdaCentroMm, p.frontalCentroMm, p.direitaCentroMm};
    for (uint8_t i = 0; i < 3; i++)
    {
        const uint16_t d = e.distancia_mm[i];
        if (e.parede[i] && ref[i] && d > 0 && d <= ref[i] + PAREDE_AMBIGUA_MM)
            lido[i] = 1;
        else if (!e.parede[i] && d >= FRENTE_LIVRE_GIRO_MM)
            lido[i] = 0;
        else
            lido[i] = -1; // pilastra, parede da célula seguinte, leitura falha
    }
}

void RoboFisico::avaliarPose(const Labirinto &mapa, uint8_t x, uint8_t y, Direcao frente, const int8_t lido[3],
                             uint8_t &acertos, uint8_t &erros) const
{
    const Direcao lados[3] = {girarEsquerda(frente), frente, girarDireita(frente)};
    acertos = erros = 0;
    for (uint8_t i = 0; i < 3; i++)
    {
        if (lido[i] < 0 || !mapa.conhecida(x, y, lados[i]))
            continue;
        if ((mapa.temParede(x, y, lados[i]) ? 1 : 0) == lido[i])
            acertos++;
        else
            erros++;
    }
}

// Depois de um passo com problema o rumo pode estar errado. Esquadreja pela
// parede da frente, centraliza, lê os 3 lados e compara com o mapa nos 4 rumos
// da própria célula: troca o rumo só se outro for o único que bate sem erro,
// com as 3 leituras conhecidas, e o de agora errar ou bater bem menos.
// Nunca troca de célula: o robô anda de célula em célula, e mudar de célula
// "no papel" virava pulo na telemetria e mapa errado (corridas das 18:02, 19:44
// e 20:42, 30/11/2026: beco antigo, volta para o beco e pulo na diagonal de
// (2,1) para (1,2)). true: decidiu (trocou ou manteve); false: dúvida.
bool RoboFisico::relocalizar(Labirinto &mapa)
{
    esperar(ESPERA_SENSORES_MS);
    EntradaMovimento e = hw_.ler();
    if (e.parede[1] && e.distancia_mm[1] > 0 && e.distancia_mm[1] < ALINHAR_FRENTE_MAX_MM && !hw_.abortado())
        alinharPelaFrente();
    centralizarPelosSensores();
    if (hw_.abortado())
        return false;
    Direcao frente = direcao();
    if (fabsf(normalizarGraus(controle_.rumo() - anguloDe(frente, inicial_))) > ALINHADO_GRAUS)
        return false; // torto: os sensores veem as paredes na diagonal
    esperar(ESPERA_SENSORES_MS);
    e = hw_.ler();
    ultimaEntrada_ = e;
    int8_t lido[3];
    lerLados(e, lido);
    uint8_t acertosMapa, errosMapa;
    avaliarPose(mapa, mapa.x(), mapa.y(), frente, lido, acertosMapa, errosMapa);
    static const Direcao RUMOS[4] = {NORTE, LESTE, SUL, OESTE};
    uint8_t melhor = 0, empates = 0;
    Direcao md = frente;
    for (uint8_t r = 0; r < 4; r++)
    {
        if (RUMOS[r] == frente)
            continue;
        uint8_t a, err;
        avaliarPose(mapa, mapa.x(), mapa.y(), RUMOS[r], lido, a, err);
        if (err > 0 || a == 0)
            continue;
        if (a > melhor)
        {
            melhor = a;
            empates = 1;
            md = RUMOS[r];
        }
        else if (a == melhor)
            empates++;
    }
    if (melhor >= 3 && empates == 1 && (errosMapa > 0 || melhor >= acertosMapa + 2))
    {
        const float delta = normalizarGraus(anguloDe(md, inicial_) - anguloDe(frente, inicial_));
        controle_.reiniciar(ultimaEntrada_, normalizarGraus(controle_.rumo() + delta));
        mapa.girar(md);
        desvioX_ = desvioY_ = 0; // acabou de centralizar
        relocalizacoes_++;
        return true;
    }
    return errosMapa == 0; // nada contradiz o mapa: segue com ele
}

// Posição ao longo da direção atual (mm, + = além do centro) pela frente: a
// parede da própria célula ou, sem ela, a de n células adiante (até
// ALCANCE_CONFIRMACAO_MM; dentro de janelaFundoMm, sem dúvida de n). Labirinto
// novo, 24/11/2026: em (1,1) a frente lia 215 em vez de 231, o robô estava 16
// mm além do centro, e virado para o Norte batia na coluna.
bool RoboFisico::longitudinalPelaFrente(const EntradaMovimento &e, float &mm) const
{
    const ParametrosMovimento &p = controle_.parametros();
    float medida = 0;
    if (medirLongitudinal(e, p, medida) && fabsf(medida) <= p.lateralMaximoMm)
    {
        mm = medida;
        return true;
    }
    // Não cabe como parede da própria célula: a de n células adiante (mesmo
    // com o detector dizendo "parede", perto do limiar: 146 mm é a parede
    // uma célula adiante com o robô 73 mm além do centro).
    if (!p.frontalCentroMm || e.distancia_mm[1] == 0 || e.distancia_mm[1] > ALCANCE_CONFIRMACAO_MM)
        return false;
    const float n = roundf(((float)e.distancia_mm[1] - p.frontalCentroMm) / CELULA_MM);
    const float alem = p.frontalCentroMm + n * CELULA_MM - e.distancia_mm[1];
    if (n < 1 || fabsf(alem) > p.janelaFundoMm)
        return false;
    mm = alem;
    return true;
}

// Marca as paredes da célula vistas pela frente, esquerda e direita do robô e,
// com ele parado, corrige o desvio do centro pelas distâncias até elas.
// A frente é a direção física (pelo rumo), não a do mapa: se as duas
// divergissem, as paredes iriam para o lado errado.
void RoboFisico::sentir(Labirinto &mapa)
{
    // Em dúvida (passo com problema): relocaliza antes; sem decidir, não marca
    // parede nenhuma (o mapa ficaria com as paredes de outra célula), até
    // DUVIDAS_MAX vezes seguidas.
    if (duvida_ && !hw_.abortado())
    {
        if (relocalizar(mapa) || ++duvidasSeguidas_ >= DUVIDAS_MAX)
        {
            duvida_ = false;
            duvidasSeguidas_ = 0;
        }
        else
        {
            leiturasTortas_++;
            return;
        }
    }
    esperar(ESPERA_SENSORES_MS);
    EntradaMovimento e = hw_.ler();
    ultimaEntrada_ = e;
    Direcao frente = direcao();
    // Giro que não terminou (encostou no meio): os sensores veem as paredes na
    // diagonal. Melhor não marcar nada do que marcar parede onde não tem.
    if (fabsf(normalizarGraus(controle_.rumo() - anguloDe(frente, inicial_))) > ALINHADO_GRAUS)
    {
        leiturasTortas_++;
        return;
    }
    // Os encoders dizem "reto", os lados dizem "torto": valem os lados.
    if (alinharPelasParedes(e))
    {
        e = hw_.ler();
        ultimaEntrada_ = e;
    }
    // Muito fora do centro (giro que travou, manobra), os sensores veem as
    // paredes de outro jeito: parede falsa no mapa e "sem caminho" no fim
    // (labirinto, 24/11/2026). Também não marca.
    if (fabsf(desvioX_) > FORA_DO_CENTRO_MM || fabsf(desvioY_) > FORA_DO_CENTRO_MM)
    {
        leiturasTortas_++;
        return;
    }
    ParametrosMovimento &p = controle_.parametros();
    // Parou longe do centro pela parede da frente (o freio passa ~20 mm por
    // causa do atraso da mediana): acerta a posição antes de ler os lados. Com
    // o robô 22 mm além, o sensor da esquerda ficou na altura da coluna do
    // canto e marcou uma parede que não existe (labirinto novo, 24/11/2026, (3,1)).
    float medidaFrente = 0;
    // Também pela parede n células adiante: chegando em (2,1) 73 mm além do
    // centro (frente 157, a parede do fim de (2,2)), o sensor da esquerda viu
    // a pilastra da quina e gravou uma parede Oeste que não existe; a medida
    // pela parede distante só vinha depois de gravar (corrida das 19:55, 30/11/2026).
    if (longitudinalPelaFrente(e, medidaFrente) && fabsf(medidaFrente) > CENTRALIZAR_NO_SENTIR_MM && !hw_.abortado())
    {
        andarMm(-medidaFrente, anguloDe(frente, inicial_));
        esperar(ESPERA_SENSORES_MS);
        e = hw_.ler();
        ultimaEntrada_ = e;
    }
    const Direcao lados[3] = {girarEsquerda(frente), frente, girarDireita(frente)};
    const uint16_t ref[3] = {p.esquerdaCentroMm, p.frontalCentroMm, p.direitaCentroMm};
    for (uint8_t i = 0; i < 3; i++)
    {
        // Parede longe da referência do centro (entre a da célula e a da
        // seguinte): o robô está deslocado ou torto, a leitura não decide.
        // Fica desconhecido (na exploração conta como aberto); se for parede,
        // o andar descobre. Labirinto novo, 24/11/2026: em (1,3), depois de
        // um giro que travou, a frente leu 115 mm e virou parede falsa.
        if (e.parede[i] && ref[i] && e.distancia_mm[i] > ref[i] + PAREDE_AMBIGUA_MM)
        {
            leiturasTortas_++;
            continue;
        }
        // Borda, passagem atravessada ou lado que o mapa já sabia sem leitura
        // daqui (pedido da equipe, 24/11/2026: parede no caminho por onde ele
        // passou): o mapa manda.
        int16_t k = indiceParede(mapa.x(), mapa.y(), lados[i]);
        if (k < 0 || vistaParede_[k] == ATRAVESSADA ||
            (vistaParede_[k] == NUNCA_LIDA && mapa.conhecida(mapa.x(), mapa.y(), lados[i])))
            continue;
        // Uma leitura só não decide para sempre (corrida 803, 28/11/2026: em
        // (3,1) a parede Oeste foi vista, uma leitura de volta a apagou e o lado
        // aberto não fechava mais: o robô bateu nela até desistir). Empate
        // conta como aberto: o robô vai lá e o sensor da frente desempata.
        vistaParede_[k] = LIDA;
        int8_t s = (int8_t)(saldoParede_[k] + (e.parede[i] ? 1 : -1));
        if (s > MAX_SALDO_PAREDE)
            s = MAX_SALDO_PAREDE;
        if (s < -MAX_SALDO_PAREDE)
            s = -MAX_SALDO_PAREDE;
        saldoParede_[k] = s;
        if (s > 0)
            mapa.marcarParede(mapa.x(), mapa.y(), lados[i]);
        else
            mapa.marcarAberta(mapa.x(), mapa.y(), lados[i]);
    }
    celulaX_ = mapa.x();
    celulaY_ = mapa.y();
    celulaConhecida_ = true;
    // Sem referência da frente: parado no centro (pelos encoders, sem desvio
    // grande) e com parede na frente, a distância de agora vira a referência.
    if (p.frontalCentroMm == 0 && e.parede[1] && e.distancia_mm[1] > 0 && e.distancia_mm[1] < 150 &&
        fabsf(desvioAo(frente)) < 10)
    {
        p.frontalCentroMm = e.distancia_mm[1];
        aprendeuFrente_ = true;
    }
    // Medidas fora do plausível (sensor no canto de uma parede) ficam de fora.
    float longitudinal = desvioAo(frente), lateral = desvioAo(girarDireita(frente)), medida = 0;
    if (longitudinalPelaFrente(e, medida))
        longitudinal = medida;
    if (medirLateral(e, p, medida) && fabsf(medida) <= p.lateralMaximoMm)
        lateral = medida;
    definirDesvio(frente, longitudinal, lateral);
}

bool RoboFisico::executar()
{
    while (true)
    {
        EntradaMovimento e = hw_.ler();
        ultimaEntrada_ = e;
        if (hw_.abortado())
        {
            controle_.parar();
            hw_.aplicar({0, 0, true});
            ultimo_ = MOV_OCIOSO;
            return false;
        }
        SaidaMovimento s = controle_.atualizar(e);
        hw_.aplicar(s);
        hw_.observar(controle_);
        if (controle_.terminou())
        {
            ultimo_ = controle_.estado();
            return ultimo_ == MOV_CONCLUIDO;
        }
    }
}

void RoboFisico::somarDesvio(Direcao d, float mm)
{
    desvioX_ += deslocamentoX(d) * mm;
    desvioY_ += deslocamentoY(d) * mm;
}

// Andou mm no rumo de agora, que pode ser diagonal (manobra no meio de um
// giro). Somar na direção cardeal mais próxima errava centímetros depois de
// algumas manobras: o robô achava que estava no centro, a coluna ao lado virou
// parede (labirinto novo, 24/11/2026, (1,1)).
void RoboFisico::somarDesvioPeloRumo(float mm)
{
    float a = normalizarGraus(controle_.rumo() - anguloDe(LESTE, inicial_)) / 57.2957795f;
    desvioX_ += mm * cosf(a);
    desvioY_ += mm * sinf(a);
}

// Meia-volta persistente (labirinto novo, 25/11/2026: no beco (3,2) o giro
// único de 180° batia os cantos e travava, na main e com a bússola). Cada
// rodada abre espaço (ré até a parede da frente ficar a centro + recuo, o recuo
// cresce a cada rodada: atrás do beco é aberto) e gira no máximo 90° pelo
// girarPara, que afasta da parede da varredura e tem as próprias recuperações.
// Continua do rumo em que parou até faltar QUASE_NO_RUMO_GRAUS.
bool RoboFisico::meiaVolta(float rumoGraus)
{
    uint8_t recuos = 0;
    for (uint8_t rodada = 0; rodada < MAX_RODADAS_MEIA_VOLTA && !hw_.abortado(); rodada++)
    {
        float falta = normalizarGraus(rumoGraus - controle_.rumo());
        if (fabsf(falta) <= QUASE_NO_RUMO_GRAUS)
            return true;
        // Ré só ainda de frente para o fundo: depois de girar, o sensor da
        // frente vê a parede do lado e a ré levaria o robô para o lado.
        if (fabsf(falta) > 150)
        {
            const uint16_t refFrente = controle_.parametros().frontalCentroMm;
            uint16_t recuo = RECUO_MEIA_VOLTA_MM + recuos * RECUO_MEIA_VOLTA_PASSO_MM;
            if (recuo > RECUO_MEIA_VOLTA_MAX_MM)
                recuo = RECUO_MEIA_VOLTA_MAX_MM;
            uint16_t frente = hw_.ler().distancia_mm[1];
            if (refFrente && frente > 0 && frente < refFrente + recuo)
            {
                controle_.andar(-(float)(refFrente + recuo - frente), controle_.rumo());
                executar();
                somarDesvioPeloRumo(controle_.percorridoMm());
                recuos++;
            }
        }
        float passo = fabsf(falta) > 90 ? 90 : fabsf(falta);
        girarPara(normalizarGraus(controle_.rumo() + (falta < 0 ? -passo : passo)));
        if (fabsf(normalizarGraus(rumoGraus - controle_.rumo())) > fabsf(falta) - PROGRESSO_MINIMO_GIRO_GRAUS)
            recuperacoes_++; // a rodada não avançou: a próxima recua mais
    }
    return fabsf(normalizarGraus(rumoGraus - controle_.rumo())) <= QUASE_NO_RUMO_GRAUS;
}

// Gira até o rumo. Se bloquear (encostou na parede ou as rodas travaram),
// manobra e tenta de novo, até MAX_TENTATIVAS_GIRO: anda curto para a frente
// (frente livre) ou de ré (frente perto), como uma baliza, e, com
// 90° ou mais faltando, começa a tentativa seguinte girando para o outro lado
// (numa meia-volta dá no mesmo). Antes tentava uma vez só e desistia: no
// labirinto (24/11/2026) o robô ficava fora do lugar e lia parede falsa.
bool RoboFisico::aproximarDaFrente()
{
    const ParametrosMovimento &p = controle_.parametros();
    if (!p.frontalCentroMm || !p.aproximarAntesDoGiroMm || hw_.abortado())
        return false;
    esperar(ESPERA_SENSORES_MS);
    const EntradaMovimento e = hw_.ler();
    ultimaEntrada_ = e;
    const uint16_t f = e.distancia_mm[1];
    // Só reto diante da parede (frente perto da referência do centro): torto,
    // "para a frente" leva o robô na diagonal para o canto.
    if (!e.parede[1] || f == 0 || abs((int)f - (int)p.frontalCentroMm) > FRENTE_RETA_TOLERANCIA_MM)
        return false;
    const float mm = (float)f - (p.frontalCentroMm - p.aproximarAntesDoGiroMm);
    if (mm > 2)
    {
        // Manobra (não para pela frente no centro); o freio da frente protege.
        // Passo curto: soma a tolerância de parada, senão ela come quase tudo.
        controle_.andar(mm + p.toleranciaDistanciaMm, controle_.rumo(), 0, false, false);
        executar();
        somarDesvioPeloRumo(controle_.percorridoMm());
    }
    return true;
}

bool RoboFisico::girarPara(float rumoGraus)
{
    if (fabsf(normalizarGraus(rumoGraus - controle_.rumo())) > 150)
    {
        if (!meiaVolta(rumoGraus))
            return false;
        // Termina no rumo exato (a meia-volta para a até QUASE_NO_RUMO_GRAUS).
        controle_.girar(rumoGraus);
        return executar() || quaseNoRumo(rumoGraus);
    }
    // Giro de ~90° com parede do lado para onde a traseira varre (girando à
    // direita ela vai para a esquerda, e vice-versa): no centro o canto de trás
    // pega nela (labirinto novo, 24/11/2026: em (1,1), centrado, o giro de Oeste
    // para Norte parava sempre em 153° com as duas rodas a 0,6). Gira num ponto
    // afastarNaVarreduraMm mais longe da parede, no mesmo lugar ao longo do
    // corredor: recua, gira ANGULO_DESVIO_GRAUS, avança na diagonal, gira o resto.
    float falta = normalizarGraus(rumoGraus - controle_.rumo());
    // Giro de 90° no lugar (afastarNaVarreduraMm = 0) gira sem ré antes. O
    // recuo reto da parede da frente (corridas 174 e 176) disparava com o robô
    // já centrado (F~50 na volta do beco, em (3,0) do Sul para o Oeste): ele
    // recuava ~17 mm para a passagem de trás, o giro saía limpo, e a reta
    // seguinte, compensando o desvio, enganchava na pilastra e travava
    // (corridas 198 e 200, 30/11/2026).
    if (controle_.parametros().afastarNaVarreduraMm > 0 && fabsf(falta) > 60 && fabsf(falta) < 120)
    {
        EntradaMovimento e = hw_.ler();
        ParametrosMovimento &p = controle_.parametros();
        uint8_t lado = falta < 0 ? 0 : 2;
        uint16_t ref = lado == 0 ? p.esquerdaCentroMm : p.direitaCentroMm;
        uint16_t dist = e.distancia_mm[lado];
        // Parede na frente: o canto da frente varre até ~97 mm do centro e a
        // parede fica a ~84. Recua até sobrar FOLGA_FRENTE_GIRO_MM além da
        // referência (corrida 812, 28/11/2026: no canto (3,0) a diagonal voltava
        // ao mesmo ponto, o canto encostou na parede do Leste e o giro travou
        // 40 s). O próximo mover() compensa o recuo pelo desvio.
        uint16_t frente = e.distancia_mm[1];
        float recuoFrente = 0;
        if (p.frontalCentroMm && frente > 0 && frente < p.frontalCentroMm + FOLGA_FRENTE_GIRO_MM)
            recuoFrente = (float)(p.frontalCentroMm + FOLGA_FRENTE_GIRO_MM - frente);
        if (ref && dist > 0 && dist < ref + PAREDE_NA_VARREDURA_MM)
        {
            const float a = ANGULO_DESVIO_GRAUS / 57.2957795f;
            // Limita o recuo somado a RECUO_MAXIMO_GIRO_MM para não sair da
            // própria célula e enganchar nas pilastras da passagem de trás
            // (corrida 818, (3,1)). Quem cede é a diagonal, não a folga da
            // frente: com a ré cortada e a diagonal inteira, o robô voltava
            // para perto da parede da frente (corrida 821, (3,0)).
            const float diagonal = fmaxf(0.0f, fminf(p.afastarNaVarreduraMm / sinf(a),
                                                     (RECUO_MAXIMO_GIRO_MM - recuoFrente) / cosf(a)));
            const float recuoTotal = fminf(diagonal * cosf(a) + recuoFrente, RECUO_MAXIMO_GIRO_MM);
            float rumo0 = controle_.rumo();
            controle_.andar(-recuoTotal, rumo0);
            executar();
            somarDesvioPeloRumo(controle_.percorridoMm());
            controle_.girar(normalizarGraus(rumo0 + (falta < 0 ? -ANGULO_DESVIO_GRAUS : ANGULO_DESVIO_GRAUS)));
            executar();
            if (!hw_.abortado())
            {
                // Passo de manobra: anda a diagonal pedida. Parando pela parede
                // da frente, voltava à distância do centro, desfazia a ré e o
                // canto batia na parede no resto do giro (corrida 821, (3,0)).
                controle_.andar(diagonal, controle_.rumo(), 0, false, false);
                executar();
                somarDesvioPeloRumo(controle_.percorridoMm());
            }
        }
        else if (recuoFrente > 0)
        {
            controle_.andar(-recuoFrente, controle_.rumo());
            executar();
            somarDesvioPeloRumo(controle_.percorridoMm());
        }
    }
    // Parede na frente no começo do giro de 90°: referência para recomeçar
    // quando ele prender (pedido da equipe, 30/11/2026).
    const float rumoPartida = controle_.rumo();
    const EntradaMovimento ePartida = hw_.ler();
    const bool paredeDeReferencia = controle_.parametros().alinharAntesDoGiro && fabsf(falta) > 60 &&
                                    fabsf(falta) < 120 && ePartida.parede[1] && ePartida.distancia_mm[1] > 0 &&
                                    ePartida.distancia_mm[1] < ALINHAR_FRENTE_MAX_MM;
    controle_.girar(rumoGraus);
    if (executar() || quaseNoRumo(rumoGraus))
        return true;
    const float faltaInicial = fabsf(normalizarGraus(rumoGraus - controle_.rumo()));
    for (uint8_t tentativa = 1; tentativa < MAX_TENTATIVAS_GIRO; tentativa++)
    {
        // Insiste enquanto o giro avança; sem avanço nenhum em 3 tentativas
        // (roda morta, robô preso), as manobras só pivotam e ele bate.
        if (tentativa > 3 && faltaInicial - fabsf(normalizarGraus(rumoGraus - controle_.rumo())) < PROGRESSO_MINIMO_GIRO_GRAUS)
            return false;
        // Tempo esgotado também: o giro se arrastando no fim, faltando 2,7°, era
        // desistência com o robô praticamente alinhado (bancada J, 24/11/2026).
        if ((ultimo_ != MOV_BLOQUEADO && ultimo_ != MOV_TEMPO_ESGOTADO) || hw_.abortado())
            return false;
        recuperacoes_++;
        // Preso: volta a encarar a parede de antes do giro, esquadreja por ela
        // (centro, perpendicular, rumo zerado), reaproxima e gira de novo. Nas
        // tentativas ímpares; nas pares, a manobra de baixo (variar evita
        // repetir o mesmo erro até a insistência acabar).
        if (paredeDeReferencia && tentativa % 2 == 1)
        {
            controle_.girar(rumoPartida);
            executar();
            if (hw_.abortado())
                return false;
            alinharPelaFrente();
            aproximarDaFrente();
            controle_.girar(rumoGraus);
            if (executar() || quaseNoRumo(rumoGraus))
                return true;
            continue;
        }
        EntradaMovimento e = hw_.ler();
        // Os sensores dizem qual canto está perto: frente ou um lado (cantos da
        // frente) perto, ré; nada perto, foi a traseira (sem sensor), frente.
        bool frenteLivre = (e.distancia_mm[1] == 0 || e.distancia_mm[1] > FRENTE_LIVRE_MANOBRA_MM) &&
                           (e.distancia_mm[0] == 0 || e.distancia_mm[0] > LADO_PERTO_MANOBRA_MM) &&
                           (e.distancia_mm[2] == 0 || e.distancia_mm[2] > LADO_PERTO_MANOBRA_MM);
        // Frente livre: quem bateu foi a traseira (girando, ela vai para o lado
        // oposto ao novo rumo), então anda para a frente; frente perto, ré.
        // Labirinto novo, 24/11/2026: em (1,1), girando de Oeste para Norte com a
        // parede Sul a 5 cm, a ré levava o robô para cima dela a cada tentativa.
        float manobra = frenteLivre ? RECUO_MM : -RECUO_MM;
        controle_.andar(manobra, controle_.rumo());
        executar();
        somarDesvioPeloRumo(controle_.percorridoMm());
        // Não saiu do lugar: o canto preso está desse lado. Tenta o outro na
        // hora (labirinto novo, 24/11/2026: a ré não andava nada e só a manobra
        // para a frente, na tentativa seguinte, desentalava o giro).
        if (fabsf(controle_.percorridoMm()) < MANOBRA_MINIMA_MM && !hw_.abortado())
        {
            controle_.andar(-manobra, controle_.rumo());
            executar();
            somarDesvioPeloRumo(controle_.percorridoMm());
        }
        if (hw_.abortado())
            return false;
        float falta = normalizarGraus(rumoGraus - controle_.rumo());
        if (tentativa % 2 == 1 && fabsf(falta) >= 90)
        {
            // Um quarto de volta pelo outro lado; dali o giro curto até o rumo
            // continua nesse sentido.
            controle_.girar(normalizarGraus(controle_.rumo() - (falta > 0 ? 90 : -90)));
            if (!executar() && hw_.abortado())
                return false;
        }
        controle_.girar(rumoGraus);
        if (executar() || quaseNoRumo(rumoGraus))
            return true;
    }
    return false;
}

// Faltando até QUASE_NO_RUMO_GRAUS, o giro vale: andando, o controle de rumo
// corrige esse resto.
bool RoboFisico::quaseNoRumo(float rumoGraus)
{
    if (hw_.abortado() || fabsf(normalizarGraus(rumoGraus - controle_.rumo())) > controle_.parametros().quaseNoRumoGraus)
        return false;
    ultimo_ = MOV_CONCLUIDO;
    return true;
}

// Anda e, se bloquear no caminho (toque na parede, parede que o mapa não
// tinha), volta de ré o que andou: o robô fica no centro da célula de onde
// saiu, que é onde o mapa o registra (RF16-S).
bool RoboFisico::andarMm(float mm, float rumoGraus, float lateralInicialMm, bool corrigirPeloFundo,
                         bool voltarSeFalhar, bool passagemLivre)
{
    controle_.andar(mm, rumoGraus, lateralInicialMm, corrigirPeloFundo, true, passagemLivre);
    bool ok = executar();
    percorridoTotal_ = controle_.percorridoMm();
    if (ok)
        return true;
    EstadoMovimento falha = ultimo_;
    float andou = percorridoTotal_;
    // Lados no instante da batida (antes da ré): dizem de que lado está a
    // pilastra em que encostou (mover() desvia dela na tentativa seguinte).
    EntradaMovimento eb = hw_.ler();
    ladosNaBatida_[0] = eb.distancia_mm[0];
    ladosNaBatida_[1] = eb.distancia_mm[2];
    if (hw_.abortado() || fabsf(andou) < 10 || !voltarSeFalhar)
        return false;
    recuperacoes_++;
    controle_.andar(-andou, rumoGraus, controle_.lateralMm());
    executar();
    percorridoTotal_ += controle_.percorridoMm();
    ultimo_ = falha;
    return false;
}

// Bateu: anda SOLTAR_CONTATO_MM no sentido oposto ao do movimento que bateu
// (sentido: +1 frente, -1 ré) antes da próxima manobra; girando encostado, o
// canto arrasta e trava a roda (F3, 25/11/2026). percorridoTotal_ fica com o
// que andou aqui.
void RoboFisico::soltarContato(float rumoGraus, float sentido)
{
    andarMm(sentido > 0 ? -SOLTAR_CONTATO_MM : SOLTAR_CONTATO_MM, rumoGraus, controle_.lateralMm(), false, false);
}

// Anda sem voltar ao ponto de partida se falhar; bateu, solta o contato.
bool RoboFisico::andarSoltando(float mm, float rumoGraus)
{
    bool ok = andarMm(mm, rumoGraus, 0, false, false);
    somarDesvioPeloRumo(percorridoTotal_);
    if (!ok && ultimo_ == MOV_BLOQUEADO && !hw_.abortado())
    {
        soltarContato(rumoGraus, mm > 0 ? 1 : -1);
        somarDesvioPeloRumo(percorridoTotal_);
        ultimo_ = MOV_BLOQUEADO; // quem chamou ainda vê que bateu
    }
    return ok;
}

// Desloca o robô de lado (+ = para a direita) sem mudar o rumo: o robô de
// rodas não anda de lado, então vira DESLOCAR_GRAUS para o lado, anda na
// diagonal e volta ao eixo; a diagonal também avança, e um trecho reto no
// sentido contrário desfaz o avanço. Faz o reto antes (de ré) ou depois (de
// frente), o que couber: bloqueou um jeito, tenta o outro.
bool RoboFisico::deslocarDeLado(float mm, float eixo)
{
    const float a = DESLOCAR_GRAUS / 57.2957795f;
    const float diagonal = fabsf(mm) / sinf(a);
    const float avanco = diagonal * cosf(a);
    const float viraPara = normalizarGraus(eixo + (mm > 0 ? -DESLOCAR_GRAUS : DESLOCAR_GRAUS));
    // De ré não há sensor: com espaço na frente, a diagonal vai primeiro e a ré
    // depois (já longe da parede de trás); frente perto, ré primeiro.
    uint16_t frente = hw_.ler().distancia_mm[1];
    bool frenteLivre = frente == 0 || frente > controle_.parametros().frontalCentroMm + avanco;
    for (uint8_t jeito = 0; jeito < 2 && !hw_.abortado(); jeito++)
    {
        bool reAntes = (jeito == 0) != frenteLivre;
        if (reAntes)
            andarSoltando(-avanco, eixo);
        girarPara(viraPara);
        bool ok = andarSoltando(diagonal, viraPara);
        girarPara(eixo);
        if (!reAntes)
            andarSoltando(-avanco, eixo);
        if (ok)
            return true;
    }
    return false;
}

// Parede na frente: acha a perpendicular a ela (menor distância da frente)
// varrendo ALINHAR_PASSOS giros de ALINHAR_PASSO_GRAUS em volta do rumo atual,
// gira até ela e re-referencia o rumo do controle no eixo da célula. Corrige o
// rumo dos encoders que se perdeu (pedido da equipe, 28/11/2026: chegou torto
// ao beco, não marcou as paredes e ficou batendo na frente). Mesma ideia da
// calibração Z (perpendicularNaParede no main).
bool RoboFisico::alinharPelaFrente()
{
    // Colado na parede a varredura raspa o nariz nela e acha um mínimo falso
    // (30/11/2026, 18:15, (2,2): frente a 27 mm, varreu e zerou o rumo 35°
    // torto). Volta para o centro pela frente antes.
    centrarPelaFrente();
    const float base = controle_.rumo();
    float f[ALINHAR_PASSOS];
    for (uint8_t k = 0; k < ALINHAR_PASSOS; k++)
    {
        girarPara(normalizarGraus(base + ((int)k - ALINHAR_PASSOS / 2) * ALINHAR_PASSO_GRAUS));
        esperar(ESPERA_SENSORES_MS);
        uint16_t d = ultimaEntrada_.distancia_mm[1];
        f[k] = d > 0 ? d : 9999;
        if (hw_.abortado())
            return false;
    }
    uint8_t m = 0;
    for (uint8_t k = 1; k < ALINHAR_PASSOS; k++)
        if (f[k] < f[m])
            m = k;
    // Mínimo na borda da varredura: a perpendicular não está dentro dela (ou a
    // leitura enganou). Volta para onde estava sem mexer no rumo.
    if (f[m] > ALINHAR_FRENTE_MAX_MM || m == 0 || m == ALINHAR_PASSOS - 1)
    {
        girarPara(base);
        return false;
    }
    float desvio = ((int)m - ALINHAR_PASSOS / 2) * ALINHAR_PASSO_GRAUS;
    if (m > 0 && m < ALINHAR_PASSOS - 1)
    {
        // Parábola pelos três pontos em volta do mínimo.
        float den = f[m - 1] - 2 * f[m] + f[m + 1];
        if (den > 0)
            desvio += ALINHAR_PASSO_GRAUS * (f[m - 1] - f[m + 1]) / (2 * den);
    }
    // Só re-referencia o rumo se o giro até a perpendicular realmente concluiu
    // (corrida 818, 29/11/2026: antes, se o giro travasse, sobrescrevia o rumo).
    if (!girarPara(normalizarGraus(base + desvio)))
        return false;
    // Agora o robô está perpendicular à parede: o rumo de verdade é o eixo.
    controle_.reiniciar(ultimaEntrada_, anguloDe(direcao(), inicial_));
    return true;
}

// Recoloca o robô no centro da célula pelo que os sensores veem (pedido da
// equipe, 25/11/2026: preso ou torto, ele tem que sair com os sensores, não
// com uma manobra para cada caso): paredes dos lados dão o desvio lateral,
// a da frente o longitudinal. Sem parede para medir, não mexe.
void RoboFisico::centralizarPelosSensores(float limiteLateral)
{
    Direcao atual = direcao();
    const float eixo = anguloDe(atual, inicial_);
    if (fabsf(normalizarGraus(controle_.rumo() - eixo)) > QUASE_NO_RUMO_GRAUS)
        return; // torto: as leituras não dizem a posição
    ParametrosMovimento &p = controle_.parametros();
    for (uint8_t rodada = 0; rodada < 3 && !hw_.abortado(); rodada++)
    {
        // Duas leituras que concordam: logo depois de um giro a mediana dos
        // VL53L0X ainda mistura a direção antiga (na simulação, com a roda fraca,
        // uma leitura dessas mandava o robô para a parede).
        float lateral = 0, longitudinal = 0, lateral2 = 0, longitudinal2 = 0;
        esperar(ESPERA_SENSORES_MS);
        EntradaMovimento e = hw_.ler();
        bool temLateral = medirLateral(e, p, lateral) != 0 && fabsf(lateral) <= LATERAL_MAXIMO_SENSORES_MM;
        bool temFrente = medirLongitudinal(e, p, longitudinal) && fabsf(longitudinal) <= p.lateralMaximoMm;
        esperar(ESPERA_SENSORES_MS);
        e = hw_.ler();
        temLateral = temLateral && medirLateral(e, p, lateral2) != 0 && fabsf(lateral2 - lateral) <= LEITURAS_CONCORDAM_MM;
        temFrente = temFrente && medirLongitudinal(e, p, longitudinal2) &&
                    fabsf(longitudinal2 - longitudinal) <= LEITURAS_CONCORDAM_MM;
        lateral = (lateral + lateral2) / 2;
        longitudinal = (longitudinal + longitudinal2) / 2;
        if (temLateral && fabsf(lateral) > limiteLateral)
        {
            // lateral + = robô à direita do centro: vai para a esquerda.
            definirDesvio(atual, desvioAo(atual), lateral);
            deslocarDeLado(-lateral, eixo);
        }
        else if (temFrente && fabsf(longitudinal) > CENTRALIZAR_ANTES_DO_GIRO_MM)
        {
            definirDesvio(atual, longitudinal, desvioAo(girarDireita(atual)));
            andarMm(-longitudinal, eixo, 0, false, false);
            somarDesvio(atual, percorridoTotal_);
        }
        else
            return;
    }
}

// Volta uma célula de ré, sem girar (ver mover): o caminho atrás é o que o
// robô acabou de percorrer. Mantém o rumo de agora e a centralização pelas
// paredes dos lados; sem sensor atrás, para pelos encoders.
bool RoboFisico::recuarCelula(Direcao atual)
{
    float longitudinal = desvioAo(atual);
    // Sem voltar ao ponto de partida se falhar: sem sensor atrás, a traseira
    // bate na parede do fundo da célula de trás antes do centro (labirinto
    // novo, 25/11/2026: em (3,0), ~40 mm antes; voltando, o robô ia e vinha
    // entre (3,1) e (3,0)). Bateu depois da metade: chegou.
    // Torto (mais que RE_TORTA_GRAUS): recua no próprio rumo, as duas rodas para
    // trás; endireitar recuando gira o robô no lugar e, no beco, entala (corrida
    // de 28/11/2026: 17° torto, uma roda para a frente e a outra para trás, 0/0).
    float eixo = anguloDe(atual, inicial_);
    float rumoRe = fabsf(normalizarGraus(controle_.rumo() - eixo)) > RE_TORTA_GRAUS ? controle_.rumo() : eixo;
    // Parede à frente antes da ré (parado desde o sentir: leitura assentada):
    // confere depois se o robô andou mesmo (ver abaixo).
    const uint16_t frenteAntes = hw_.ler().distancia_mm[1];
    // Em etapas de RE_ETAPA_MM, endireitando entre elas (pedido da equipe,
    // 29/11/2026: a ré de uma vez saía torta, enganchava na pilastra e o robô
    // se perdia). Bateu (traseira na parede ou na pilastra): solta o contato,
    // endireita e tenta a etapa mais uma vez; girando encostado, o canto
    // arrasta e trava a roda (labirinto novo, 25/11/2026: em (3,0)).
    const float alvo = -(CELULA_MM + longitudinal);
    float andou = 0, lateral = desvioAo(girarDireita(atual));
    bool tentouDeNovo = false;
    const float tolerancia = controle_.parametros().toleranciaDistanciaMm;
    for (uint8_t etapa = 0; etapa < RE_ETAPAS_MAX && andou > alvo + tolerancia && !hw_.abortado(); etapa++)
    {
        if (andarMm(fmaxf(alvo - andou, -RE_ETAPA_MM), rumoRe, lateral, false, false))
        {
            andou += percorridoTotal_;
            lateral = controle_.lateralMm();
            endireitar();
            rumoRe = eixo;
            continue;
        }
        andou += percorridoTotal_;
        if (ultimo_ != MOV_BLOQUEADO || tentouDeNovo || hw_.abortado())
            break;
        tentouDeNovo = true;
        soltarContato(rumoRe, -1);
        andou += percorridoTotal_;
        endireitar();
        rumoRe = eixo;
        lateral = controle_.lateralMm();
    }
    // Posição em relação ao centro da célula de partida; passou da metade para
    // trás, está na de trás mesmo se a ré não completou (ver mover).
    float posicao = longitudinal + andou;
    bool ok;
    // Os encoders contam a ré com as rodas patinando no lugar (corrida 827: a
    // traseira enganchou na pilastra entre (3,1) e (3,0), o robô ficou e girou
    // para a parede achando que estava na célula de trás). Com parede à frente,
    // quanto ela se afastou é quanto o robô recuou de verdade.
    // Só a parede perto (na célula) mede bem os ~180 mm: mais longe, o cone
    // do VL53L0X pega as pilastras do corredor e lê curto (corrida 828: 239 ->
    // 270 mm numa ré certa, a conta dava "não andou" e o robô dava ré contra a
    // parede sem parar). Longe, só a parede chegando mais perto prova a ré
    // que não andou (corrida 827: 237 -> 200 mm).
    if (frenteAntes > 0 && !hw_.abortado())
    {
        esperar(ESPERA_SENSORES_MS);
        const uint16_t frenteDepois = hw_.ler().distancia_mm[1];
        if (frenteDepois > 0 && frenteAntes <= FRENTE_CONFERE_RE_MM)
            posicao = longitudinal - ((float)frenteDepois - frenteAntes);
        else if (frenteDepois > 0 && frenteDepois + RE_NAO_ANDOU_MM < frenteAntes)
            posicao = longitudinal;
    }
    ok = posicao < -CELULA_MM / 2;
    // Chegou mesmo? As paredes dos lados têm de bater com as que o mapa já tem
    // da célula de trás (pedido da equipe, corrida 835: parou na pilastra com
    // ~120 mm, contou (3,0) e a esquerda lia 47 mm, a parede de (3,1); em (3,0)
    // a esquerda é livre). Não bateu: continua na de partida, e o próximo passo
    // termina a ré de onde parou.
    if (ok && celulaConhecida_ && !hw_.abortado())
    {
        // Não bateu: os encoders contaram a mais (roda patinando). Recua aos
        // poucos até os lados baterem; aí está na célula de trás, ~no centro.
        bool bate = ladosBatemComOMapa(atual, oposta(atual));
        uint8_t ajustes = 0;
        for (; !bate && ajustes < RE_AJUSTE_PASSOS && !hw_.abortado(); ajustes++)
        {
            if (!andarMm(-RE_AJUSTE_MM, eixo, controle_.lateralMm(), false, false))
                break; // encostou: para (pararReAoTravar)
            bate = ladosBatemComOMapa(atual, oposta(atual));
        }
        if (bate && ajustes > 0)
        {
            // Os lados acabaram de bater: o sensor dos lados (à frente do
            // centro) acabou de entrar na célula. O centro dela está a meia
            // célula menos esse adiantamento.
            andarMm(-(CELULA_MM / 2 - SENSOR_LADO_ADIANTE_MM), eixo, controle_.lateralMm(), false, false);
            posicao = -CELULA_MM;
        }
        else if (!bate)
        {
            ok = false;
            posicao = fmaxf(posicao, -CELULA_MM / 2 + 1); // segue na de partida
        }
    }
    definirDesvio(atual, posicao + (ok ? CELULA_MM : 0), controle_.lateralMm());
    return ok;
}

// Parede que o mapa já sabe: 1 parede, 0 aberta, -1 ainda não lida.
int8_t RoboFisico::paredeConhecida(int16_t x, int16_t y, Direcao d) const
{
    if (x < 0 || y < 0)
        return -1;
    int16_t k = indiceParede((uint8_t)x, (uint8_t)y, d);
    if (k < 0)
        return 1; // borda de baixo ou da esquerda
    if (vistaParede_[k] == ATRAVESSADA)
        return 0;
    if (vistaParede_[k] == NUNCA_LIDA)
        return -1;
    return saldoParede_[k] > 0 ? 1 : 0;
}

// Virado para "frente", na célula vizinha em "rumo" da última lida: os
// sensores dos lados veem o que o mapa sabe dela? Lado ainda não lido não conta.
bool RoboFisico::ladosBatemComOMapa(Direcao frente, Direcao rumo)
{
    const int16_t x = (int16_t)celulaX_ + deslocamentoX(rumo), y = (int16_t)celulaY_ + deslocamentoY(rumo);
    esperar(ESPERA_SENSORES_MS);
    const EntradaMovimento e = hw_.ler();
    ultimaEntrada_ = e;
    const Direcao lados[2] = {girarEsquerda(frente), girarDireita(frente)};
    const uint8_t sensor[2] = {0, 2};
    for (uint8_t i = 0; i < 2; i++)
    {
        int8_t conhecida = paredeConhecida(x, y, lados[i]);
        if (conhecida >= 0 && (e.parede[sensor[i]] ? 1 : 0) != conhecida)
            return false;
    }
    return true;
}

// Centraliza ao longo do rumo pela parede da frente, se ela estiver na célula.
void RoboFisico::centrarPelaFrente()
{
    const Direcao atual = direcao();
    esperar(ESPERA_SENSORES_MS);
    float medida = 0;
    if (medirLongitudinal(hw_.ler(), controle_.parametros(), medida) &&
        fabsf(medida) > CENTRALIZAR_ANTES_DO_GIRO_MM && fabsf(medida) <= controle_.parametros().lateralMaximoMm)
    {
        andarMm(-medida, anguloDe(atual, inicial_), 0, false, false);
        somarDesvio(atual, percorridoTotal_);
    }
}

// Meia-volta girando no beco (pedido da equipe, 29/11/2026; MicromouseOnline,
// "correct for errors in a cul-de-sac"): reto e no centro pela parede da
// frente, 90° à esquerda (fica de frente para a parede do lado e se centraliza
// por ela: é o desvio lateral do beco), mais 90°. Cada giro que trava (canto
// enganchado, corrida 846) volta ao rumo de antes, recentraliza e tenta de
// novo, até MEIA_VOLTA_TENTATIVAS. Não deu: volta ao rumo de partida e devolve
// false (quem chama vai de ré).
bool RoboFisico::meiaVoltaNoBeco()
{
    // O fundo do beco é a melhor referência do labirinto: esquadreja por ele e
    // zera o rumo dos encoders antes da meia-volta (MicromouseOnline).
    esperar(ESPERA_SENSORES_MS);
    const EntradaMovimento e0 = hw_.ler();
    if (e0.parede[1] && e0.distancia_mm[1] > 0 && e0.distancia_mm[1] < ALINHAR_FRENTE_MAX_MM && !hw_.abortado())
        alinharPelaFrente();
    const float eixo0 = anguloDe(direcao(), inicial_);
    for (uint8_t metade = 1; metade <= 2; metade++)
    {
        const float de = normalizarGraus(eixo0 + 90 * (metade - 1)), para = normalizarGraus(eixo0 + 90 * metade);
        bool girou = false;
        for (uint8_t t = 0; t < MEIA_VOLTA_TENTATIVAS && !girou && !hw_.abortado(); t++)
        {
            if (fabsf(normalizarGraus(controle_.rumo() - de)) > controle_.parametros().toleranciaGiroGraus)
            {
                controle_.girar(de);
                executar();
            }
            centrarPelaFrente();
            controle_.girar(para);
            girou = executar();
            if (!girou)
                recuperacoes_++;
        }
        if (!girou)
        {
            controle_.girar(eixo0);
            executar();
            return false;
        }
    }
    // De frente para a saída, a frente tem de ver longe (o corredor de volta):
    // acerta o rumo pelo meio da faixa em que ela vê longe (pedido da equipe,
    // corrida 847: saiu 13° torta e bateu na parede da célula seguinte).
    // O 180° pelos encoders pode ter ficado no meio: o segundo giro patinou e o
    // robô ainda olha para a parede do lado (corrida 168: frente 52 mm,
    // "virado para o Sul" e de verdade para o Oeste). Sem ver a saída, continua
    // girando para o mesmo lado até ela aparecer.
    esperar(ESPERA_SENSORES_MS);
    const uint16_t f = hw_.ler().distancia_mm[1];
    if (f > 0 && f < FRENTE_LONGE_MM && procurarSaidaGirando(normalizarGraus(eixo0 + 180)))
        return true;
    alinharPelaSaida(-ALINHAR_SAIDA_MAX_GRAUS, ALINHAR_SAIDA_MAX_GRAUS, FRENTE_LONGE_MM);
    return true;
}

// Gira à esquerda em passos de ALINHAR_SAIDA_PASSO_GRAUS, até
// PROCURAR_SAIDA_MAX_GRAUS, lendo a frente; no meio da faixa em que ela vê
// longe está a saída: para lá e zera o rumo no cardeal "alvo". Sem faixa,
// devolve false e não mexe no rumo.
bool RoboFisico::procurarSaidaGirando(float alvo)
{
    const float base = controle_.rumo();
    const uint8_t passos = (uint8_t)(PROCURAR_SAIDA_MAX_GRAUS / ALINHAR_SAIDA_PASSO_GRAUS);
    int8_t inicio = -1, fim = -1;
    for (uint8_t k = 1; k <= passos && !hw_.abortado(); k++)
    {
        controle_.girar(normalizarGraus(base + k * ALINHAR_SAIDA_PASSO_GRAUS));
        executar();
        esperar(ESPERA_SENSORES_MS);
        const uint16_t f = hw_.ler().distancia_mm[1];
        const bool longe = f == 0 || f >= FRENTE_LONGE_MM;
        if (longe)
        {
            if (inicio < 0)
                inicio = (int8_t)k;
            fim = (int8_t)k;
        }
        else if (inicio >= 0)
            break; // a faixa acabou
    }
    if (inicio < 0 || hw_.abortado())
        return false;
    controle_.girar(normalizarGraus(base + (inicio + fim) / 2.0f * ALINHAR_SAIDA_PASSO_GRAUS));
    if (!executar())
        return false;
    ultimaEntrada_ = hw_.ler();
    controle_.reiniciar(ultimaEntrada_, alvo);
    rumosCorrigidos_++;
    return true;
}

// Varre de -ALINHAR_SAIDA_MAX_GRAUS a +ALINHAR_SAIDA_MAX_GRAUS em passos de
// ALINHAR_SAIDA_PASSO_GRAUS lendo a frente. Apontando para o corredor ela vê
// longe; passando de ~12° o feixe pega a parede do lado e a leitura cai. O
// meio da faixa "longe" é o eixo do corredor: gira até ele e zera o rumo lá.
// Sem faixa (nada longe), volta ao rumo de antes e não mexe.
bool RoboFisico::alinharPelaSaida(float deGraus, float ateGraus, uint16_t limiarMm)
{
    const float base = anguloDe(direcao(), inicial_);
    const uint8_t passos = (uint8_t)((ateGraus - deGraus) / ALINHAR_SAIDA_PASSO_GRAUS) + 1;
    int8_t inicio = -1, melhorInicio = -1, melhorTamanho = 0;
    for (uint8_t k = 0; k < passos && !hw_.abortado(); k++)
    {
        controle_.girar(normalizarGraus(base + deGraus + k * ALINHAR_SAIDA_PASSO_GRAUS));
        executar();
        esperar(ESPERA_SENSORES_MS);
        const uint16_t f = hw_.ler().distancia_mm[1];
        const bool longe = f == 0 || f >= limiarMm;
        if (longe && inicio < 0)
            inicio = (int8_t)k;
        if ((!longe || k == passos - 1) && inicio >= 0)
        {
            const int8_t fim = longe ? (int8_t)k : (int8_t)(k - 1);
            if (fim - inicio + 1 > melhorTamanho)
            {
                melhorTamanho = (int8_t)(fim - inicio + 1);
                melhorInicio = inicio;
            }
            inicio = -1;
        }
    }
    if (melhorTamanho == 0 || hw_.abortado())
    {
        controle_.girar(base);
        executar();
        return false;
    }
    const float meio = deGraus + (melhorInicio + (melhorTamanho - 1) / 2.0f) * ALINHAR_SAIDA_PASSO_GRAUS;
    controle_.girar(normalizarGraus(base + meio));
    if (!executar())
        return false;
    ultimaEntrada_ = hw_.ler();
    controle_.reiniciar(ultimaEntrada_, base);
    rumosCorrigidos_++;
    return true;
}

// Recuperação: o robô parou "na célula de partida", mas a frente vê parede
// na distância do centro numa direção que o mapa diz livre ali. Na célula de
// partida não pode haver essa parede: ele já está no centro da seguinte (e os
// lados, onde o mapa sabe, batem com ela).
// As leituras de agora não batem com a célula de partida (celulaX_/Y_) em
// nenhum dos 4 rumos: o robô não está mais nela.
bool RoboFisico::foraDaPartida(const EntradaMovimento &e) const
{
    int8_t lido[3];
    lerLados(e, lido);
    static const Direcao RUMOS[4] = {NORTE, LESTE, SUL, OESTE};
    for (uint8_t r = 0; r < 4; r++)
    {
        const Direcao lados[3] = {girarEsquerda(RUMOS[r]), RUMOS[r], girarDireita(RUMOS[r])};
        bool erro = false;
        for (uint8_t i = 0; i < 3 && !erro; i++)
        {
            const int8_t k = paredeConhecida(celulaX_, celulaY_, lados[i]);
            erro = lido[i] >= 0 && k >= 0 && k != lido[i];
        }
        if (!erro)
            return false; // cabe na partida virado para RUMOS[r]
    }
    return true;
}

bool RoboFisico::jaNaSeguinte(Direcao d)
{
    if (!celulaConhecida_ || paredeConhecida(celulaX_, celulaY_, d) != 0)
        return false;
    esperar(ESPERA_SENSORES_MS);
    const EntradaMovimento e = hw_.ler();
    ultimaEntrada_ = e;
    const uint16_t ref = controle_.parametros().frontalCentroMm;
    const uint16_t f = e.distancia_mm[1];
    if (!ref || !e.parede[1] || f == 0 || abs((int)f - (int)ref) > JA_NA_SEGUINTE_TOLERANCIA_MM)
        return false;
    // Precisa de prova: um lado da seguinte que o mapa já sabe, ou as leituras
    // não caberem na célula de partida em nenhum dos 4 rumos. Só "nada
    // contradiz a seguinte" não basta: preso torto na de partida, olhando para
    // uma parede dela, também daria isso. Mas exigir só o lado conhecido
    // deixou o robô no beco (1,2) com o mapa em (2,2), batendo na parede por
    // minutos (corrida das 19:04, 30/11/2026): (1,2) era desconhecida, e as 3
    // paredes que ele via não cabiam em (2,2), que só tinha 2.
    const int16_t x = (int16_t)celulaX_ + deslocamentoX(d), y = (int16_t)celulaY_ + deslocamentoY(d);
    const bool provaNaSeguinte = paredeConhecida(x, y, girarEsquerda(d)) >= 0 || paredeConhecida(x, y, girarDireita(d)) >= 0;
    if (!provaNaSeguinte && !foraDaPartida(e))
        return false;
    return ladosBatemComOMapa(d, d);
}

// Recuperação: o mapa não tem parede na direção d, mas a frente vê algo perto:
// o robô está torto em relação à passagem (pilastra na frente). Acerta pelo
// meio da faixa em que a frente vê livre.
void RoboFisico::procurarPassagem(Direcao d)
{
    if (!celulaConhecida_ || paredeConhecida(celulaX_, celulaY_, d) == 1)
        return;
    esperar(ESPERA_SENSORES_MS);
    const uint16_t f = hw_.ler().distancia_mm[1];
    if (f > 0 && f < FRENTE_LIVRE_GIRO_MM)
        alinharPelaSaida(-PROCURAR_PASSAGEM_GRAUS, PROCURAR_PASSAGEM_GRAUS, FRENTE_LIVRE_GIRO_MM);
}

// Endireita no eixo cardeal pelos encoders (calibrados por sentido): um giro
// curto, sem manobra. Antes de cada giro de 90° com alinharAntesDoGiro. Só
// isso: o deslocamento lateral e as sondagens de ±10° no corredor estreito
// desorientavam o robô (corrida 831: rumo 100 -> 54 -> 109 depois da ré).
void RoboFisico::endireitar()
{
    const float eixo = anguloDe(direcao(), inicial_);
    if (fabsf(normalizarGraus(controle_.rumo() - eixo)) > controle_.parametros().toleranciaGiroGraus)
        girarPara(eixo);
}

float RoboFisico::empurraoLateral(uint8_t bloqueiosSeguidos)
{
    float mm = EMPURRAO_LATERAL_MM * bloqueiosSeguidos;
    return mm < EMPURRAO_LATERAL_MAX_MM ? mm : EMPURRAO_LATERAL_MAX_MM;
}

const char *nomeTipoMovimento(TipoMovimento t)
{
    switch (t)
    {
    case MOVIMENTO_RETA: return "reta";
    case MOVIMENTO_GIRO_E_RETA: return "giro+reta";
    case MOVIMENTO_RE: return "re";
    }
    return "?";
}

// Vira para d e anda uma célula, compensando o quanto o robô já estava fora
// do centro: sem isso, um erro de milímetros por célula vira centímetros num
// corredor longo e o robô encosta na curva.
bool RoboFisico::mover(Direcao d)
{
    // Sem leituras a mais: cada ler() é um ciclo (no simulador, tempo que passa
    // e muda a corrida). Usa a última leitura dos laços de movimento.
    const EntradaMovimento e0 = ultimaEntrada_;
    const uint16_t recuperacoes0 = recuperacoes_;
    registro_ = {};
    registro_.numero = ++passosFeitos_;
    registro_.tipo = MOVIMENTO_RETA;
    registro_.pedido = d;
    registro_.rumoAntes = controle_.rumo();
    bool ok = executarPasso(d);
    if (ok && celulaConhecida_)
    {
        int16_t k = indiceParede(celulaX_, celulaY_, d);
        if (k >= 0)
            vistaParede_[k] = ATRAVESSADA;
    }
    if (ok)
        celulaConhecida_ = false; // outra célula: o próximo sentir() diz qual
    // Passo com problema: o próximo sentir() confere a pose pelas paredes.
    if (recuperacoes_ != recuperacoes0 || registro_.conferencia == 'n' || registro_.conferencia == 'd' ||
        (!ok && (ultimo_ == MOV_BLOQUEADO || ultimo_ == MOV_TEMPO_ESGOTADO)))
        duvida_ = true;
    registro_.ok = ok;
    const EntradaMovimento e1 = ultimaEntrada_;
    registro_.resultado = ultimo_;
    registro_.rumoDepois = controle_.rumo();
    registro_.pulsosE = e1.encoderEsquerdo - e0.encoderEsquerdo;
    registro_.pulsosD = e1.encoderDireito - e0.encoderDireito;
    registro_.recuperacoes = recuperacoes_ - recuperacoes0;
    for (uint8_t i = 0; i < 3; i++)
        registro_.distanciasFim[i] = e1.distancia_mm[i];
    registro_.duracaoMs = e1.agora_ms - e0.agora_ms;
    return registro_.ok;
}

bool RoboFisico::executarPasso(Direcao d)
{
    if (hw_.abortado())
        return false;
    // Meia-volta vira ré: o robô não cabe girando numa célula de corredor (130 x
    // 145 mm girando ocupa ~195 mm; o vão é 168): no beco (3,2) entalou
    // atravessado (25/11/2026) e, com dois giros de 90°, batia (corrida 826).
    // Volta de ré pelo caminho que acabou de fazer até uma célula com abertura
    // do lado, onde o giro de 90° cabe. Não depende dos sensores dos lados: uma
    // leitura falha (353 mm num corredor, em (3,1)) fazia o robô tentar girar.
    bool meiaVoltaFeita = false;
    if (d == oposta(direcao()))
    {
        // Com meiaVoltaGirando (robô de verdade, depois da calibração no chão do
        // labirinto): gira 180° no beco, com persistência (meiaVoltaNoBeco);
        // não deu, vai de ré. Girou: o passo segue reto para a saída.
        if (!controle_.parametros().meiaVoltaGirando || !meiaVoltaNoBeco())
        {
            registro_.tipo = MOVIMENTO_RE;
            return recuarCelula(direcao());
        }
        registro_.tipo = MOVIMENTO_GIRO_E_RETA;
        meiaVoltaFeita = true;
    }
    float rumo = anguloDe(d, inicial_);
    // Gira sempre que o erro passar da tolerância: o alvo é absoluto, então
    // também corrige o desvio que sobrou do movimento anterior.
    float erroRumo = fabsf(normalizarGraus(rumo - controle_.rumo()));
    bool gira = erroRumo > controle_.parametros().toleranciaGiroGraus;
    if (gira)
        registro_.tipo = MOVIMENTO_GIRO_E_RETA;
    // Ajuste de poucos graus (sem BNO085 acontece quase toda célula) não muda
    // o que a frente vê; só um giro de verdade troca a parede da frente.
    bool trocaFrente = erroRumo > TROCA_FRENTE_GRAUS;
    // Antes de girar, volta ao centro da célula: o robô tem ~2 cm de folga de
    // cada lado e, parado além do centro, o canto pega a parede no giro
    // (labirinto, 23/11/2026: parou 15 mm além e travou no meio da meia-volta).
    // Na bifurcação, antes do giro de 90°: reto pelo encoder (o centro ao
    // longo do corredor é o bloco logo abaixo, pela parede da frente), para o
    // giro no lugar (o calibrado) não raspar (corridas 829 a 831).
    if (trocaFrente && controle_.parametros().alinharAntesDoGiro && !hw_.abortado())
    {
        endireitar();
        // Parede atrás (borda ou vista) e frente livre: avança um pouco antes
        // de girar, senão a traseira varre o canto de trás e engancha na
        // pilastra (corrida 830, (3,0) depois da ré: 7,8 s raspando contra 1 s
        // na bancada). Depois do giro o centralizar acerta o lado.
        const Direcao agora = direcao();
        const int16_t kTras = celulaConhecida_ ? indiceParede(celulaX_, celulaY_, oposta(agora)) : 0;
        const bool trasFechada = celulaConhecida_ && (kTras < 0 || saldoParede_[kTras] > 0);
        const uint16_t frente = ultimaEntrada_.distancia_mm[1];
        if (trasFechada && (frente == 0 || frente > FRENTE_LIVRE_AVANCO_GIRO_MM) && !hw_.abortado())
        {
            andarMm(AVANCO_ANTES_DO_GIRO_MM, anguloDe(agora, inicial_), 0, false, false);
            somarDesvio(agora, percorridoTotal_);
        }
    }
    Direcao atual = direcao();
    float alem = desvioAo(atual);
    // Distâncias antes do giro (parado desde o sentir: leituras assentadas):
    // depois dele, outros sensores olham para essas mesmas paredes e confirmam
    // (ou corrigem) o rumo.
    uint16_t antes[3];
    EntradaMovimento e0 = hw_.ler();
    ultimaEntrada_ = e0;
    for (uint8_t i = 0; i < 3; i++)
        antes[i] = e0.distancia_mm[i];
    if (gira && fabsf(alem) > CENTRALIZAR_ANTES_DO_GIRO_MM)
    {
        // Ajuste pela conta dos encoders só pequeno: grande demais para caber
        // na célula é conta errada (corrida 832: avançou 59 mm para a passagem
        // e o giro raspou nas pilastras). A parede da frente, abaixo, confere.
        if (!controle_.parametros().alinharAntesDoGiro || fabsf(alem) <= AJUSTE_ODOMETRIA_MAX_MM)
        {
            andarMm(-alem, anguloDe(atual, inicial_));
            somarDesvio(atual, percorridoTotal_);
        }
        // Com parede na frente, confere pela leitura nova e completa: a ré
        // curta para antes do pedido (em (2,3), 20 mm além do centro, voltou
        // só 7 e o robô saiu do giro batendo na coluna; labirinto novo, 24/11/2026).
        const uint16_t refFrente = controle_.parametros().frontalCentroMm;
        for (uint8_t k = 0; k < 2 && refFrente && !hw_.abortado(); k++)
        {
            esperar(ESPERA_SENSORES_MS);
            EntradaMovimento e = hw_.ler();
            ultimaEntrada_ = e;
            float medida = 0;
            // Também pela parede n células adiante: passou 43 mm do centro de
            // (2,0) sem parede na célula, a odometria grande não valia e o giro
            // pegou a pilastra (corrida das 19:24, 30/11/2026).
            if (!longitudinalPelaFrente(e, medida))
                break;
            definirDesvio(atual, medida, desvioAo(girarDireita(atual)));
            if (fabsf(medida) <= CENTRALIZAR_ANTES_DO_GIRO_MM)
                break;
            andarMm(-medida, anguloDe(atual, inicial_));
            somarDesvio(atual, percorridoTotal_);
        }
        EntradaMovimento e = hw_.ler();
        ultimaEntrada_ = e;
        for (uint8_t i = 0; i < 3; i++)
            antes[i] = e.distancia_mm[i];
    }
    // Bifurcação ou canto com parede na frente, antes do giro de 90°: centraliza
    // de lado pela parede que houver (limite fino). Nos giros que ainda
    // prendiam (9 de 101 desde as 18:45, 30/11/2026; 7 deles virando para o lado
    // aberto, como (2,2) para o Oeste), o robô chegava 5-20 mm deslocado para
    // a abertura, perto das pilastras dela; os limpos chegavam centrados.
    if (gira && trocaFrente && erroRumo < 150 && controle_.parametros().alinharAntesDoGiro && !hw_.abortado())
    {
        // Só com a frente na distância do centro (robô reto diante dela): torto,
        // a parede aparece mais longe e o desvio de lado lido engana.
        const EntradaMovimento &ec = ultimaEntrada_; // sem ciclo a mais
        const uint16_t refF = controle_.parametros().frontalCentroMm;
        if (refF && ec.parede[1] && ec.distancia_mm[1] > 0 &&
            abs((int)ec.distancia_mm[1] - (int)refF) <= FRENTE_RETA_TOLERANCIA_MM)
            centralizarPelosSensores(CENTRALIZAR_FINO_MM);
    }
    // Depois chega um pouco mais perto da parede da frente (a traseira sai de
    // perto das pilastras de trás).
    if (gira && trocaFrente && erroRumo < 150 && controle_.parametros().alinharAntesDoGiro && aproximarDaFrente())
    {
        EntradaMovimento e = hw_.ler();
        ultimaEntrada_ = e;
        for (uint8_t i = 0; i < 3; i++)
            antes[i] = e.distancia_mm[i];
    }
    const float sentidoGiro = normalizarGraus(rumo - controle_.rumo()) >= 0 ? 1.0f : -1.0f;
    uint16_t recuperacoesAntes = recuperacoes_;
    if (gira && !girarPara(rumo))
    {
        // Desistiu do giro: os encoders podem dizer que virou sem ter virado
        // (corrida 819, 29/11/2026: 14 s em (3,0) e a parede do Leste entrou
        // como Norte). As paredes dizem para onde ele olha, ou o rumo fica em dúvida.
        if (trocaFrente && !hw_.abortado())
            confirmarGiro(antes, atual, d, rumo);
        return false;
    }
    // Confere o giro que precisou de manobra (entalou) e, sem BNO085, todo
    // giro: a roda patina sem travar e os encoders contam 90° com o robô
    // olhando quase para o mesmo lado. Com BNO085 e giro limpo, não espera os
    // sensores. Não confirmado: não anda (corrida 819, 29/11/2026: andava
    // "para o Norte" olhando para o Leste).
    if (trocaFrente && (recuperacoes_ > recuperacoesAntes || !ultimaEntrada_.yawOk) &&
        !confirmarGiro(antes, atual, d, rumo))
        return false;
    // Depois de um giro de verdade, recoloca no centro pelos sensores antes de
    // seguir: um desvio que vinha ao longo do corredor vira lateral depois do
    // giro (labirinto novo, 25/11/2026: em (3,0), 43 mm, preso no pilar).
    // Só com sinal de desvio grande pela odometria: as leituras extras custam
    // tempo e, num giro normal, não mudam nada.
    // Girou para um lado que o mapa diz livre: a frente tem de ver livre. Vendo
    // parede na cara, o giro não completou (enganchou, patinou): acerta pelo
    // meio da faixa em que a frente vê livre, como na saída do beco (pedido
    // da equipe, 30/11/2026).
    if (trocaFrente && controle_.parametros().alinharAntesDoGiro && !hw_.abortado())
    {
        esperar(ESPERA_SENSORES_MS);
        const uint16_t f = hw_.ler().distancia_mm[1];
        if (f > 0 && f < FRENTE_LIVRE_GIRO_MM)
        {
            // O giro que falha fica curto (patina, engancha): procura mais no
            // sentido do giro e só um pouco no contrário. Simétrica, a ±45°,
            // girava para o lado errado e enganchava (30/11/2026, (1,3)).
            if (sentidoGiro > 0)
                alinharPelaSaida(-ALINHAR_GIRO_CONTRA_GRAUS, ALINHAR_GIRO_MAX_GRAUS, FRENTE_LIVRE_GIRO_MM);
            else
                alinharPelaSaida(-ALINHAR_GIRO_MAX_GRAUS, ALINHAR_GIRO_CONTRA_GRAUS, FRENTE_LIVRE_GIRO_MM);
        }
    }
    if (trocaFrente && fabsf(desvioAo(girarDireita(d))) > SUSPEITA_LATERAL_MM)
        centralizarPelosSensores();
    // A parede da frente (a do fim da célula seguinte, ou mais adiante) dá a
    // posição de partida: a reta pede só o que falta e a chegada por ela é
    // célula andada. Pedido da equipe (corrida das 20:15, 30/11/2026): depois
    // da meia-volta no beco (1,2) o robô estava ~60 mm à frente do centro sem a
    // odometria saber; parou certo pela parede de (2,2) com ~120 mm andados e
    // isso contou como bloqueio. Só sem giro de 90° neste passo (logo depois
    // de um, o robô pode estar torto e a leitura engana); depois da meia-volta
    // no beco, espera a leitura assentar.
    if (controle_.parametros().alinharAntesDoGiro && !trocaFrente && !hw_.abortado())
    {
        if (meiaVoltaFeita)
            esperar(ESPERA_SENSORES_MS);
        EntradaMovimento ef = hw_.ler();
        ultimaEntrada_ = ef;
        float pelaParede = 0;
        if (longitudinalPelaFrente(ef, pelaParede))
            definirDesvio(d, pelaParede, desvioAo(girarDireita(d)));
    }
    float longitudinal = desvioAo(d);
    // Sem trocar de direção, o robô está parado desde o sentir(): a parede do
    // fundo pode corrigir a distância. Depois de um giro de verdade a mediana
    // do VL53L0X ainda mostra a direção antiga. (Labirinto, 24/11/2026: um
    // ajuste de 2,5° em (3,1) desligava a correção e o robô passava do ponto.)
    // Passagem que o robô já atravessou (entrou por ela): não tem parede.
    int16_t kPassagem = celulaConhecida_ ? indiceParede(celulaX_, celulaY_, d) : -1;
    const bool passagemLivre = kPassagem >= 0 && vistaParede_[kPassagem] == ATRAVESSADA;
    bool ok = andarMm(CELULA_MM - longitudinal, rumo, desvioAo(girarDireita(d)), !trocaFrente, true, passagemLivre);
    // Não saiu do lugar: recupera e tenta de novo.
    bool jaChegou = false;
    if (!ok && !hw_.abortado() && (ultimo_ == MOV_BLOQUEADO || ultimo_ == MOV_TEMPO_ESGOTADO))
    {
        if (controle_.parametros().alinharAntesDoGiro)
        {
            // Robô de verdade (pedido da equipe, 30/11/2026): o andarMm já
            // voltou ao centro da célula de partida. Até RECUPERACAO_TENTATIVAS:
            // confere pelos sensores se na verdade já está na seguinte (as
            // manobras o levaram até lá sem contar: corridas 174 e 176, em
            // (2,1)); senão endireita, procura o meio da passagem pela frente e
            // tenta de novo. Antes era uma tentativa só, e a varredura e o
            // deslocamento lateral o faziam rodar batendo na pilastra (855).
            for (uint8_t t = 0; t < RECUPERACAO_TENTATIVAS && !ok && !hw_.abortado(); t++)
            {
                recuperacoes_++;
                if (jaNaSeguinte(d))
                {
                    ok = jaChegou = true;
                    break;
                }
                endireitar();
                // Bateu: realinha na célula de partida pelas paredes (lado e
                // fundo, com limite fino) antes de tentar de novo. Sem isso
                // voltava sempre para a mesma linha torta e batia na mesma
                // pilastra: em (1,1) para o Oeste, 15 mm para o Norte, 9
                // recuperações em 32 s (corrida das 20:31, 30/11/2026).
                centralizarPelosSensores(CENTRALIZAR_FINO_MM);
                procurarPassagem(d);
                // A parede da frente dá a posição de partida também aqui (parado,
                // reto e centralizado). Sem isso, em (1,0) para o Norte, o robô
                // chegava ao centro de (1,1) pela parede com ~120 de 180 mm
                // "andados", contava bloqueio e voltava, 7 vezes (corrida das
                // 21:46, 30/11/2026).
                esperar(ESPERA_SENSORES_MS);
                {
                    const EntradaMovimento ef = hw_.ler();
                    ultimaEntrada_ = ef;
                    float pelaParede = 0;
                    if (longitudinalPelaFrente(ef, pelaParede))
                        definirDesvio(d, pelaParede, desvioAo(girarDireita(d)));
                }
                longitudinal = desvioAo(d);
                ok = andarMm(CELULA_MM - longitudinal, rumo, desvioAo(girarDireita(d)), false, true, passagemLivre);
                if (!ok && ultimo_ != MOV_BLOQUEADO && ultimo_ != MOV_TEMPO_ESGOTADO)
                    break;
            }
        }
        else
        {
            // Parede perto na frente: alinha por ela antes (corrige o rumo).
            uint16_t frente = ultimaEntrada_.distancia_mm[1];
            if (frente > 0 && frente < ALINHAR_FRENTE_MAX_MM)
                alinharPelaFrente();
            centralizarPelosSensores();
            longitudinal = desvioAo(d);
            ok = andarMm(CELULA_MM - longitudinal, rumo, desvioAo(girarDireita(d)), false);
        }
    }
    // Parou pela parede da frente: está no centro, dentro da tolerância.
    float novoLongitudinal = jaChegou ? 0 : ok && controle_.paradaPelaFrente()
                                 ? 0
                                 : longitudinal + percorridoTotal_ - (ok ? CELULA_MM : 0);
    // Falhou (bloqueado, tempo esgotado) mas já passou da metade da célula: o
    // robô está na seguinte. Sem isso o mapa ficava na de antes e o sentir()
    // gravava nela as paredes da seguinte (labirinto novo, 25/11/2026: ia e
    // voltava entre (3,0) e (3,1) com a telemetria parada em (3,1)).
    if (!ok && novoLongitudinal > CELULA_MM / 2)
    {
        ok = true;
        novoLongitudinal -= CELULA_MM;
    }
    // Sem conferir a chegada pelos lados aqui: andando para a frente o erro
    // pode ser passar do ponto, e a conferência só sabia "falta, anda mais":
    // a cada tentativa o robô avançava uma célula sem contar (corrida 848).
    // A ré confere (recuarCelula): lá o erro é sempre ficar curto.
    definirDesvio(d, novoLongitudinal, controle_.lateralMm());
    // Bloqueou andando (raspou numa coluna): na próxima tentativa o desvio
    // lateral conhecido conta EMPURRAO_LATERAL_MM a mais, e a correção de
    // trajetória vira mais para o lado oposto (labirinto novo, 24/11/2026: em
    // (1,1), 16 mm à esquerda, o robô batia na coluna da esquerda ao subir).
    // O lado vem dos sensores no instante da batida: o mais perto que o normal
    // (referência do centro) é o da pilastra; sem leitura que decida, o desvio
    // conhecido. Antes era só o desvio pelos encoders, que errava o lado e o
    // robô batia na mesma pilastra várias vezes (labirinto novo, 24/11/2026:
    // 43 s indo e voltando em (1,1)).
    float lateral = desvioAo(girarDireita(d));
    // Enganchado na parede: cada bloqueio seguido desvia mais para o lado
    // contrário (pedido da equipe, 28/11/2026: batia sempre na direita com o
    // mesmo desvio de 15 mm e não soltava).
    if (ok)
        bloqueiosSeguidos_ = 0;
    else if (ultimo_ == MOV_BLOQUEADO && bloqueiosSeguidos_ < 255)
        bloqueiosSeguidos_++;
    const float empurrao = empurraoLateral(bloqueiosSeguidos_);
    if (!ok && ultimo_ == MOV_BLOQUEADO)
    {
        ParametrosMovimento &p = controle_.parametros();
        float pertoE = ladosNaBatida_[0] > 0 && p.esquerdaCentroMm ? (float)p.esquerdaCentroMm - ladosNaBatida_[0] : 0;
        float pertoD = ladosNaBatida_[1] > 0 && p.direitaCentroMm ? (float)p.direitaCentroMm - ladosNaBatida_[1] : 0;
        if (pertoE > pertoD + 5)
            somarDesvio(girarEsquerda(d), empurrao); // encostado à esquerda: desvia para a direita
        else if (pertoD > pertoE + 5)
            somarDesvio(girarDireita(d), empurrao);
        else if (fabsf(lateral) > 3)
            somarDesvio(girarDireita(d), lateral > 0 ? empurrao : -empurrao);
    }
    return ok;
}

// Sem BNO085 o rumo vem dos encoders: se uma roda patina ou o robô entala no
// giro, a conta diz "virado para o Norte" e ele está torto (labirinto novo,
// 24/11/2026: em (1,1) a telemetria dizia reto e o robô olhava para a célula
// do lado). Antes do giro os sensores mediram as paredes em 3 direções;
// depois, os sensores que olham para essas direções devem ler o mesmo,
// descontada a posição de cada um no robô (referência do centro de cada
// sensor): esperado = antes - ref(sensor de antes) + ref(sensor de agora).
// Devolve false quando o robô não deve andar (não girou, ou abortado).
bool RoboFisico::confirmarGiro(const uint16_t antes[3], Direcao frenteAntes, Direcao frenteAgora, float rumo)
{
    ParametrosMovimento &p = controle_.parametros();
    const uint16_t ref[3] = {p.esquerdaCentroMm, p.frontalCentroMm, p.direitaCentroMm};
    if (!ref[0] || !ref[1] || !ref[2])
        return true; // sem calibração das paredes não há com o que comparar
    const Direcao olhavaPara[3] = {girarEsquerda(frenteAntes), frenteAntes, girarDireita(frenteAntes)};
    const Direcao olhaPara[3] = {girarEsquerda(frenteAgora), frenteAgora, girarDireita(frenteAgora)};
    // Duas hipóteses: girou (os sensores novos veem as paredes de antes) ou
    // não girou (cada sensor lê o mesmo que antes: a roda patinou e os
    // encoders contaram um giro que não houve, corrida 819, 29/11/2026).
    int32_t esperado[3] = {-1, -1, -1}, parado[3] = {-1, -1, -1};
    uint8_t n = 0, nParado = 0;
    for (uint8_t j = 0; j < 3; j++)
    {
        for (uint8_t i = 0; i < 3; i++)
            if (olhavaPara[i] == olhaPara[j] && antes[i] > 0 && antes[i] <= ALCANCE_CONFIRMACAO_MM)
            {
                esperado[j] = (int32_t)antes[i] - ref[i] + ref[j];
                n++;
            }
        // "Não girou" desfaz o giro: só paredes perto contam. Corredor aberto
        // lê parecido para qualquer lado (corrida 216, 30/11/2026, em (2,0): o
        // Oeste 374 e o Norte 364 "bateram", o giro de verdade foi desfeito e o
        // próximo virou mais 90°, para o Leste, e o robô voltou para (3,0)).
        if (antes[j] > 0 && antes[j] <= ALCANCE_NAO_GIROU_MM)
        {
            parado[j] = antes[j];
            nParado++;
        }
    }
    if (n == 0)
    {
        registro_.conferencia = '-'; // nenhuma parede de antes à vista
        return true;
    }
    // Erro médio (mm) entre o esperado e a leitura.
    auto erroDe = [](const EntradaMovimento &e, const int32_t esp[3], uint8_t k) {
        if (k == 0)
            return ERRO_MAXIMO_CONFIRMACAO_MM;
        float soma = 0;
        for (uint8_t j = 0; j < 3; j++)
            if (esp[j] >= 0)
                soma += fminf(fabsf((float)e.distancia_mm[j] - esp[j]), ERRO_MAXIMO_CONFIRMACAO_MM);
        return soma / k;
    };
    auto ler = [&]() {
        esperar(ESPERA_SENSORES_MS);
        ultimaEntrada_ = hw_.ler();
        return ultimaEntrada_;
    };
    // Uma leitura decide. Sem varredura em volta do rumo: com os giros
    // calibrados (~1°) e o robô fora do centro vendo pilastras, a busca do
    // melhor ângulo achava um falso, girava até ele e o tomava como o rumo
    // pedido (corrida 822, (3,0): 10° torto depois da ré, e se perdeu).
    EntradaMovimento e = ler();
    float girou = erroDe(e, esperado, n), naoGirou = erroDe(e, parado, nParado);
    // Sem "girou" claro, uma segunda leitura decide: logo depois de um giro que
    // se arrastou, a primeira ainda pega o robô acomodando (corrida das 22:00,
    // 30/11/2026, em (1,1): girou para o Oeste, a leitura F=78/D=55 "bateu" com
    // o Norte de antes, o giro foi desfeito; 0,2 s depois a frente lia 235).
    if (!(girou <= TOLERANCIA_CONFIRMACAO_MM * 1.5f && girou < naoGirou) && !hw_.abortado())
    {
        e = ler();
        girou = erroDe(e, esperado, n);
        naoGirou = erroDe(e, parado, nParado);
    }
    if (hw_.abortado())
        return false;
    // Num canto as duas podem bater (em (3,0) a parede Sul à direita antes e a
    // Leste à direita depois ficam à mesma distância): vale a que bate melhor.
    const float limite = TOLERANCIA_CONFIRMACAO_MM * 1.5f;
    if (girou <= limite && girou < naoGirou)
    {
        naoGirouSeguidos_ = 0;
        registro_.conferencia = 'g';
        return true;
    }
    // Não girou (a roda patinou): a crença volta para o rumo de antes; o
    // próximo passo gira de novo, já sabendo para onde o robô olha. Duas vezes
    // seguidas é a referência de antes que estava errada (robô já torto, fio
    // arrastando na parede): vale o encoder (corrida 842: 8 "não girou"
    // seguidos, girando e desfazendo sem sair do lugar).
    // Pelo menos 2 paredes perto batendo: com uma só, uma leitura ruim do
    // outro lado bastava (corrida das 19:34, 30/11/2026, em (2,0): a Sul a 59
    // e depois 76 "bateu", o giro real foi desfeito e o robô foi para (3,0)).
    if (naoGirou <= limite && nParado >= 2 && naoGirouSeguidos_ < NAO_GIROU_MAX)
    {
        registro_.conferencia = 'n';
        naoGirouSeguidos_++;
        controle_.reiniciar(e, anguloDe(frenteAntes, inicial_));
        rumosCorrigidos_++;
        return false;
    }
    naoGirouSeguidos_ = 0;
    // Nenhuma bate (robô fora do centro depois da manobra do canto, pilastras):
    // vale a conta dos encoders, calibrada por sentido. Antes ficava em dúvida
    // sem marcar parede até o próximo giro e, num beco sem giro, batia na
    // parede da frente até desistir (corrida 823, (3,2)).
    registro_.conferencia = 'd';
    return true;
}
