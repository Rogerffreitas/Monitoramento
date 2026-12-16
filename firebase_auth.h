#ifndef FIREBASE_AUTH_H
#define FIREBASE_AUTH_H

#include <Arduino.h>

// Autenticacao Firebase Authentication por e-mail/senha.
bool firebaseLogin();

// Garante um ID token valido, renovando-o quando necessario.
bool firebaseEnsureToken();

// Retorna o ID token atual. Use apos firebaseEnsureToken().
const String& firebaseGetIdToken();

// Invalida o ID token atual para forcar refresh/login na proxima requisicao.
void firebaseInvalidateIdToken();

#endif
