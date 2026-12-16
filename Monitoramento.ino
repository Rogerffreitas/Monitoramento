#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include "config.h"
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

// Tokens Firebase Authentication
String firebaseIdToken = "";
String firebaseRefreshToken = "";
unsigned long firebaseTokenExpiresAt = 0;

String escapeJson(String s) {
  s.replace("\\", "\\\\");
  s.replace("\"", "\\\"");
  s.replace("\n", " ");
  s.replace("\r", " ");
  return s;
}

String urlEncode(const String& valor) {
  const char hex[] = "0123456789ABCDEF";
  String codificado;
  for (size_t i = 0; i < valor.length(); i++) {
    uint8_t c = (uint8_t)valor[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
      codificado += (char)c;
    } else {
      codificado += '%';
      codificado += hex[(c >> 4) & 0x0F];
      codificado += hex[c & 0x0F];
    }
  }
  return codificado;
}

String extrairCampoStringJson(const String& json, const char* campo) {
  String chave = "\"" + String(campo) + "\"";
  int inicio = json.indexOf(chave);
  if (inicio < 0) return "";

  inicio = json.indexOf(':', inicio + chave.length());
  if (inicio < 0) return "";
  inicio++;

  while (inicio < (int)json.length() && (json[inicio] == ' ' || json[inicio] == '\n' || json[inicio] == '\r')) inicio++;
  if (inicio >= (int)json.length() || json[inicio] != '"') return "";
  inicio++;

  String valor;
  bool escape = false;
  for (int i = inicio; i < (int)json.length(); i++) {
    char c = json[i];
    if (escape) {
      valor += c;
      escape = false;
    } else if (c == '\\') {
      escape = true;
    } else if (c == '"') {
      return valor;
    } else {
      valor += c;
    }
  }
  return "";
}

bool firebasePostAuth(const String& url, const String& payload, String& resposta) {
  if (WiFi.status() != WL_CONNECTED) return false;

  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(15000);

  HTTPClient https;
  https.setTimeout(15000);
  if (!https.begin(client, url)) return false;

  https.addHeader("Content-Type", "application/json");
  int code = https.POST(payload);
  resposta = (code > 0) ? https.getString() : https.errorToString(code);
  https.end();
  yield();

  return code >= 200 && code < 300;
}

bool firebaseLogin() {
  String url = String("https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=") + FIREBASE_API_KEY;
  String payload = "{\"email\":\"" + escapeJson(FIREBASE_USER_EMAIL) +
                   "\",\"password\":\"" + escapeJson(FIREBASE_USER_PASSWORD) +
                   "\",\"returnSecureToken\":true}";
  String resposta;

  if (!firebasePostAuth(url, payload, resposta)) {
    return false;
  }

  firebaseIdToken = extrairCampoStringJson(resposta, "idToken");
  firebaseRefreshToken = extrairCampoStringJson(resposta, "refreshToken");
  String expiresIn = extrairCampoStringJson(resposta, "expiresIn");
  unsigned long validade = expiresIn.length() ? (unsigned long)expiresIn.toInt() : 3600UL;

  if (firebaseIdToken.length() == 0 || firebaseRefreshToken.length() == 0) {
    firebaseIdToken = "";
    firebaseRefreshToken = "";
    return false;
  }

  firebaseTokenExpiresAt = millis() + validade * 1000UL;
  return true;
}

bool firebaseRefresh() {
  if (firebaseRefreshToken.length() == 0) return false;

  String url = String("https://securetoken.googleapis.com/v1/token?key=") + FIREBASE_API_KEY;
  String payload = "grant_type=refresh_token&refresh_token=" + urlEncode(firebaseRefreshToken);
  String resposta;

  if (WiFi.status() != WL_CONNECTED) return false;

  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(15000);

  HTTPClient https;
  https.setTimeout(15000);
  if (!https.begin(client, url)) return false;

  https.addHeader("Content-Type", "application/x-www-form-urlencoded");
  int code = https.POST(payload);
  resposta = (code > 0) ? https.getString() : https.errorToString(code);
  https.end();
  yield();

  if (code < 200 || code >= 300) return false;

  String novoIdToken = extrairCampoStringJson(resposta, "id_token");
  String novoRefreshToken = extrairCampoStringJson(resposta, "refresh_token");
  String expiresIn = extrairCampoStringJson(resposta, "expires_in");

  if (novoIdToken.length() == 0) return false;

  firebaseIdToken = novoIdToken;
  if (novoRefreshToken.length() > 0) firebaseRefreshToken = novoRefreshToken;

  unsigned long validade = expiresIn.length() ? (unsigned long)expiresIn.toInt() : 3600UL;
  firebaseTokenExpiresAt = millis() + validade * 1000UL;
  return true;
}

bool firebaseEnsureToken() {
  // Renova um minuto antes do vencimento para evitar chamadas com token expirado.
  if (firebaseIdToken.length() > 0 &&
      (long)(millis() - (firebaseTokenExpiresAt - 60000UL)) < 0) {
    return true;
  }

  if (firebaseRefresh()) return true;

  firebaseIdToken = "";
  return firebaseLogin();
}

int firebaseReq(const char* method, const char* path, const String &payload, String &resposta) {
  resposta = "";
  if (WiFi.status() != WL_CONNECTED) return -1;
  if (!firebaseEnsureToken()) {
    resposta = "Firebase Authentication: falha no login/renovacao do token";
    return -2;
  }

  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(15000);

  HTTPClient https;
  https.setTimeout(15000);

  String url = String("https://") + FIREBASE_HOST + path;
  url += (url.indexOf('?') >= 0) ? "&auth=" : "?auth=";
  url += firebaseIdToken;

  if (!https.begin(client, url)) return -1;

  if (payload.length() > 0) https.addHeader("Content-Type", "application/json");

  int code = (String(method) == "GET") ? https.GET() : https.sendRequest(method, payload);
  resposta = (code > 0) ? https.getString() : https.errorToString(code);
  https.end();
  yield();

  // Se o token tiver sido revogado/expirado, tenta renovar e repetir a requisicao uma vez.
  if (code == 401 || code == 403) {
    firebaseIdToken = "";
    if (firebaseEnsureToken()) {
      WiFiClientSecure retryClient;
      retryClient.setInsecure();
      retryClient.setTimeout(15000);
      HTTPClient retry;
      retry.setTimeout(15000);
      String retryUrl = String("https://") + FIREBASE_HOST + path;
      retryUrl += (retryUrl.indexOf('?') >= 0) ? "&auth=" : "?auth=";
      retryUrl += firebaseIdToken;

      if (retry.begin(retryClient, retryUrl)) {
        if (payload.length() > 0) retry.addHeader("Content-Type", "application/json");
        code = (String(method) == "GET") ? retry.GET() : retry.sendRequest(method, payload);
        resposta = (code > 0) ? retry.getString() : retry.errorToString(code);
        retry.end();
      }
    }
  }

  return code;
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
