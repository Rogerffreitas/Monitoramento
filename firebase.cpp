#include "firebase.h"
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include <string.h>
#include "firebase_auth.h"

namespace {
  const char* FIREBASE_HOST = "ddsu666-default-rtdb.firebaseio.com";
  const unsigned long HTTP_TIMEOUT_MS = 15000;

  int executarRequisicao(const char* method, const char* path,
                         const String& payload, const String& idToken,
                         String& resposta) {
    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(HTTP_TIMEOUT_MS);

    HTTPClient https;
    https.setTimeout(HTTP_TIMEOUT_MS);

    String url = String("https://") + FIREBASE_HOST + path;
    url += (url.indexOf('?') >= 0) ? "&auth=" : "?auth=";
    url += idToken;

    if (!https.begin(client, url)) {
      resposta = "Falha ao iniciar conexao HTTPS com Firebase";
      return -1;
    }

    if (payload.length() > 0) {
      https.addHeader("Content-Type", "application/json");
    }

    int code;
    if (strcmp(method, "GET") == 0) {
      code = https.GET();
    } else if (strcmp(method, "DELETE") == 0) {
      code = https.sendRequest("DELETE");
    } else {
      code = https.sendRequest(method, payload);
    }

    resposta = (code > 0) ? https.getString() : https.errorToString(code);
    https.end();
    yield();
    return code;
  }
}

int firebaseReq(const char* method, const char* path,
                const String& payload, String& resposta) {
  resposta = "";

  if (WiFi.status() != WL_CONNECTED) {
    resposta = "WiFi desconectado";
    return -1;
  }

  if (!firebaseEnsureToken()) {
    resposta = "Firebase Authentication: falha no login/renovacao do token";
    return -2;
  }

  int code = executarRequisicao(method, path, payload, firebaseGetIdToken(), resposta);

  // Em caso de token expirado/revogado, renova e repete apenas uma vez.
  if (code == 401 || code == 403) {
    firebaseInvalidateIdToken();

    if (firebaseEnsureToken()) {
      code = executarRequisicao(method, path, payload, firebaseGetIdToken(), resposta);
    }
  }

  return code;
}
