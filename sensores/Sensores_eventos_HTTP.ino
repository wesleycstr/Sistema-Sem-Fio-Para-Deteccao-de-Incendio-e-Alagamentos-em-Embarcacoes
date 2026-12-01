#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ArduinoJson.h>
#include <Hash.h>
#include <time.h>

// =====================================================
// CONFIGURACOES WIFI
// =====================================================
// Preencha com as credenciais da rede usada pelo ESP8266.
const char* ssid = "brisa_2112083";
const char* password = "Sly@110184";

// =====================================================
// SERVIDOR HTTP ATALAIA
// =====================================================
// Presume que recebe_eventos.php esteja na raiz de /var/www/html.
// Se o arquivo estiver dentro de /api, altere para:
// http://atalaia/api/recebe_eventos.php
const char* serverUrl = "http://10.242.220.3/recebe_eventos.php";

// =====================================================
// AUTENTICACAO
// =====================================================
// Estes valores precisam estar cadastrados no banco usado pelo endpoint.
const char* DEVICE_TOKEN = "Sensor_eventos";
const char* SECRET_KEY = "X9f2D8mQ4w";

// =====================================================
// CLIENTE HTTP
// =====================================================
WiFiClient clienteHTTP;
HTTPClient http;

// =====================================================
// NTP
// =====================================================
const char* ntpServer = "pool.ntp.org";
const long gmtOffset_sec = -3 * 3600;
const int daylightOffset_sec = 0;

// =====================================================
// CONFIGURACAO DOS EVENTOS
// =====================================================
struct Evento {
  byte canal;
  byte pino;
  bool ultimoEstado;
  unsigned long ultimaMudanca;
};

// INPUT_PULLUP: pino ligado ao GND = evento ativo (estado 1).
Evento eventos[] = {
  {1, D1, false, 0},
  {2, D2, false, 0},
  {3, D3, false, 0},
  {4, D4, false, 0},
  {5, D5, false, 0},
  {6, D6, false, 0},
  {7, D7, false, 0},
  {8, D8, false, 0}
};
const byte TOTAL_EVENTOS = sizeof(eventos) / sizeof(eventos[0]);

const unsigned long INTERVALO_HEARTBEAT = 10000UL;
const unsigned long DEBOUNCE_MS = 50UL;
unsigned long ultimoHeartbeat = 0;

// =====================================================
// CONEXAO WIFI
// =====================================================
void conectarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
  WiFi.begin(ssid, password);

  Serial.print("Conectando ao Wi-Fi");
  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(250);
    yield();
    if (millis() - inicio > 30000UL) {
      Serial.println("\nAinda sem Wi-Fi; continuando a tentar...");
      inicio = millis();
    }
  }

  Serial.println("\nWi-Fi conectado!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
}

// =====================================================
// SINCRONIZACAO NTP
// =====================================================
bool iniciarNTP() {
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer, "time.google.com");
  Serial.println("Sincronizando horario NTP...");

  for (int tentativa = 0; tentativa < 30; tentativa++) {
    time_t agora = time(nullptr);
    if (agora > 1700000000) {
      Serial.println("Horario sincronizado!");
      Serial.print(ctime(&agora));
      return true;
    }
    delay(500);
    yield();
  }

  Serial.println("ERRO: NTP nao sincronizado. O endpoint exige timestamp valido.");
  return false;
}

// =====================================================
// ASSINATURA
// SHA1(payload + timestamp + SECRET_KEY)
// Deve corresponder exatamente a recebe_eventos.php.
// =====================================================
String gerarHash(const String& payload, const String& timestamp) {
  String dados;
  dados.reserve(payload.length() + timestamp.length() + strlen(SECRET_KEY));
  dados = payload;
  dados += timestamp;
  dados += SECRET_KEY;
  return sha1(dados);
}

// =====================================================
// ENVIO HTTP DOS EVENTOS
// Preserva o formato JSON do firmware anterior.
// =====================================================
bool enviarDados() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi desconectado. Reconectando...");
    conectarWiFi();
  }

  time_t now = time(nullptr);
  if (now <= 1700000000) {
    Serial.println("ERRO: horario NTP invalido; envio cancelado.");
    return false;
  }

  DynamicJsonDocument doc(1024);
  JsonArray listaEventos = doc.createNestedArray("eventos");
  for (byte i = 0; i < TOTAL_EVENTOS; i++) {
    JsonObject evento = listaEventos.createNestedObject();
    evento["canal"] = eventos[i].canal;
    evento["estado"] = eventos[i].ultimoEstado ? 1 : 0;
  }

  doc["ip"] = WiFi.localIP().toString();
  doc["heap"] = ESP.getFreeHeap();
  doc["firmware"] = "1.1";
  doc["timestamp"] = (long)now;

  String payload;
  payload.reserve(256);
  serializeJson(doc, payload);

  String timestamp = String((unsigned long)now);
  String assinatura = gerarHash(payload, timestamp);

  Serial.println();
  Serial.println("======================================");
  Serial.println("Enviando eventos para o ATALAIA");
  Serial.println("======================================");
  Serial.print("Endpoint: "); Serial.println(serverUrl);
  Serial.println("Autenticacao: token e assinatura enviados nos headers.");
  Serial.print("Payload: "); Serial.println(payload);

  http.setReuse(false);
  http.setTimeout(5000);

  if (!http.begin(clienteHTTP, serverUrl)) {
    Serial.println("ERRO: nao foi possivel iniciar HTTP.");
    return false;
  }

  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Device-Token", DEVICE_TOKEN);
  http.addHeader("X-Timestamp", timestamp);
  http.addHeader("X-Signature", assinatura);

  int httpCode = http.POST(payload);
  String resposta;
  if (httpCode > 0) {
    resposta = http.getString();
    Serial.printf("HTTP Code: %d\n", httpCode);
    Serial.print("Resposta: "); Serial.println(resposta);
  } else {
    Serial.print("Erro HTTP: ");
    Serial.println(http.errorToString(httpCode));
  }

  http.end();
  bool sucesso = (httpCode >= 200 && httpCode < 300);
  Serial.println(sucesso ? "Envio aceito pelo servidor." : "Envio nao confirmado.");
  Serial.println("--------------------------------------");
  return sucesso;
}

// =====================================================
// SETUP
// =====================================================
void setup() {
  Serial.begin(115200);
  delay(300);

  Serial.println();
  Serial.println("======================================");
  Serial.println("ATALAIA - SENSOR DE EVENTOS (HTTP)");
  Serial.printf("Canais configurados: %u\n", TOTAL_EVENTOS);
  Serial.println("======================================");

  conectarWiFi();
  iniciarNTP();

  for (byte i = 0; i < TOTAL_EVENTOS; i++) {
    pinMode(eventos[i].pino, INPUT_PULLUP);
    eventos[i].ultimoEstado = (digitalRead(eventos[i].pino) == LOW);
    eventos[i].ultimaMudanca = millis();
  }

  Serial.println("Enviando estado inicial...");
  enviarDados();
  ultimoHeartbeat = millis();
}

// =====================================================
// LOOP
// =====================================================
void loop() {
  ESP.wdtFeed();

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi desconectado. Reconectando...");
    conectarWiFi();
    iniciarNTP();
  }

  bool houveMudanca = false;
  for (byte i = 0; i < TOTAL_EVENTOS; i++) {
    bool estadoAtual = (digitalRead(eventos[i].pino) == LOW);

    if (estadoAtual != eventos[i].ultimoEstado) {
      if ((unsigned long)(millis() - eventos[i].ultimaMudanca) >= DEBOUNCE_MS) {
        bool estadoConfirmado = (digitalRead(eventos[i].pino) == LOW);
        if (estadoConfirmado != eventos[i].ultimoEstado) {
          eventos[i].ultimoEstado = estadoConfirmado;
          eventos[i].ultimaMudanca = millis();
          houveMudanca = true;
          Serial.printf("Mudanca no canal %u: estado %u\n",
                        eventos[i].canal, estadoConfirmado ? 1 : 0);
        }
      }
    } else {
      eventos[i].ultimaMudanca = millis();
    }
  }

  if (houveMudanca) {
    Serial.println("Enviando atualizacao por mudanca de evento...");
    enviarDados();
    ultimoHeartbeat = millis();
  }

  if ((unsigned long)(millis() - ultimoHeartbeat) >= INTERVALO_HEARTBEAT) {
    Serial.println("Heartbeat...");
    enviarDados();
    ultimoHeartbeat = millis();
  }

  delay(20);
  yield();
}