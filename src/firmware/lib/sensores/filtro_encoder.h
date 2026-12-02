#pragma once

#include <stdint.h>
#include <stdlib.h>

// Descarta saltos impossíveis na contagem de um encoder (ruído elétrico): uma
// mudança maior do que a roda consegue girar no intervalo entre duas leituras
// não entra. Corrida de 28/11/2026: o direito pulou de +3900 para -1932 numa
// leitura (o log calculou -2 m/s) e o robô girou atrás de um rumo que não
// existia. A saída segue a contagem bruta menos os saltos descartados; contagem
// bruta zerada (Encoders::zerar) recomeça do zero.
class FiltroEncoder
{
public:
    // Acima disso por segundo é salto (a 100% no ar as rodas fazem ~4150).
    static const int32_t MAX_PULSOS_POR_S = 6000;
    static const int32_t FOLGA_PULSOS = 20;

    int32_t atualizar(int32_t bruto, uint32_t agoraMs)
    {
        if (!iniciado_ || bruto == 0)
        {
            iniciado_ = true;
            correcao_ = 0;
        }
        else
        {
            int32_t d = bruto - ultimoBruto_;
            int32_t limite = (int32_t)((int64_t)MAX_PULSOS_POR_S * (int32_t)(agoraMs - ultimoMs_) / 1000) + FOLGA_PULSOS;
            if (abs(d) > limite)
            {
                correcao_ -= d;
                saltos_++;
            }
        }
        ultimoBruto_ = bruto;
        ultimoMs_ = agoraMs;
        return bruto + correcao_;
    }

    uint32_t saltos() const { return saltos_; }

private:
    bool iniciado_ = false;
    int32_t ultimoBruto_ = 0;
    int32_t correcao_ = 0;
    uint32_t ultimoMs_ = 0;
    uint32_t saltos_ = 0;
};
