#pragma once
#include <Arduino.h>

namespace Config {
  // Hardware
  constexpr uint8_t PIN_SERVO = 13;
  constexpr uint8_t PIN_STATUS_LED = 2;

  // Rede e Servidor (usados na Etapa 5/6)
  constexpr char WIFI_SSID[] = "SEU_WIFI_AQUI";
  constexpr char WIFI_PASSWORD[] = "SUA_SENHA_AQUI";
  constexpr char MDNS_HOSTNAME[] = "petfeeder";
  constexpr uint16_t HTTP_PORT = 80;
  constexpr unsigned long WIFI_RECONNECT_INTERVAL_MS = 30000UL;

  // NTP e Fuso Horário (GMT-3)
  constexpr char NTP_SERVER_1[] = "pool.ntp.org";
  constexpr char NTP_SERVER_2[] = "a.st1.ntp.br";
  constexpr long GMT_OFFSET_SEC = -10800L;
  constexpr int DAYLIGHT_OFFSET_SEC = 0;

  // Limites de Validação
  constexpr int MIN_GRAMS = 5;
  constexpr int MAX_GRAMS = 200;
  constexpr size_t MAX_SCHEDULES = 10;
  constexpr float MIN_FLOW = 1.0f;
  constexpr float MAX_FLOW = 200.0f;
  constexpr int MIN_ANGLE = 0;
  constexpr int MAX_ANGLE = 180;

  // Calibração Padrão (ajustável via API amanhã)
  constexpr float DEFAULT_GRAMS_PER_SEC = 35.0f;
  constexpr int DEFAULT_OPEN_ANGLE = 75;
  constexpr int DEFAULT_CLOSE_ANGLE = 10;
  constexpr bool DEFAULT_ANTI_JAM_JIGGLE = true;

  // Tempos Mecânicos Não-Bloqueantes
  constexpr unsigned long JIGGLE_DURATION_MS = 150UL;
  constexpr unsigned long CLOSING_SETTLE_MS = 200UL;

  // Caminhos no LittleFS
  constexpr char PATH_CALIBRATION[] = "/calibration.json";
  constexpr char PATH_SCHEDULES[] = "/schedules.json";
  constexpr char PATH_LAST_FEED[] = "/last_feed.json";
}