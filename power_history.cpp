#include "power_history.h"
#include <ESP8266HTTPClient.h>
#include <time.h>
#include "date.h"
#include "config.h"

namespace {
  bool obterCaminhoPowerHistory(String& caminhoOut) {
    String dataFormatada;
    if (!obterDataAtual(dataFormatada, "-")) {
      return false;
    }

    caminhoOut = String("/devices/") + DEVICE_ID + "/power-history/" + dataFormatada + ".json";
    return true;
  }

  String obterChaveHoraMinuto(const struct tm& infoTempo) {
    char buf[6];
    snprintf(buf, sizeof(buf), "%02d:%02d", infoTempo.tm_hour, infoTempo.tm_min);
    return String(buf);
  }
}

void enviarHistoricoPotencia() {
  String caminho;
  if (!obterCaminhoPowerHistory(caminho)) {
    return;
  }

  struct tm infoTempo;
  String chaveHora;
  if (obterHoraLocalValida(infoTempo)) {
    chaveHora = obterChaveHoraMinuto(infoTempo);
  } else {
    chaveHora = "sem_ntp_" + String(millis() / 1000UL);
  }

  String payload = "{\"" + chaveHora + "\":{" +
                   "\"potencia\":" + String(PKW, 3) + "," +
                   "\"tensao\":" + String(U, 2) + "," +
                   "\"corrente\":" + String(I, 3) + "," +
                   "\"fator_potencia\":" + String(PF, 3) +
                   "}}";
  String resposta;
  int httpCode = firebaseReq("PATCH", caminho.c_str(), payload, resposta);
  yield();

  if (httpCode <= 0 || httpCode >= 400) {
    logErro("POWER_HISTORY_PATCH", resposta, httpCode);
  }
}
