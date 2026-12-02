#include "console.h"

#include <Arduino.h>
#include <WiFi.h>

Console console;

namespace
{
WiFiServer servidor(23);
WiFiClient cliente;
bool rede = false;
// Comandos já recebidos pela rede, ainda não executados. Tudo o que chegou é
// lido de uma vez: o backend manda "4A" e fecha; respondendo ao '4' na
// conexão fechada, a escrita falhava e o 'A' que estava no buffer da conexão
// se perdia (30/11/2026, 23:10: a corrida pelo painel não começava).
char pendentes[32];
uint8_t nPendentes = 0, iPendente = 0;
} // namespace

void Console::iniciarRede()
{
    if (rede)
        return;
    servidor.begin();
    servidor.setNoDelay(true);
    rede = true;
}

void Console::atender()
{
    if (!rede || !servidor.hasClient())
        return;
    // Antes de trocar, lê o que a conexão atual mandou: o backend conecta,
    // manda o tamanho e 'A' e fecha; se outra conexão (o gravador do console)
    // chegava logo depois, a troca descartava os comandos e a corrida pelo
    // painel não começava (30/11/2026, 22:5x).
    if ((cliente && cliente.available()) || iPendente < nPendentes)
        return;
    if (cliente && cliente.connected())
        cliente.stop(); // uma pessoa por vez: a nova conexão ganha
    cliente = servidor.available();
    cliente.printf("Micromouse: console pelo Wi-Fi (%s)\r\n", WiFi.localIP().toString().c_str());
}

int Console::ler()
{
    if (Serial.available())
        return Serial.read();
    if (iPendente >= nPendentes && cliente && cliente.available())
    {
        nPendentes = (uint8_t)cliente.read((uint8_t *)pendentes, sizeof(pendentes));
        iPendente = 0;
        if (nPendentes > sizeof(pendentes))
            nPendentes = 0; // read() devolveu erro
    }
    if (iPendente < nPendentes)
        return pendentes[iPendente++];
    return -1;
}

size_t Console::write(uint8_t c) { return write(&c, 1); }

size_t Console::write(const uint8_t *buf, size_t n)
{
    Serial.write(buf, n);
    if (cliente && cliente.connected())
        cliente.write(buf, n);
    return n;
}
