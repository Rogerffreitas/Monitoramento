#include <ESP8266WiFi.h>
#include "config.h"
#include "firebase.h"
#include "firebase_auth.h"
#include "ota.h"
#include "ddsu666.h"
#include "active_power.h"
#include "date.h"
#include "power_history.h"

const char* FIREBASE_HOST = "ddsu666-default-rtdb.firebaseio.com";
String PATH_MONITOR = String("/devices/") + DEVICE_ID + "/monitoramento-energia.json";
String PATH_LOGS = String("/devices/") + DEVICE_ID + "/logs-erros.json";

float U = 0.0f, I = 0.0f, PKW = 0.0f, PF = 0.0f, EP = 0.0f, RE = 0.0f, activePowerFirebase = 0.0f, activePowerInverter = 0.0f;
String ultimoErroModbus = "";

unsigned long ultimoEnvio = 0;
const unsigned long intervaloEnvio = 60000;

String escapeJson(String s) {
  s.replace("\\", "\\\\");
  s.replace("\"", "\\\"");
  s.replace("\n", " ");
  s.replace("\r", " ");
  return s;
}

void logErro(const char* origem, const String &msg, int codigo = 0) {
  String resp;
  String body = "{\"origem\":\"" + String(origem) + "\",\"mensagem\":\"" + escapeJson(msg) +
                "\",\"codigo\":" + String(codigo) + ",\"free_heap\":" + String(ESP.getFreeHeap()) +
                ",\"uptime_ms\":" + String(millis()) + "}";
  firebaseReq("PUT", PATH_LOGS.c_str(), body, resp);
}

void enviarMonitoramento(uint8_t leiturasOk) {
  String resp;
  String ultimaAtualizacao = obterDataHoraMinutoAtual();
  String body = "{\"tensao_v\":" + String(U, 2) +
              ",\"corrente_a\":" + String(I, 3) +
              ",\"potencia_ativa_kw\":" + String(PKW, 3) +
              ",\"fator_potencia\":" + String(PF, 3) +
              ",\"leituras_ok\":" + String(leiturasOk) +
              ",\"last_update\":\"" + escapeJson(ultimaAtualizacao) + "\"" +
              ",\"last_erro\":\"" + escapeJson(ultimoErroModbus) + "\"" +
              ",\"free_heap\":" + String(ESP.getFreeHeap()) +
              ",\"uptime_ms\":" + String(millis()) + "}";

  int code = firebaseReq("PATCH", PATH_MONITOR.c_str(), body, resp);
  if (code <= 0 || code >= 400) {
    logErro("FIREBASE_HTTP", "PATCH falhou: " + resp, code);
  }
}

void setup() {
  inicializarDDSU666();

  setupOtaWifi();
  if (WiFi.status() != WL_CONNECTED) {
    logErro("WIFI", "WiFi nao conectado no setup", WiFi.status());
  } else if (!firebaseEnsureToken()) {
    ultimoErroModbus = "Falha na autenticacao Firebase. Verifique config.h e usuario E-mail/senha.";
  }

  inicializarRelogio();
}

void loop() {
  ArduinoOTA.handle();
  yield();

  if (millis() - ultimoEnvio >= intervaloEnvio) {
    ultimoEnvio = millis();
    if (WiFi.status() != WL_CONNECTED) return;

    uint8_t ok = lerDDSU666();
    atualizarActivePower();
    enviarMonitoramento(ok);
    enviarHistoricoPotencia();
  }
}
