#include "TimeService.h"
#include "Config.h"
#include <time.h>
#include <string.h>

void TimeService::begin() {
  configTime(
    Config::GMT_OFFSET_SEC,
    Config::DAYLIGHT_OFFSET_SEC,
    Config::NTP_SERVER_1,
    Config::NTP_SERVER_2
  );
}

bool TimeService::isSynced() const {
  time_t now = time(nullptr);
  struct tm timeinfo;
  localtime_r(&now, &timeinfo);
  return (timeinfo.tm_year + 1900) >= 2026;
}

bool TimeService::getCurrentTimeISO(char* outBuffer, size_t bufferSize) const {
  if (!isSynced()) {
    strlcpy(outBuffer, "UNSYNCED", bufferSize);
    return false;
  }
  time_t now = time(nullptr);
  struct tm timeinfo;
  localtime_r(&now, &timeinfo);
  strftime(outBuffer, bufferSize, "%Y-%m-%dT%H:%M:%S-03:00", &timeinfo);
  return true;
}

bool TimeService::getCurrentHHMM(char* outBuffer, size_t bufferSize) const {
  if (!isSynced()) {
    strlcpy(outBuffer, "", bufferSize);
    return false;
  }
  time_t now = time(nullptr);
  struct tm timeinfo;
  localtime_r(&now, &timeinfo);
  strftime(outBuffer, bufferSize, "%H:%M", &timeinfo);
  return true;
}