# Monitoramento ESP8266 — Firebase por dispositivo

Este firmware mantém a leitura do medidor DDSU666 via Modbus e grava os dados no Realtime Database dentro de `devices/{DEVICE_ID}`.

## 1. Configuração local

1. Copie `config.example.h` para `config.h` na pasta do sketch.
2. Preencha:
   - `FIREBASE_API_KEY`: chave Web da configuração do projeto Firebase.
   - `FIREBASE_USER_EMAIL` e `FIREBASE_USER_PASSWORD`: usuário dedicado do ESP8266.
   - `DEVICE_ID`: UUID do dispositivo usado pelo Solar Monitor.
3. Não versione `config.h`. Ele está listado no `.gitignore`.

Crie o usuário dedicado em Firebase Console → Authentication → Users. Habilite o provedor E-mail/senha em Authentication → Sign-in method. A senha desse usuário fica somente no arquivo local `config.h`.

A API key identifica o projeto Firebase; ela não substitui a senha. Não coloque a senha em arquivos versionados.

## 2. Autorizar o ESP8266 no Realtime Database

Depois de criar o usuário do ESP8266, copie o UID exibido em Authentication → Users. No Realtime Database, cadastre manualmente, com uma conta administrativa, a autorização de escrita:

```json
{
  "device-writers": {
    "UID_DO_USUARIO_ESP": {
      "UUID_DO_DISPOSITIVO": true
    }
  }
}
```

O UID é o UID do usuário Firebase usado pelo ESP8266. O UUID deve ser exatamente o mesmo valor configurado em `DEVICE_ID` e associado aos usuários do Solar Monitor.

## 3. Regras do Realtime Database

As regras precisam permitir que o firmware leia o registro diário de `active-power` e grave os quatro caminhos. Exemplo compatível com a estrutura multiusuário:

```json
{
  "rules": {
    ".read": false,
    ".write": false,
    "user-device-access": {
      "$uid": {
        ".read": "auth != null && auth.uid === $uid",
        ".write": false
      }
    },
    "device-writers": {
      ".read": false,
      ".write": false
    },
    "devices": {
      "$deviceId": {
        ".read": "auth != null && ((root.child('user-device-access').child(auth.uid).child('authorized').val() === true && root.child('user-device-access').child(auth.uid).child('device_id').val() === $deviceId) || root.child('device-writers').child(auth.uid).child($deviceId).val() === true)",
        "monitoramento-energia": {
          ".write": "auth != null && root.child('device-writers').child(auth.uid).child($deviceId).val() === true"
        },
        "active-power": {
          ".write": "auth != null && root.child('device-writers').child(auth.uid).child($deviceId).val() === true"
        },
        "power-history": {
          ".write": "auth != null && root.child('device-writers').child(auth.uid).child($deviceId).val() === true"
        },
        "logs-erros": {
          ".write": "auth != null && root.child('device-writers').child(auth.uid).child($deviceId).val() === true"
        }
      }
    }
  }
}
```

A inclusão de `device-writers` na regra de leitura do nó `devices/$deviceId` é necessária porque o firmware consulta o registro de `active-power` antes de atualizá-lo. A regra de `logs-erros` também é necessária para os registros de falha do firmware.

> Antes de substituir as regras atuais, confira se elas contêm outras permissões necessárias ao seu sistema. As regras acima são um modelo completo para os caminhos descritos neste projeto.

## 4. Organização dos arquivos

- `Monitoramento.ino`: inicialização, ciclo principal e montagem do registro de monitoramento.
- `firebase.h / firebase.cpp`: função compartilhada `firebaseReq()` para chamadas autenticadas ao Realtime Database.
- `firebase_auth.h / firebase_auth.cpp`: login por e-mail/senha, armazenamento em memória dos tokens e renovação automática.
- `active_power.cpp`: leitura e atualização dos dados diários de energia.
- `power_history.cpp`: gravação do histórico de potência.

Os módulos `active_power.cpp` e `power_history.cpp` usam a mesma declaração de `firebaseReq()` em `firebase.h`. A lógica de autenticação fica isolada em `firebase_auth.cpp`.

## 5. Caminhos usados pelo firmware

- `/devices/{DEVICE_ID}/monitoramento-energia`
- `/devices/{DEVICE_ID}/active-power/{DD-MM-AAAA}`
- `/devices/{DEVICE_ID}/power-history/{DD-MM-AAAA}`
- `/devices/{DEVICE_ID}/logs-erros`

A autenticação usa Firebase Authentication REST (`signInWithPassword`) e renova o ID token com o refresh token. O ID token é enviado nas requisições ao Realtime Database como parâmetro `auth`.

## 6. Dados antigos

O firmware não apaga nem migra os registros antigos que estavam em `/2`. Se houver histórico que precise permanecer disponível no app, faça a migração dos dados antigos para `/devices/{DEVICE_ID}` antes de desativar o caminho antigo.

## 7. Hardware e comportamento preservados

- Leitura DDSU666 via Modbus.
- Intervalo de envio de 60 segundos.
- Cálculos de energia e estrutura dos campos existentes.
- Atualização OTA e configuração Wi-Fi via WiFiManager.

A compilação e o teste físico ainda precisam ser realizados com o `config.h` local, as bibliotecas da instalação Arduino e o ESP8266 conectado ao medidor.
