#include "StorageService.h"
#include <FS.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <string.h>

bool StorageService::begin() {
  if (!LittleFS.begin(true)) {
    Serial.println("[Storage] Falha ao montar LittleFS.");
    return false;
  }

  if (!LittleFS.exists(Config::PATH_CALIBRATION)) {
    Calibration defaultCal = {
      Config::DEFAULT_GRAMS_PER_SEC,
      Config::DEFAULT_OPEN_ANGLE,
      Config::DEFAULT_CLOSE_ANGLE,
      Config::DEFAULT_ANTI_JAM_JIGGLE
    };
    saveCalibration(defaultCal);
  }

  if (!LittleFS.exists(Config::PATH_SCHEDULES)) {
    saveSchedules(nullptr, 0, 1);
  }

  if (!LittleFS.exists(Config::PATH_LAST_FEED)) {
    FeedRecord emptyRecord = {"", 0, "", false};
    saveLastFeed(emptyRecord);
  }

  return true;
}

bool StorageService::loadCalibration(Calibration& outCalibration) {
  File file = LittleFS.open(Config::PATH_CALIBRATION, FILE_READ);
  if (!file) return false;

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, file);
  file.close();
  if (err) return false;

  outCalibration.gramsPerSecond = doc["gramsPerSecond"] | Config::DEFAULT_GRAMS_PER_SEC;
  outCalibration.openAngle = doc["openAngle"] | Config::DEFAULT_OPEN_ANGLE;
  outCalibration.closeAngle = doc["closeAngle"] | Config::DEFAULT_CLOSE_ANGLE;
  outCalibration.antiJamJiggle = doc["antiJamJiggle"] | Config::DEFAULT_ANTI_JAM_JIGGLE;
  return true;
}

bool StorageService::saveCalibration(const Calibration& calibration) {
  File file = LittleFS.open(Config::PATH_CALIBRATION, FILE_WRITE);
  if (!file) return false;

  JsonDocument doc;
  doc["gramsPerSecond"] = calibration.gramsPerSecond;
  doc["openAngle"] = calibration.openAngle;
  doc["closeAngle"] = calibration.closeAngle;
  doc["antiJamJiggle"] = calibration.antiJamJiggle;

  bool ok = (serializeJson(doc, file) > 0);
  file.close();
  return ok;
}

bool StorageService::loadSchedules(Schedule* outSchedules, size_t& outCount, int& outNextId) {
  outCount = 0;
  outNextId = 1;

  File file = LittleFS.open(Config::PATH_SCHEDULES, FILE_READ);
  if (!file) return false;

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, file);
  file.close();
  if (err) return false;

  outNextId = doc["nextId"] | 1;
  JsonArray arr = doc["schedules"].as<JsonArray>();
  if (arr.isNull()) return true;

  for (JsonObject item : arr) {
    if (outCount >= Config::MAX_SCHEDULES) break;
    Schedule& s = outSchedules[outCount];
    s.id = item["id"] | 0;
    strlcpy(s.label, item["label"] | "", sizeof(s.label));
    strlcpy(s.time, item["time"] | "00:00", sizeof(s.time));
    s.grams = item["grams"] | Config::MIN_GRAMS;
    s.enabled = item["enabled"] | true;
    outCount++;
  }
  return true;
}

bool StorageService::saveSchedules(const Schedule* schedules, size_t count, int nextId) {
  File file = LittleFS.open(Config::PATH_SCHEDULES, FILE_WRITE);
  if (!file) return false;

  JsonDocument doc;
  doc["nextId"] = nextId;
  JsonArray arr = doc["schedules"].to<JsonArray>();

  for (size_t i = 0; i < count && i < Config::MAX_SCHEDULES; i++) {
    JsonObject obj = arr.add<JsonObject>();
    obj["id"] = schedules[i].id;
    obj["label"] = schedules[i].label;
    obj["time"] = schedules[i].time;
    obj["grams"] = schedules[i].grams;
    obj["enabled"] = schedules[i].enabled;
  }

  bool ok = (serializeJson(doc, file) > 0);
  file.close();
  return ok;
}

bool StorageService::loadLastFeed(FeedRecord& outRecord) {
  File file = LittleFS.open(Config::PATH_LAST_FEED, FILE_READ);
  if (!file) return false;

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, file);
  file.close();
  if (err) return false;

  outRecord.hasRecord = doc["hasRecord"] | false;
  outRecord.grams = doc["grams"] | 0;
  strlcpy(outRecord.timestamp, doc["timestamp"] | "", sizeof(outRecord.timestamp));
  strlcpy(outRecord.trigger, doc["trigger"] | "", sizeof(outRecord.trigger));
  return true;
}

bool StorageService::saveLastFeed(const FeedRecord& record) {
  File file = LittleFS.open(Config::PATH_LAST_FEED, FILE_WRITE);
  if (!file) return false;

  JsonDocument doc;
  doc["hasRecord"] = record.hasRecord;
  doc["timestamp"] = record.timestamp;
  doc["grams"] = record.grams;
  doc["trigger"] = record.trigger;

  bool ok = (serializeJson(doc, file) > 0);
  file.close();
  return ok;
}