#include "ApiController.h"
#include "Config.h"
#include <WiFi.h>
#include <uri/UriBraces.h>
#include <ctype.h>
#include <stdlib.h>

ApiController::ApiController(DispenserService& dispenser, SchedulerService& scheduler, TimeService& timeService)
  : server_(Config::HTTP_PORT),
    dispenser_(dispenser),
    scheduler_(scheduler),
    timeService_(timeService) {
  jsonBuffer_[0] = '\0';
}

void ApiController::begin() {
  server_.on("/api/v1/status", HTTP_GET, [this]() { handleGetStatus(); });

  server_.on("/api/v1/schedules", HTTP_GET, [this]() { handleGetSchedules(); });
  server_.on("/api/v1/schedules", HTTP_POST, [this]() { handleCreateSchedule(); });
  server_.on(UriBraces("/api/v1/schedules/{}"), HTTP_PUT, [this]() { handleUpdateSchedule(); });
  server_.on(UriBraces("/api/v1/schedules/{}"), HTTP_DELETE, [this]() { handleDeleteSchedule(); });

  server_.on("/api/v1/feed", HTTP_POST, [this]() { handleManualFeed(); });

  server_.on("/api/v1/calibration", HTTP_GET, [this]() { handleGetCalibration(); });
  server_.on("/api/v1/calibration", HTTP_PUT, [this]() { handleUpdateCalibration(); });

  server_.onNotFound([this]() { handleNotFound(); });
  server_.begin();
}

void ApiController::handleClient() {
  server_.handleClient();
}

void ApiController::addCorsHeaders() {
  server_.sendHeader("Access-Control-Allow-Origin", "*");
  server_.sendHeader("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
  server_.sendHeader("Access-Control-Allow-Headers", "Content-Type, Authorization, Accept");
}

void ApiController::sendJson(int statusCode, const JsonDocument& doc) {
  addCorsHeaders();
  serializeJson(doc, jsonBuffer_, sizeof(jsonBuffer_));
  server_.send(statusCode, "application/json", jsonBuffer_);
}

void ApiController::sendError(int statusCode, const char* code, const char* message) {
  JsonDocument doc;
  doc["code"] = code;
  doc["message"] = message;
  sendJson(statusCode, doc);
}

const char* ApiController::stateToString(DispenserState state) {
  switch (state) {
    case DispenserState::IDLE:            return "IDLE";
    case DispenserState::OPEN_DISPENSING: return "OPEN_DISPENSING";
    case DispenserState::JIGGLE_RELIEF:   return "JIGGLE_RELIEF";
    case DispenserState::CLOSING:         return "CLOSING";
    default:                              return "IDLE";
  }
}

bool ApiController::parsePositiveId(const String& raw, int& outId) {
  if (raw.length() == 0 || raw.length() > 9) return false;
  for (unsigned int i = 0; i < raw.length(); i++) {
    if (!isdigit(static_cast<unsigned char>(raw[i]))) return false;
  }
  outId = atoi(raw.c_str());
  return outId > 0;
}

void ApiController::writeScheduleJson(JsonObject obj, const Schedule& s) {
  obj["id"] = s.id;
  obj["label"] = s.label;
  obj["time"] = s.time;
  obj["grams"] = s.grams;
  obj["enabled"] = s.enabled;
}

void ApiController::handleGetStatus() {
  JsonDocument doc;
  doc["status"] = "ONLINE";
  doc["dispenserState"] = stateToString(dispenser_.getState());

  bool synced = timeService_.isSynced();
  doc["timeSynced"] = synced;

  char isoNow[30];
  if (synced && timeService_.getCurrentTimeISO(isoNow, sizeof(isoNow))) {
    doc["currentTime"] = isoNow;
  } else {
    doc["currentTime"] = nullptr;
  }

  doc["uptimeSeconds"] = millis() / 1000UL;
  doc["wifiRssi"] = WiFi.RSSI();
  doc["ip"] = WiFi.localIP().toString();

  const FeedRecord& last = dispenser_.getLastFeed();
  if (last.hasRecord) {
    JsonObject feedObj = doc["lastFeed"].to<JsonObject>();
    feedObj["timestamp"] = last.timestamp;
    feedObj["grams"] = last.grams;
    feedObj["trigger"] = last.trigger;
  } else {
    doc["lastFeed"] = nullptr;
  }

  const Schedule* next = scheduler_.getNextSchedule();
  if (next != nullptr) {
    JsonObject nextObj = doc["nextSchedule"].to<JsonObject>();
    writeScheduleJson(nextObj, *next);
  } else {
    doc["nextSchedule"] = nullptr;
  }

  sendJson(200, doc);
}

void ApiController::handleGetSchedules() {
  size_t count = 0;
  const Schedule* list = scheduler_.getAll(count);

  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for (size_t i = 0; i < count; i++) {
    JsonObject obj = arr.add<JsonObject>();
    writeScheduleJson(obj, list[i]);
  }
  sendJson(200, doc);
}

void ApiController::handleCreateSchedule() {
  if (!timeService_.isSynced()) {
    sendError(503, "TIME_NOT_SYNCED", "Relogio NTP ainda nao sincronizado.");
    return;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, server_.arg("plain"));
  if (err || !doc.is<JsonObject>()) {
    sendError(400, "INVALID_PAYLOAD", "Corpo JSON invalido ou ausente.");
    return;
  }

  if (!doc["time"].is<const char*>() || !doc["grams"].is<int>()) {
    sendError(400, "INVALID_PAYLOAD", "Campos obrigatorios: time (HH:MM) e grams (inteiro).");
    return;
  }
  if (!doc["label"].isNull() && !doc["label"].is<const char*>()) {
    sendError(400, "INVALID_PAYLOAD", "Campo label deve ser texto.");
    return;
  }
  if (!doc["enabled"].isNull() && !doc["enabled"].is<bool>()) {
    sendError(400, "INVALID_PAYLOAD", "Campo enabled deve ser booleano.");
    return;
  }

  const char* label = doc["label"] | "Refeicao";
  const char* timeStr = doc["time"];
  int grams = doc["grams"];
  bool enabled = doc["enabled"] | true;

  Schedule created;
  ScheduleResult res = scheduler_.create(label, timeStr, grams, enabled, created);

  switch (res) {
    case ScheduleResult::OK: {
      JsonDocument outDoc;
      writeScheduleJson(outDoc.to<JsonObject>(), created);
      sendJson(201, outDoc);
      break;
    }
    case ScheduleResult::INVALID_TIME:
      sendError(400, "INVALID_TIME_FORMAT", "Use o formato HH:MM (00:00 a 23:59).");
      break;
    case ScheduleResult::INVALID_GRAMS:
      sendError(400, "INVALID_GRAMS_AMOUNT", "A porcao deve estar entre 5 e 200 gramas.");
      break;
    case ScheduleResult::LIMIT_REACHED:
      sendError(409, "SCHEDULE_LIMIT_REACHED", "Limite maximo de 10 agendamentos atingido.");
      break;
    default:
      sendError(500, "INVALID_PAYLOAD", "Falha ao persistir agendamento na memoria Flash.");
      break;
  }
}

void ApiController::handleUpdateSchedule() {
  int id = 0;
  if (!parsePositiveId(server_.pathArg(0), id)) {
    sendError(400, "INVALID_PAYLOAD", "ID de agendamento invalido na URL.");
    return;
  }

  if (!timeService_.isSynced()) {
    sendError(503, "TIME_NOT_SYNCED", "Relogio NTP ainda nao sincronizado.");
    return;
  }

  const Schedule* existing = scheduler_.getById(id);
  if (existing == nullptr) {
    sendError(404, "SCHEDULE_NOT_FOUND", "Agendamento nao encontrado.");
    return;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, server_.arg("plain"));
  if (err || !doc.is<JsonObject>() || doc.as<JsonObject>().size() == 0) {
    sendError(400, "INVALID_PAYLOAD", "Corpo JSON invalido ou vazio.");
    return;
  }

  bool hasKnownField = false;
  const char* label = existing->label;
  const char* timeStr = existing->time;
  int grams = existing->grams;
  bool enabled = existing->enabled;

  if (!doc["label"].isNull()) {
    if (!doc["label"].is<const char*>()) {
      sendError(400, "INVALID_PAYLOAD", "Campo label deve ser texto.");
      return;
    }
    label = doc["label"];
    hasKnownField = true;
  }
  if (!doc["time"].isNull()) {
    if (!doc["time"].is<const char*>()) {
      sendError(400, "INVALID_TIME_FORMAT", "Campo time deve estar no formato HH:MM.");
      return;
    }
    timeStr = doc["time"];
    hasKnownField = true;
  }
  if (!doc["grams"].isNull()) {
    if (!doc["grams"].is<int>()) {
      sendError(400, "INVALID_GRAMS_AMOUNT", "Campo grams deve ser um numero inteiro.");
      return;
    }
    grams = doc["grams"];
    hasKnownField = true;
  }
  if (!doc["enabled"].isNull()) {
    if (!doc["enabled"].is<bool>()) {
      sendError(400, "INVALID_PAYLOAD", "Campo enabled deve ser booleano.");
      return;
    }
    enabled = doc["enabled"];
    hasKnownField = true;
  }

  if (!hasKnownField) {
    sendError(400, "INVALID_PAYLOAD", "Nenhum campo valido informado para atualizacao.");
    return;
  }

  Schedule updated;
  ScheduleResult res = scheduler_.updateById(id, label, timeStr, grams, enabled, updated);

  switch (res) {
    case ScheduleResult::OK: {
      JsonDocument outDoc;
      writeScheduleJson(outDoc.to<JsonObject>(), updated);
      sendJson(200, outDoc);
      break;
    }
    case ScheduleResult::INVALID_TIME:
      sendError(400, "INVALID_TIME_FORMAT", "Use o formato HH:MM (00:00 a 23:59).");
      break;
    case ScheduleResult::INVALID_GRAMS:
      sendError(400, "INVALID_GRAMS_AMOUNT", "A porcao deve estar entre 5 e 200 gramas.");
      break;
    case ScheduleResult::NOT_FOUND:
      sendError(404, "SCHEDULE_NOT_FOUND", "Agendamento nao encontrado.");
      break;
    default:
      sendError(500, "INVALID_PAYLOAD", "Falha ao salvar alteracao na memoria Flash.");
      break;
  }
}

void ApiController::handleDeleteSchedule() {
  int id = 0;
  if (!parsePositiveId(server_.pathArg(0), id)) {
    sendError(400, "INVALID_PAYLOAD", "ID de agendamento invalido na URL.");
    return;
  }

  ScheduleResult res = scheduler_.deleteById(id);
  if (res == ScheduleResult::NOT_FOUND) {
    sendError(404, "SCHEDULE_NOT_FOUND", "Agendamento nao encontrado.");
    return;
  }

  addCorsHeaders();
  server_.send(204);
}

void ApiController::handleManualFeed() {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, server_.arg("plain"));
  if (err || !doc.is<JsonObject>() || !doc["grams"].is<int>()) {
    sendError(400, "INVALID_PAYLOAD", "Informe o campo inteiro grams no corpo JSON.");
    return;
  }

  int grams = doc["grams"];
  unsigned long estimatedDurationMs = 0;
  DispenseResult res = dispenser_.startDispense(grams, "MANUAL", estimatedDurationMs);

  switch (res) {
    case DispenseResult::OK: {
      JsonDocument outDoc;
      outDoc["status"] = "DISPENSING";
      outDoc["grams"] = grams;
      outDoc["estimatedDurationMs"] = estimatedDurationMs;
      sendJson(202, outDoc);
      break;
    }
    case DispenseResult::BUSY:
      sendError(409, "DISPENSER_BUSY", "A comporta ja esta em operacao no momento.");
      break;
    case DispenseResult::INVALID_GRAMS:
      sendError(400, "INVALID_GRAMS_AMOUNT", "A porcao deve estar entre 5 e 200 gramas.");
      break;
  }
}

void ApiController::handleGetCalibration() {
  const Calibration& cal = dispenser_.getCalibration();
  JsonDocument doc;
  doc["gramsPerSecond"] = cal.gramsPerSecond;
  doc["openAngle"] = cal.openAngle;
  doc["closeAngle"] = cal.closeAngle;
  doc["antiJamJiggle"] = cal.antiJamJiggle;
  sendJson(200, doc);
}

void ApiController::handleUpdateCalibration() {
  if (dispenser_.isBusy()) {
    sendError(409, "DISPENSER_BUSY", "Aguarde o ciclo atual terminar antes de calibrar.");
    return;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, server_.arg("plain"));
  if (err || !doc.is<JsonObject>() || doc.as<JsonObject>().size() == 0) {
    sendError(400, "INVALID_PAYLOAD", "Corpo JSON invalido ou vazio.");
    return;
  }

  Calibration updated = dispenser_.getCalibration();
  bool hasKnownField = false;

  if (!doc["gramsPerSecond"].isNull()) {
    if (!doc["gramsPerSecond"].is<float>()) {
      sendError(400, "INVALID_PAYLOAD", "gramsPerSecond deve ser numerico.");
      return;
    }
    updated.gramsPerSecond = doc["gramsPerSecond"].as<float>();
    hasKnownField = true;
  }
  if (!doc["openAngle"].isNull()) {
    if (!doc["openAngle"].is<int>()) {
      sendError(400, "INVALID_PAYLOAD", "openAngle deve ser inteiro (0 a 180).");
      return;
    }
    updated.openAngle = doc["openAngle"].as<int>();
    hasKnownField = true;
  }
  if (!doc["closeAngle"].isNull()) {
    if (!doc["closeAngle"].is<int>()) {
      sendError(400, "INVALID_PAYLOAD", "closeAngle deve ser inteiro (0 a 180).");
      return;
    }
    updated.closeAngle = doc["closeAngle"].as<int>();
    hasKnownField = true;
  }
  if (!doc["antiJamJiggle"].isNull()) {
    if (!doc["antiJamJiggle"].is<bool>()) {
      sendError(400, "INVALID_PAYLOAD", "antiJamJiggle deve ser booleano.");
      return;
    }
    updated.antiJamJiggle = doc["antiJamJiggle"].as<bool>();
    hasKnownField = true;
  }

  if (!hasKnownField) {
    sendError(400, "INVALID_PAYLOAD", "Nenhum parametro de calibracao reconhecido.");
    return;
  }

  if (!dispenser_.updateCalibration(updated)) {
    sendError(400, "INVALID_PAYLOAD", "Valores fora dos limites (vazao 1..200 g/s, angulos distintos entre 0..180).");
    return;
  }

  handleGetCalibration();
}

void ApiController::handleNotFound() {
  if (server_.method() == HTTP_OPTIONS) {
    addCorsHeaders();
    server_.send(204);
    return;
  }
  sendError(404, "INVALID_PAYLOAD", "Endpoint nao encontrado.");
}