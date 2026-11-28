#include <WiFi.h>
#include <ESPmDNS.h>
#include "Config.h"
#include "Models.h"
#include "StorageService.h"
#include "TimeService.h"
#include "ComportaServo.h"
#include "DispenserService.h"
#include "SchedulerService.h"
#include "ApiController.h"

StorageService storageService;
TimeService timeService;
ComportaServo comportaServo;
DispenserService dispenserService(comportaServo, storageService, timeService);
SchedulerService schedulerService(storageService, timeService, dispenserService);
ApiController apiController(dispenserService, schedulerService, timeService);

bool wifiWasConnected = false;
bool mdnsStarted = false;
unsigned long lastWifiAttemptMs = 0;

void onWifiConnected() {
  digitalWrite(Config::PIN_STATUS_LED, HIGH);
  Serial.printf("\n[WiFi] Conectado! IP: %s\n", WiFi.localIP().toString().c_str());

  if (!mdnsStarted && MDNS.begin(Config::MDNS_HOSTNAME)) {
    MDNS.addService("http", "tcp", Config::HTTP_PORT);
    mdnsStarted = true;
    Serial.printf("[mDNS] Ativo em http://%s.local\n", Config::MDNS_HOSTNAME);
  }

  timeService.begin();
}

void maintainWifiNonBlocking() {
  bool isConnected = (WiFi.status() == WL_CONNECTED);

  if (isConnected && !wifiWasConnected) {
    wifiWasConnected = true;
    onWifiConnected();
  } else if (!isConnected && wifiWasConnected) {
    wifiWasConnected = false;
    digitalWrite(Config::PIN_STATUS_LED, LOW);
    lastWifiAttemptMs = millis();
    Serial.println("[WiFi] Conexao perdida. Operando agendamentos via RTC interno...");
  }

  if (!isConnected && (millis() - lastWifiAttemptMs >= Config::WIFI_RECONNECT_INTERVAL_MS)) {
    lastWifiAttemptMs = millis();
    Serial.println("[WiFi] Tentando reconexao automatica...");
    WiFi.disconnect();
    WiFi.begin(Config::WIFI_SSID, Config::WIFI_PASSWORD);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(Config::PIN_STATUS_LED, OUTPUT);
  digitalWrite(Config::PIN_STATUS_LED, LOW);

  Serial.println("\n[Boot] Inicializando Alimentador Pet...");

  // 1. Persistencia e fechamento imediato da comporta antes da rede
  storageService.begin();
  dispenserService.begin();
  schedulerService.begin();

  // 2. Conexao Wi-Fi inicial com limite de espera de 10s para nao travar operacao offline
  WiFi.mode(WIFI_STA);
  WiFi.begin(Config::WIFI_SSID, Config::WIFI_PASSWORD);
  Serial.printf("[WiFi] Conectando a '%s'", Config::WIFI_SSID);

  unsigned long connectStart = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - connectStart < 10000UL)) {
    delay(250);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    wifiWasConnected = true;
    onWifiConnected();
  } else {
    lastWifiAttemptMs = millis();
    Serial.println("\n[WiFi] Sem resposta inicial; reconexao em segundo plano ativa.");
  }

  // 3. Servidor HTTP REST
  apiController.begin();
  Serial.println("[HTTP] API REST pronta na porta 80.");
}

void loop() {
  apiController.handleClient();
  dispenserService.update();
  schedulerService.update();
  maintainWifiNonBlocking();
}