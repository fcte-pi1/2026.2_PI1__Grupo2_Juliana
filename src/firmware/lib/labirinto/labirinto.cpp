#include "labirinto.h"

#include <string.h>

// Um lado tem 4 células e o outro 4, 8 ou 12.
NUCLEO1 static bool tamanhoDoRoteiro(uint8_t largura, uint8_t altura)
{
    uint8_t menor = largura < altura ? largura : altura;
    uint8_t maior = largura < altura ? altura : largura;
    return menor == 4 && (maior == 4 || maior == 8 || maior == 12);
}

NUCLEO1 bool Labirinto::iniciar(uint8_t largura, uint8_t altura, Direcao orientacaoInicial)
{
    if (!tamanhoDoRoteiro(largura, altura))
        return false;
    if (orientacaoInicial != NORTE && orientacaoInicial != LESTE && orientacaoInicial != SUL &&
        orientacaoInicial != OESTE)
        return false;
    largura_ = largura;
    altura_ = altura;
    memset(visitada_, 0, sizeof(visitada_));
    esquecerParedesInternas();

    x_ = 0;
    y_ = 0;
    orientacaoInicial_ = orientacaoInicial;
    orientacao_ = orientacaoInicial;
    marcarVisitada(0, 0);
    objetivoX_ = largura_ - 1;
    objetivoY_ = altura_ - 1;
    return true;
}

// Virado para o Norte, a direita é o Leste (largura); virado para o Leste, a
// esquerda é o Norte (altura). Virado para a borda, "à frente" é ao longo do
// eixo do robô (as células ficam atrás dele). Ver labirinto.h.
NUCLEO1 bool Labirinto::iniciarNaLargada(LadoBorda borda, uint8_t celulasAFrente, uint8_t celulasAoLado)
{
    switch (borda)
    {
    case BORDA_ESQUERDA: return iniciar(celulasAoLado, celulasAFrente, NORTE);
    case BORDA_DIREITA: return iniciar(celulasAFrente, celulasAoLado, LESTE);
    case BORDA_FRENTE_DIREITA: return iniciar(celulasAoLado, celulasAFrente, SUL);
    case BORDA_FRENTE_ESQUERDA: return iniciar(celulasAFrente, celulasAoLado, OESTE);
    default: return false;
    }
}

// Borda à esquerda ou à frente e à direita: o lado é a largura e a frente, a
// altura; nas outras duas, ao contrário (ver iniciarNaLargada).
void Labirinto::celulasNaLargada(LadoBorda borda, uint8_t largura, uint8_t altura, uint8_t &celulasAFrente,
                                 uint8_t &celulasAoLado)
{
    const bool ladoEhLargura = borda == BORDA_ESQUERDA || borda == BORDA_FRENTE_DIREITA;
    celulasAFrente = ladoEhLargura ? altura : largura;
    celulasAoLado = ladoEhLargura ? largura : altura;
}

NUCLEO1 void Labirinto::marcarParede(uint8_t x, uint8_t y, Direcao d) { gravar(x, y, d, true); }

NUCLEO1 void Labirinto::esquecerParedesInternas()
{
    memset(paredes_, 0, sizeof(paredes_));
    for (uint8_t x = 0; x < largura_; x++)
    {
        gravarLado(x, 0, SUL, true);
        gravarLado(x, altura_ - 1, NORTE, true);
    }
    for (uint8_t y = 0; y < altura_; y++)
    {
        gravarLado(0, y, OESTE, true);
        gravarLado(largura_ - 1, y, LESTE, true);
    }
}

NUCLEO1 void Labirinto::marcarAberta(uint8_t x, uint8_t y, Direcao d) { gravar(x, y, d, false); }

NUCLEO1 bool Labirinto::temParede(uint8_t x, uint8_t y, Direcao d) const
{
    if (!dentro(x, y))
        return true;
    return (paredes_[x][y] & d) != 0;
}

NUCLEO1 bool Labirinto::conhecida(uint8_t x, uint8_t y, Direcao d) const
{
    if (!dentro(x, y))
        return true;
    return (paredes_[x][y] & (d << 4)) != 0;
}

NUCLEO1 uint8_t Labirinto::paredesDe(uint8_t x, uint8_t y) const
{
    if (!dentro(x, y))
        return 0;
    return paredes_[x][y] & 0x0F;
}

NUCLEO1 bool Labirinto::podeAvancar() const { return !temParede(x_, y_, orientacao_); }

// Sair do labirinto é fisicamente impossível: se acontecer, a pose já perdeu a
// sincronia com o robô, e quem chama precisa tratar.
NUCLEO1 bool Labirinto::avancar()
{
    int proximoX = x_ + deslocamentoX(orientacao_);
    int proximoY = y_ + deslocamentoY(orientacao_);
    if (!dentro(proximoX, proximoY))
        return false;
    x_ = proximoX;
    y_ = proximoY;
    marcarVisitada(x_, y_);
    return true;
}

NUCLEO1 void Labirinto::girar(Direcao nova) { orientacao_ = nova; }

NUCLEO1 bool Labirinto::reposicionar(uint8_t x, uint8_t y)
{
    if (!dentro(x, y))
        return false;
    x_ = x;
    y_ = y;
    marcarVisitada(x_, y_);
    return true;
}

NUCLEO1 void Labirinto::marcarVisitada(uint8_t x, uint8_t y)
{
    if (dentro(x, y))
        visitada_[x][y] = true;
}

NUCLEO1 bool Labirinto::visitada(uint8_t x, uint8_t y) const
{
    return dentro(x, y) && visitada_[x][y];
}

NUCLEO1 bool Labirinto::definirObjetivo(uint8_t x, uint8_t y)
{
    if (!dentro(x, y))
        return false;
    objetivoX_ = x;
    objetivoY_ = y;
    return true;
}

NUCLEO1 bool Labirinto::ehObjetivo(uint8_t x, uint8_t y) const
{
    return x == objetivoX_ && y == objetivoY_;
}

NUCLEO1 bool Labirinto::noObjetivo() const { return ehObjetivo(x_, y_); }

NUCLEO1 bool Labirinto::dentro(int x, int y) const
{
    return x >= 0 && x < largura_ && y >= 0 && y < altura_;
}

// Uma parede separa duas células: grava na célula e, do lado oposto, na vizinha.
// As bordas já nascem fechadas em iniciar() e não podem ser abertas.
NUCLEO1 void Labirinto::gravar(uint8_t x, uint8_t y, Direcao d, bool parede)
{
    int vizinhoX = x + deslocamentoX(d);
    int vizinhoY = y + deslocamentoY(d);
    if (!dentro(x, y) || !dentro(vizinhoX, vizinhoY))
        return;
    gravarLado(x, y, d, parede);
    gravarLado(vizinhoX, vizinhoY, oposta(d), parede);
}

NUCLEO1 void Labirinto::gravarLado(uint8_t x, uint8_t y, Direcao d, bool parede)
{
    uint8_t &celula = paredes_[x][y];
    celula |= (uint8_t)(d << 4);
    if (parede)
        celula |= d;
    else
        celula &= (uint8_t)~d;
}
