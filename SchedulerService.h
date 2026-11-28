#pragma once
#include "Config.h"
#include "Models.h"
#include "StorageService.h"
#include "TimeService.h"
#include "DispenserService.h"

enum class ScheduleResult : uint8_t {
  OK,
  INVALID_TIME,
  INVALID_GRAMS,
  LIMIT_REACHED,
  NOT_FOUND,
  STORAGE_ERROR
};

class SchedulerService {
public:
  SchedulerService(StorageService& storage, TimeService& timeService, DispenserService& dispenser);

  void begin();
  void update();

  const Schedule* getAll(size_t& outCount) const;
  const Schedule* getById(int id) const;
  const Schedule* getNextSchedule() const;

  ScheduleResult create(const char* label, const char* timeStr, int grams, bool enabled, Schedule& outCreated);
  ScheduleResult updateById(int id, const char* label, const char* timeStr, int grams, bool enabled, Schedule& outUpdated);
  ScheduleResult deleteById(int id);

  static bool isValidHHMM(const char* timeStr);

private:
  StorageService& storage_;
  TimeService& timeService_;
  DispenserService& dispenser_;

  Schedule schedules_[Config::MAX_SCHEDULES];
  size_t count_;
  int nextId_;

  unsigned long lastCheckMs_;
  char lastTriggeredMinute_[6];
};