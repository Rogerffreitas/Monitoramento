#ifndef FIREBASE_H
#define FIREBASE_H

#include <Arduino.h>

// Executa uma requisicao autenticada ao Firebase Realtime Database.
// method: GET, PUT, PATCH, POST ou DELETE.
// path: caminho iniciado por '/', terminando em .json.
int firebaseReq(const char* method, const char* path,
                const String& payload, String& resposta);

#endif
