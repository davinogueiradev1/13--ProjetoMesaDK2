#include <Arduino.h>
#include <ArduinoJson.h>
#include <Adafruit_NeoPixel.h>

#include "WiFiManager.h"
#include "MqttManager.h"
#include "DebugManager.h"

#include "LED.h"

/*Autor: Grupo dk
Programa: 13 - Projeto
Descrição: MQTT fundamentos
Data: 07/05/2026
Versão:1.0
*/

Led lampada(37);

const int PINO_LED_RGB = 48;
const int QUANTIDADE_LEDS = 1;

enum estadoMaquina
{
  DESLIGADA,
  OPERANDO,
  ALERTA,
  FALHA
};

estadoMaquina estadoAtualMaquina = DESLIGADA;

const char TOPICO_COMANDO[] = "senai134/gabrielBocchino/esp32/comando";

void tratarMensagemRecebida(const char *topico, const String &mensagem); // Funcao de callback da aplicacao
void configurarLedRGB();
void tratarJsonComando(const String &mensagem);
void alterarCorLedRGB(int vermelho, int verde, int azul);
void alterarEstadoMaquina(estadoMaquina novoEstado);

Adafruit_NeoPixel ledRGB(
    QUANTIDADE_LEDS,
    PINO_LED_RGB,
    NEO_GRB + NEO_KHZ800
);

void setup()
{
  configurarDebug(); // Inicia Serial e manda uma mensagem
  configurarLedRGB();
  conectarWifi();
  configurarMQTT();
  registrarCallbackMensagem(tratarMensagemRecebida);
  conectarMQTT();
  publicarMensagem(
    "senai/esp32/status",
    "TESTE"
);
}

void loop()
{
  garantirWiFiConectado();
  garantirMQTTConectado();
  loopMQTT();

  lampada.update();
}

void tratarMensagemRecebida(const char *topico, const String &mensagem)
{
  debugInfo("==================");
  debugInfo("Mensagem recebida na aplicação");
  debugInfo("==================");

  if (topico == nullptr)
  {
    debugErro("Tópico MQTT inválido");
    return;
  }

  debugInfo("Tópico: " + String(topico));
  debugInfo("Mensagem: " + mensagem);

  if (strcmp(topico, TOPICO_COMANDO) == 0)
  {
    tratarJsonComando(mensagem);
    return;
  }

  debugErro("Tópico não tratado: " + String(topico));
}

void configurarLedRGB()
{
  ledRGB.begin();
  ledRGB.setBrightness(80); // Se define a quantidade de luminosidade de 0 a 255
  ledRGB.clear();
  ledRGB.show(); // Envia as cores para todos os leds/atualiza estado do led

  debugInfo("LED RGB configurado no GPIO " + String(PINO_LED_RGB));
}

void alterarEstadoLampada(bool estadoLampada)
{
  if(estadoLampada)
  {
  lampada.acender();
  }
  else
  {
  lampada.desligar();
  }
}

void alterarCorLedRGB(int vermelho, int verde, int azul)
{
  vermelho = constrain(vermelho, 0, 255); // limitante
  verde = constrain(verde, 0, 255);
  azul = constrain(azul, 0, 255);

  ledRGB.setPixelColor(0, ledRGB.Color(vermelho, verde, azul));
  ledRGB.show();

  debugInfo("Cor aplicada no LED RGB: ");
  debugInfo("R: " + String(vermelho));
  debugInfo("G: " + String(verde));
  debugInfo("B: " + String(azul));
}

void tratarJsonComando(const String &mensagem)
{
  JsonDocument doc;

  DeserializationError erro = deserializeJson(doc, mensagem);

  if (erro)
  {
    debugErro("Erro ao interpretar o JSON");
    debugErro(erro.c_str());
    return;
  }

  if (doc["led"].is<JsonObject>())
  {
    if (!doc["led"]["r"].is<int>() || !doc["led"]["g"].is<int>() || !doc["led"]["b"].is<int>())
    {
      debugErro("JSON inválido. Use led.r, led.g e led.b");
      return;
    }
    else
    {
      int vermelho = doc["led"]["r"].as<int>();
      int verde = doc["led"]["g"].as<int>();
      int azul = doc["led"]["b"].as<int>();

      alterarCorLedRGB(vermelho, verde, azul);
    }
  }

  if (doc["lampada"].is<bool >())
  {
    if (!doc["lampada"].is<bool>())
    {
      debugErro("JSON inválido. Use true ou false");
      return;
    }
    else
    {
      bool estadoLampada = doc["lampada"].as<bool >();
      alterarEstadoLampada(estadoLampada);
    }
  }

  if(doc["estado"].is<String>()) 
  { 
  String estadoRecebido = doc["estado"].as<String>(); 
  debugInfo(estadoRecebido);
  if(estadoRecebido == "DESLIGADA")
  { 
  alterarEstadoMaquina(DESLIGADA); 
  } 
  else if(estadoRecebido == "OPERANDO") 
  { 
  alterarEstadoMaquina(OPERANDO); 
  } 
  else if(estadoRecebido == "ALERTA")
  { 
    alterarEstadoMaquina(ALERTA); 
  } 
  else if(estadoRecebido == "FALHA") 
  { 
    alterarEstadoMaquina(FALHA); 
  } 
  debugInfo(estadoRecebido); 
}
}

void alterarEstadoMaquina(estadoMaquina novoEstado)
{
  estadoAtualMaquina = novoEstado;

  debugInfo("Entrou na função alterarEstadoMaquina");

  switch(novoEstado)
  {
    case DESLIGADA:
    {
      alterarEstadoLampada(false);

      alterarCorLedRGB(0,0,255);

      debugInfo("Estado atual: DESLIGADA");

      JsonDocument doc;

      doc["estado"] = "DESLIGADA";
      doc["modo"] = "SUPERVISAO";

      String mensagemJson;

      serializeJson(doc, mensagemJson);

      publicarMensagem(
        "senai/esp32/status",
        mensagemJson.c_str()
      );

      break;
    }

    case OPERANDO:
    {
      alterarEstadoLampada(true);

      alterarCorLedRGB(0,255,0);

      debugInfo("Estado atual: OPERANDO");

      JsonDocument doc;

      doc["estado"] = "OPERANDO";
      doc["modo"] = "SUPERVISAO";

      String mensagemJson;

      serializeJson(doc, mensagemJson);

      publicarMensagem(
        "senai/esp32/status",
        mensagemJson.c_str()
      );

      break;
    }

    case ALERTA:
    {
      alterarCorLedRGB(255,255,0);

      lampada.piscar(0.5);

      debugInfo("Estado atual: ALERTA");

      JsonDocument doc;

      doc["estado"] = "ALERTA";
      doc["modo"] = "SUPERVISAO";

      String mensagemJson;

      serializeJson(doc, mensagemJson);

      publicarMensagem(
        "senai/esp32/status",
        mensagemJson.c_str()
      );

      break;
    }

    case FALHA:
    {
      alterarEstadoLampada(false);

      alterarCorLedRGB(255,0,0);

      debugInfo("Estado atual: FALHA");

      JsonDocument doc;

      doc["estado"] = "FALHA";
      doc["modo"] = "SUPERVISAO";

      String mensagemJson;

      serializeJson(doc, mensagemJson);

      publicarMensagem(
        "senai/esp32/status",
        mensagemJson.c_str()
      );

      break;
    }
  }
}