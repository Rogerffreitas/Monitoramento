#include "firebase_auth.h"
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include "config.h"

namespace {
  const unsigned long HTTP_TIMEOUT_MS = 15000;

  String idToken;
  String refreshToken;
  unsigned long tokenExpiresAt = 0;

  String escapeJson(const String& value) {
    String escaped = value;
    escaped.replace("\\", "\\\\");
    escaped.replace("\"", "\\\"");
    escaped.replace("\n", "\\n");
    escaped.replace("\r", "\\r");
    escaped.replace("\t", "\\t");
    return escaped;
  }

  String urlEncode(const String& value) {
    const char hex[] = "0123456789ABCDEF";
    String encoded;

    for (size_t i = 0; i < value.length(); i++) {
      uint8_t c = (uint8_t)value[i];
      if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '-' || c == '_' ||
          c == '.' || c == '~') {
        encoded += (char)c;
      } else {
        encoded += '%';
        encoded += hex[(c >> 4) & 0x0F];
        encoded += hex[c & 0x0F];
      }
    }

    return encoded;
  }

  String extrairCampoStringJson(const String& json, const char* campo) {
    String chave = "\"" + String(campo) + "\"";
    int inicio = json.indexOf(chave);
    if (inicio < 0) return "";

    inicio = json.indexOf(':', inicio + chave.length());
    if (inicio < 0) return "";
    inicio++;

    while (inicio < (int)json.length() &&
           (json[inicio] == ' ' || json[inicio] == '\n' || json[inicio] == '\r')) {
      inicio++;
    }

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

  bool postAuth(const String& url, const String& contentType,
                const String& payload, String& resposta) {
    if (WiFi.status() != WL_CONNECTED) return false;

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(HTTP_TIMEOUT_MS);

    HTTPClient https;
    https.setTimeout(HTTP_TIMEOUT_MS);
    if (!https.begin(client, url)) return false;

    https.addHeader("Content-Type", contentType);
    int code = https.POST(payload);
    resposta = (code > 0) ? https.getString() : https.errorToString(code);
    https.end();
    yield();

    return code >= 200 && code < 300;
  }

  void atualizarValidade(const String& expiresIn) {
    unsigned long seconds = expiresIn.length()
      ? (unsigned long)expiresIn.toInt()
      : 3600UL;
    tokenExpiresAt = millis() + seconds * 1000UL;
  }

  bool firebaseRefresh() {
    if (refreshToken.length() == 0) return false;

    String url = String("https://securetoken.googleapis.com/v1/token?key=") + FIREBASE_API_KEY;
    String payload = "grant_type=refresh_token&refresh_token=" + urlEncode(refreshToken);
    String resposta;

    if (!postAuth(url, "application/x-www-form-urlencoded", payload, resposta)) {
      return false;
    }

    String newIdToken = extrairCampoStringJson(resposta, "id_token");
    String newRefreshToken = extrairCampoStringJson(resposta, "refresh_token");
    String expiresIn = extrairCampoStringJson(resposta, "expires_in");

    if (newIdToken.length() == 0) return false;

    idToken = newIdToken;
    if (newRefreshToken.length() > 0) refreshToken = newRefreshToken;
    atualizarValidade(expiresIn);
    return true;
  }
}

bool firebaseLogin() {
  String url = String("https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=") + FIREBASE_API_KEY;
  String payload = "{\"email\":\"" + escapeJson(FIREBASE_USER_EMAIL) +
                   "\",\"password\":\"" + escapeJson(FIREBASE_USER_PASSWORD) +
                   "\",\"returnSecureToken\":true}";
  String resposta;

  if (!postAuth(url, "application/json", payload, resposta)) {
    idToken = "";
    refreshToken = "";
    return false;
  }

  idToken = extrairCampoStringJson(resposta, "idToken");
  refreshToken = extrairCampoStringJson(resposta, "refreshToken");
  String expiresIn = extrairCampoStringJson(resposta, "expiresIn");

  if (idToken.length() == 0 || refreshToken.length() == 0) {
    idToken = "";
    refreshToken = "";
    return false;
  }

  atualizarValidade(expiresIn);
  return true;
}

bool firebaseEnsureToken() {
  // Renova um minuto antes da expiracao; a comparacao signed trata o rollover de millis().
  if (idToken.length() > 0 &&
      (long)(millis() - (tokenExpiresAt - 60000UL)) < 0) {
    return true;
  }

  if (firebaseRefresh()) return true;

  idToken = "";
  refreshToken = "";
  return firebaseLogin();
}

const String& firebaseGetIdToken() {
  return idToken;
}

void firebaseInvalidateIdToken() {
  idToken = "";
}
