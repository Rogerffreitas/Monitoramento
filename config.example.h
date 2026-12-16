# Copie este arquivo para config.h e preencha os valores.
# config.h esta no .gitignore e NAO deve ser enviado ao GitHub.

#pragma once

// Firebase Console > Configuracoes do projeto > Geral > Seus apps
#define FIREBASE_API_KEY "SUA_FIREBASE_WEB_API_KEY"

// Crie um usuario dedicado para o ESP8266 em Authentication > Users.
// Ative o provedor E-mail/senha em Authentication > Sign-in method.
#define FIREBASE_USER_EMAIL "esp8266@seu-dominio.com"
#define FIREBASE_USER_PASSWORD "SENHA_FORTE_DO_USUARIO_ESP"

// UUID do dispositivo cadastrado em user-device-access no Solar Monitor.
// Exemplo: 550e8400-e29b-41d4-a716-446655440000
#define DEVICE_ID "SUBSTITUA_PELO_UUID_DO_DISPOSITIVO"
