#pragma once
#include <WebServer.h>
#include <ArduinoJson.h>
#include "DispenserService.h"
#include "SchedulerService.h"
#include "TimeService.h"

class ApiController {
public:
  ApiController(DispenserService& dispenser, SchedulerService& scheduler, TimeService& timeService);

  void begin();
  void handleClient();

private:
  WebServer server_;
  DispenserService& dispenser_;
  SchedulerService& scheduler_;
  TimeService& timeService_;
  char jsonBuffer_[2048];

  void addCorsHeaders();
  void sendJson(int statusCode, const JsonDocument& doc);
  void sendError(int statusCode, const char* code, const char* message);

  void handleGetStatus();
  void handleGetSchedules();
  void handleCreateSchedule();
  void handleUpdateSchedule();
  void handleDeleteSchedule();
  void handleManualFeed();
  void handleGetCalibration();
  void handleUpdateCalibration();
  void handleNotFound();

  static const char* stateToString(DispenserState state);
  static bool parsePositiveId(const String& raw, int& outId);
  static void writeScheduleJson(JsonObject obj, const Schedule& s);
};