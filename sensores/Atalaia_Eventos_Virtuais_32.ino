#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <ArduinoJson.h>
#include <Hash.h>
#include <time.h>

// ATALAIA - simulador de 32 sensores virtuais de eventos (ESP8266)
const char* WIFI_SSID = "COLOQUE_SEU_WIFI";
const char* WIFI_SENHA = "COLOQUE_SUA_SENHA_WIFI";
// Se o PHP estiver em /api, altere para https://atalaia/api/recebe_eventos.php
const char* API_URL = "https://atalaia/recebe_eventos.php";

// CA do ATALAIA. A validacao HTTPS permanece ativa; nao use setInsecure().
static const char CA_CERT[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
MIIFrTCCA5WgAwIBAgIUFSd0JmlWPaHB6CdCYkFMzZUtU8YwDQYJKoZIhvcNAQEL
BQAwZjELMAkGA1UEBhMCQlIxCzAJBgNVBAgMAlJKMRAwDgYDVQQHDAdOaXRlcm9p
MRAwDgYDVQQKDAdBVEFMQUlBMQwwCgYDVQQLDANJb1QxGDAWBgNVBAMMD0FUQUxB
SUEgUm9vdCBDQTAeFw0yNjEwMDYyMjAzNDNaFw0zNjEwMDMyMjAzNDNaMGYxCzAJ
BgNVBAYTAkJSMQswCQYDVQQIDAJSSjEQMA4GA1UEBwwHTml0ZXJvaTEQMA4GA1UE
CgwHQVRBTEFJQTEMMAoGA1UECwwDSW9UMRgwFgYDVQQDDA9BVEFMQUlBIFJvb3Qg
Q0EwggIiMA0GCSqGSIb3DQEBAQUAA4ICDwAwggIKAoICAQD1I6cD8SEtNsx7gs3G
FJbHETCQjPqMzE/dS5BwcsKeeyKsSO0sg/8vNxw7PRAavkalQ+FPW8t56UVY/l9S
VVYVll8Z1G4daqgQYNCGb+hTzU/QUquUFZD4XEWCsejoJRTBxbM3cl9LhSU7Llr2
JiV/iU+EetCCDSZfkRNmztYKKRuB/rbCgiK2/GhkCRXX7istPZqj8nukxFkKCde3
al836aZuwB7OKZBXxiuAAbLKSpabdHz8Y7tV2VcPAp7XhsF4ebFHNs2193w8gqpF
gElkWZVZuywpVtvPGJ4dWfCwb2iB2YbFfo3IqpQSSpqdTd6wbcjECCfkbaI2YCYO
ErOdhQErlnqj8gL8ZZKuM0XgSVL7LUzciip/YQp0N6fCtgzF/+HxHwf0i0Mtp7Ej
EMEm36PIIE7PYzPjnneq2F46eFo0rx6zxBpuxcdU0aUahg8ekpNhFbfLIXQZ7TOK
LMncGJuJrVXCuFMwPpqA69uJNHG7+t6T8ZF5nmRWCyhfzHFeexVAlMLt1lIpGLJG
HxhMjSUe8+l+A+AF9vhsfIT1RQKji5VaMUNbpJ2URhzhS2/z+fbVOxp8nlA8IkKF
wogvnMAvOj1b2Bx4MvAhWIa1Mx9MIEZwLYEQNp+8D/T4y8HmOIYKttW5TH5LUBpy
L8Ke09btk95qKhGIM2WtmS3uCwIDAQABo1MwUTAdBgNVHQ4EFgQU3LnVA0m7m6Xn
t4PS6s0l11T4apUwHwYDVR0jBBgwFoAU3LnVA0m7m6Xnt4PS6s0l11T4apUwDwYD
VR0TAQH/BAUwAwEB/zANBgkqhkiG9w0BAQsFAAOCAgEAzLOo2CxoeLnb8PDiOUwo
8N/Wfr67ea8nNpx/eik5aMrZcwtrEWPBZJIlqhtDpYgASfEXcGRpgVubtH3IWsD1
n6sjjAtZ/9Ti+3Qzl6hFGm5DENSlhpsk5tiopeOHU8bhW5ECAxJs+AUCJKC5fZrB
+ndlhL9wUF2b1PA0NtSHzDsXOo8+CMknVc0feBfxAURdLsaIstKzXXwdJ/195EKW
RZqDPUr5IsM+zApWVMmuze8Rfr1zfg5D7XIZYcdXQErdHiDpRgCPyxk+SHCFWhmQ
8SCzk8QOdfBeDSVuFyxgPGxl9Eb5mPiWBJbkpr12dyGc0HEFg/n3vgbnKQEoo32c
kpcMbO1WnaI7KPlO9wh5f4caRD28qniWiyXCerET3dJ3m6LlXoWzPi88nLZejO3G
qeo/QqcBFRXJWSeTyo9nlpJTVLiU5PcqqSnDVmwuXJU+8pUtKZMAmiFH8cXIfMFE
WfJHurarVEIl7EusCVg8CWDs8LDTscP3m1L/Sxbw1JhwB0YdWBDVNJNuwGz8pNH3
fCQjNLzOgR+EXUjk357/hiBf6cKCyL8XAKGLa1+NDlJaQBtw3ddvXrw0PTcAcr2P
ZNEfzdckMNVPJM8ZU5xOXStZFRjS3PA5DK//zR/WJyjvJ/SiSa8xAgpl8hHjcn8E
fd2TYys7rHIeSBB9y9ALU5Q=
-----END CERTIFICATE-----
)EOF";

static const char* TOKENS[32] = {
  "evento_virtual_01",   "evento_virtual_02",   "evento_virtual_03",   "evento_virtual_04",
  "evento_virtual_05",   "evento_virtual_06",   "evento_virtual_07",   "evento_virtual_08",
  "evento_virtual_09",   "evento_virtual_10",   "evento_virtual_11",   "evento_virtual_12",
  "evento_virtual_13",   "evento_virtual_14",   "evento_virtual_15",   "evento_virtual_16",
  "evento_virtual_17",   "evento_virtual_18",   "evento_virtual_19",   "evento_virtual_20",
  "evento_virtual_21",   "evento_virtual_22",   "evento_virtual_23",   "evento_virtual_24",
  "evento_virtual_25",   "evento_virtual_26",   "evento_virtual_27",   "evento_virtual_28",
  "evento_virtual_29",   "evento_virtual_30",   "evento_virtual_31",   "evento_virtual_32"
};

static const char* CHAVES[32] = {
  "CHAVE_EVENTO_VIRTUAL_01",   "CHAVE_EVENTO_VIRTUAL_02",   "CHAVE_EVENTO_VIRTUAL_03",   "CHAVE_EVENTO_VIRTUAL_04",
  "CHAVE_EVENTO_VIRTUAL_05",   "CHAVE_EVENTO_VIRTUAL_06",   "CHAVE_EVENTO_VIRTUAL_07",   "CHAVE_EVENTO_VIRTUAL_08",
  "CHAVE_EVENTO_VIRTUAL_09",   "CHAVE_EVENTO_VIRTUAL_10",   "CHAVE_EVENTO_VIRTUAL_11",   "CHAVE_EVENTO_VIRTUAL_12",
  "CHAVE_EVENTO_VIRTUAL_13",   "CHAVE_EVENTO_VIRTUAL_14",   "CHAVE_EVENTO_VIRTUAL_15",   "CHAVE_EVENTO_VIRTUAL_16",
  "CHAVE_EVENTO_VIRTUAL_17",   "CHAVE_EVENTO_VIRTUAL_18",   "CHAVE_EVENTO_VIRTUAL_19",   "CHAVE_EVENTO_VIRTUAL_20",
  "CHAVE_EVENTO_VIRTUAL_21",   "CHAVE_EVENTO_VIRTUAL_22",   "CHAVE_EVENTO_VIRTUAL_23",   "CHAVE_EVENTO_VIRTUAL_24",
  "CHAVE_EVENTO_VIRTUAL_25",   "CHAVE_EVENTO_VIRTUAL_26",   "CHAVE_EVENTO_VIRTUAL_27",   "CHAVE_EVENTO_VIRTUAL_28",
  "CHAVE_EVENTO_VIRTUAL_29",   "CHAVE_EVENTO_VIRTUAL_30",   "CHAVE_EVENTO_VIRTUAL_31",   "CHAVE_EVENTO_VIRTUAL_32"
};

BearSSL::X509List certificadoCA(CA_CERT);
BearSSL::WiFiClientSecure clienteHTTPS;
HTTPClient https;
const char* NTP_SERVER = "pool.ntp.org";
const long GMT_OFFSET_SEC = -3L * 3600L;
const int DAYLIGHT_OFFSET_SEC = 0;

bool estadoEvento[32];
unsigned long proximaMudanca[32];
unsigned long ultimoEnvio[32];
const unsigned long HEARTBEAT_MS = 30000UL;
const unsigned long INTERVALO_ENTRE_POSTS_MS = 250UL;
byte indiceAtual = 0;

String gerarAssinatura(const String& payload, const String& timestamp, const char* chave) {
  String dados;
  dados.reserve(payload.length() + timestamp.length() + strlen(chave));
  dados = payload; dados += timestamp; dados += chave;
  return sha1(dados); // SHA1(payload + timestamp + chave), igual ao PHP atual
}

void conectarWiFi() {
  WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(true); WiFi.persistent(false);
  WiFi.begin(WIFI_SSID, WIFI_SENHA);
  Serial.print("Conectando ao Wi-Fi");
  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print('.'); delay(250); yield();
    if (millis() - inicio > 30000UL) inicio = millis();
  }
  Serial.println("\nWi-Fi conectado. IP: " + WiFi.localIP().toString());
}

bool sincronizarNTP() {
  configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, NTP_SERVER, "time.google.com");
  for (int i=0; i<30; i++) {
    if (time(nullptr) > 1700000000) { Serial.println("Horario NTP sincronizado."); return true; }
    delay(500); yield();
  }
  Serial.println("ERRO: NTP nao sincronizado."); return false;
}

// Cada sensor muda de estado aleatoriamente entre 1 e 3 minutos.
void programarMudanca(byte idx) {
  proximaMudanca[idx] = millis() + (unsigned long)random(60000, 180001);
}

bool enviarEvento(byte idx) {
  if (WiFi.status() != WL_CONNECTED) conectarWiFi();
  time_t agora = time(nullptr);
  if (agora <= 1700000000) { Serial.println("Envio cancelado: NTP invalido."); return false; }

  DynamicJsonDocument doc(512);
  JsonArray lista = doc.createNestedArray("eventos");
  JsonObject evento = lista.createNestedObject();
  evento["canal"] = 1;
  evento["estado"] = estadoEvento[idx] ? 1 : 0;
  doc["ip"] = WiFi.localIP().toString();
  doc["heap"] = ESP.getFreeHeap();
  doc["firmware"] = "virtual-eventos-1.0";
  doc["timestamp"] = (long)agora;

  String payload; serializeJson(doc, payload);
  String timestamp = String((unsigned long)agora);
  String assinatura = gerarAssinatura(payload, timestamp, CHAVES[idx]);
  https.setReuse(true); https.setTimeout(4000);
  if (!https.begin(clienteHTTPS, API_URL)) {
    Serial.printf("[%s] falha ao iniciar HTTPS\n", TOKENS[idx]); return false;
  }
  https.addHeader("Content-Type", "application/json");
  https.addHeader("X-Device-Token", TOKENS[idx]);
  https.addHeader("X-Timestamp", timestamp);
  https.addHeader("X-Signature", assinatura);
  int codigo = https.POST(payload);
  String resposta = codigo > 0 ? https.getString() : https.errorToString(codigo);
  https.end();
  Serial.printf("[%s] estado=%d HTTP=%d resposta=%s\n", TOKENS[idx], estadoEvento[idx] ? 1 : 0, codigo, resposta.c_str());
  return codigo >= 200 && codigo < 300;
}

void setup() {
  Serial.begin(115200); delay(300);
  Serial.println(); Serial.println("ATALAIA - 32 SENSORES VIRTUAIS DE EVENTOS");
  randomSeed(ESP.getChipId() ^ micros());
  conectarWiFi(); sincronizarNTP();
  clienteHTTPS.setTrustAnchors(&certificadoCA); clienteHTTPS.setTimeout(4000);
  unsigned long agora = millis();
  for (byte i=0; i<32; i++) {
    estadoEvento[i] = false;
    ultimoEnvio[i] = agora - HEARTBEAT_MS;
    programarMudanca(i);
  }
}

void loop() {
  ESP.wdtFeed();
  if (WiFi.status() != WL_CONNECTED) { conectarWiFi(); sincronizarNTP(); }
  unsigned long agora = millis();
  byte idx = indiceAtual;
  bool enviar = false;
  if ((long)(agora - proximaMudanca[idx]) >= 0) {
    estadoEvento[idx] = !estadoEvento[idx];
    programarMudanca(idx);
    Serial.printf("Mudanca simulada: %s -> %d\n", TOKENS[idx], estadoEvento[idx] ? 1 : 0);
    enviar = true;
  } else if ((unsigned long)(agora - ultimoEnvio[idx]) >= HEARTBEAT_MS) {
    enviar = true;
  }
  if (enviar) {
    enviarEvento(idx);
    ultimoEnvio[idx] = millis();
    delay(INTERVALO_ENTRE_POSTS_MS);
  }
  indiceAtual = (indiceAtual + 1) % 32;
  delay(20); yield();
}
