#include "active_power.h"
#include <ESP8266HTTPClient.h>
#include "date.h"
#include "config.h"

bool obterCaminhoActivePower(String &caminhoOut) {
  String dataFormatada;
  if (!obterDataAtual(dataFormatada, "-")) {
    return false;
  }

  caminhoOut = String("/devices/") + DEVICE_ID + "/active-power/" + dataFormatada + ".json";
  return true;
}

bool extrairCampoFloatActivePower(const String& json, const char* chave, float& saida) {
  String padrao = "\"" + String(chave) + "\"";
  int idxChave = json.indexOf(padrao);
  if (idxChave < 0) return false;

  int idxDoisPontos = json.indexOf(':', idxChave + padrao.length());
  if (idxDoisPontos < 0) return false;

  int inicio = idxDoisPontos + 1;
  while (inicio < (int)json.length() &&
         (json[inicio] == ' ' || json[inicio] == '\n' || json[inicio] == '\r' || json[inicio] == '\t')) {
    inicio++;
  }

  int fim = inicio;
  while (fim < (int)json.length() &&
         ((json[fim] >= '0' && json[fim] <= '9') || json[fim] == '.' || json[fim] == '-')) {
    fim++;
  }

  if (fim <= inicio) return false;
  saida = json.substring(inicio, fim).toFloat();
  return true;
}

void atualizarActivePower() {
  String caminhoAtivo;
  if (!obterCaminhoActivePower(caminhoAtivo)) {
    return;
  }

  String response;
  int code = firebaseReq("GET", caminhoAtivo.c_str(), "", response);
  yield();

  if (code != HTTP_CODE_OK) {
    logErro("FIREBASE_GET", response, code);
    return;
  }

  response.trim();
  bool registroExiste = (response.length() > 0 && response != "null");

  float initialMeteringEP = 0.0f;
  float currentMeteringEP = 0.0f;
  float initialMeteringRE = 0.0f;
  float currentMeteringRE = 0.0f;
  float currentInjectedEnergy = 0.0f;
  float currentConsumptionEnergy = 0.0f;

  if (registroExiste) {
    if (!extrairCampoFloatActivePower(response, "initial_metering_ep", initialMeteringEP) ||
        !extrairCampoFloatActivePower(response, "current_metering_ep", currentMeteringEP) ||
        !extrairCampoFloatActivePower(response, "initial_metering_re", initialMeteringRE) ||
        !extrairCampoFloatActivePower(response, "current_metering_re", currentMeteringRE) ||
        !extrairCampoFloatActivePower(response, "energy_injected", currentInjectedEnergy) ||
        !extrairCampoFloatActivePower(response, "energy_consumption", currentConsumptionEnergy)) {
      logErro("JSON_PARSE", response, -1);
      return;
    }
  }

  String payload = "";
  String agoraStr = obterDataHoraMinutoAtual();

  // Primeira leitura do dia: define base de medicao = EP e RE, com injecao e consumo iniciais = 0
  if (!registroExiste) {
    payload = "{\"initial_metering_ep\":" + String(EP, 2) +
              ",\"current_metering_ep\":" + String(EP, 2) +
              ",\"initial_metering_re\":" + String(RE, 2) +
              ",\"current_metering_re\":" + String(RE, 2) +
              ",\"energy_injected\":0.00" +
              ",\"energy_consumption\":0.00" +
              ",\"last_update\":\"" + agoraStr + "\"}";
  } else if (EP > currentMeteringEP) {
    float resultEP = EP - initialMeteringEP;
    float resultRE = RE - initialMeteringRE;
    float rAutoConsumption = 0.0f;
    float newConsumptionEnergy = resultRE + rAutoConsumption;
    float newInjectedEnergy = resultEP - resultRE;

    payload = "{\"initial_metering_ep\":" + String(initialMeteringEP, 2) +
              ",\"current_metering_ep\":" + String(EP, 2) +
              ",\"initial_metering_re\":" + String(initialMeteringRE, 2) +
              ",\"current_metering_re\":" + String(RE, 2) +
              ",\"energy_injected\":" + String(newInjectedEnergy, 2) +
              ",\"energy_consumption\":" + String(newConsumptionEnergy, 2) +
              ",\"last_update\":\"" + agoraStr + "\"}";
  }

  if (payload.length() > 0) {
    String putResposta;
    int putCode = firebaseReq("PUT", caminhoAtivo.c_str(), payload, putResposta);
    yield();

    if (putCode <= 0 || putCode >= 400) {
      logErro("FIREBASE_PUT", putResposta, putCode);
    }
  }
}
