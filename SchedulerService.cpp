#include "SchedulerService.h"
#include <ctype.h>
#include <string.h>

SchedulerService::SchedulerService(StorageService& storage, TimeService& timeService, DispenserService& dispenser)
  : storage_(storage),
    timeService_(timeService),
    dispenser_(dispenser),
    count_(0),
    nextId_(1),
    lastCheckMs_(0) {
  lastTriggeredMinute_[0] = '\0';
}

void SchedulerService::begin() {
  storage_.loadSchedules(schedules_, count_, nextId_);
  for (size_t i = 0; i < count_; i++) {
    if (schedules_[i].id >= nextId_) {
      nextId_ = schedules_[i].id + 1;
    }
  }
}

bool SchedulerService::isValidHHMM(const char* timeStr) {
  if (timeStr == nullptr || strlen(timeStr) != 5) return false;
  if (!isdigit(static_cast<unsigned char>(timeStr[0])) ||
      !isdigit(static_cast<unsigned char>(timeStr[1])) ||
      timeStr[2] != ':' ||
      !isdigit(static_cast<unsigned char>(timeStr[3])) ||
      !isdigit(static_cast<unsigned char>(timeStr[4]))) {
    return false;
  }

  int hh = (timeStr[0] - '0') * 10 + (timeStr[1] - '0');
  int mm = (timeStr[3] - '0') * 10 + (timeStr[4] - '0');
  return (hh >= 0 && hh <= 23 && mm >= 0 && mm <= 59);
}

const Schedule* SchedulerService::getAll(size_t& outCount) const {
  outCount = count_;
  return schedules_;
}

const Schedule* SchedulerService::getById(int id) const {
  for (size_t i = 0; i < count_; i++) {
    if (schedules_[i].id == id) {
      return &schedules_[i];
    }
  }
  return nullptr;
}

const Schedule* SchedulerService::getNextSchedule() const {
  char currentHHMM[6];
  if (!timeService_.getCurrentHHMM(currentHHMM, sizeof(currentHHMM))) {
    return nullptr;
  }

  const Schedule* nextToday = nullptr;
  const Schedule* earliestOverall = nullptr;
  bool alreadyTriggeredThisMinute = (strcmp(currentHHMM, lastTriggeredMinute_) == 0);

  for (size_t i = 0; i < count_; i++) {
    const Schedule& s = schedules_[i];
    if (!s.enabled) continue;

    if (earliestOverall == nullptr || strcmp(s.time, earliestOverall->time) < 0) {
      earliestOverall = &s;
    }

    int cmp = strcmp(s.time, currentHHMM);
    bool isCandidateToday = alreadyTriggeredThisMinute ? (cmp > 0) : (cmp >= 0);
    if (isCandidateToday) {
      if (nextToday == nullptr || strcmp(s.time, nextToday->time) < 0) {
        nextToday = &s;
      }
    }
  }

  return (nextToday != nullptr) ? nextToday : earliestOverall;
}

ScheduleResult SchedulerService::create(const char* label, const char* timeStr, int grams, bool enabled, Schedule& outCreated) {
  if (count_ >= Config::MAX_SCHEDULES) return ScheduleResult::LIMIT_REACHED;
  if (!isValidHHMM(timeStr)) return ScheduleResult::INVALID_TIME;
  if (grams < Config::MIN_GRAMS || grams > Config::MAX_GRAMS) return ScheduleResult::INVALID_GRAMS;

  Schedule& s = schedules_[count_];
  s.id = nextId_++;
  strlcpy(s.label, (label != nullptr && label[0] != '\0') ? label : "Refeicao", sizeof(s.label));
  strlcpy(s.time, timeStr, sizeof(s.time));
  s.grams = grams;
  s.enabled = enabled;

  count_++;
  if (!storage_.saveSchedules(schedules_, count_, nextId_)) {
    count_--;
    return ScheduleResult::STORAGE_ERROR;
  }

  outCreated = s;
  return ScheduleResult::OK;
}

ScheduleResult SchedulerService::updateById(int id, const char* label, const char* timeStr, int grams, bool enabled, Schedule& outUpdated) {
  if (!isValidHHMM(timeStr)) return ScheduleResult::INVALID_TIME;
  if (grams < Config::MIN_GRAMS || grams > Config::MAX_GRAMS) return ScheduleResult::INVALID_GRAMS;

  for (size_t i = 0; i < count_; i++) {
    if (schedules_[i].id == id) {
      Schedule backup = schedules_[i];

      strlcpy(schedules_[i].label, (label != nullptr && label[0] != '\0') ? label : "Refeicao", sizeof(schedules_[i].label));
      strlcpy(schedules_[i].time, timeStr, sizeof(schedules_[i].time));
      schedules_[i].grams = grams;
      schedules_[i].enabled = enabled;

      if (!storage_.saveSchedules(schedules_, count_, nextId_)) {
        schedules_[i] = backup;
        return ScheduleResult::STORAGE_ERROR;
      }

      outUpdated = schedules_[i];
      return ScheduleResult::OK;
    }
  }
  return ScheduleResult::NOT_FOUND;
}

ScheduleResult SchedulerService::deleteById(int id) {
  for (size_t i = 0; i < count_; i++) {
    if (schedules_[i].id == id) {
      for (size_t j = i; j + 1 < count_; j++) {
        schedules_[j] = schedules_[j + 1];
      }
      count_--;
      storage_.saveSchedules(schedules_, count_, nextId_);
      return ScheduleResult::OK;
    }
  }
  return ScheduleResult::NOT_FOUND;
}

void SchedulerService::update() {
  if (millis() - lastCheckMs_ < 1000UL) return;
  lastCheckMs_ = millis();

  char currentHHMM[6];
  if (!timeService_.getCurrentHHMM(currentHHMM, sizeof(currentHHMM))) return;

  if (strcmp(currentHHMM, lastTriggeredMinute_) == 0) return;
  if (dispenser_.isBusy()) return;

  for (size_t i = 0; i < count_; i++) {
    if (schedules_[i].enabled && strcmp(schedules_[i].time, currentHHMM) == 0) {
      unsigned long durationMs = 0;
      DispenseResult res = dispenser_.startDispense(schedules_[i].grams, "SCHEDULE", durationMs);
      if (res == DispenseResult::OK) {
        strlcpy(lastTriggeredMinute_, currentHHMM, sizeof(lastTriggeredMinute_));
        Serial.printf("[Scheduler] Agendamento #%d (%s) disparado: %d g (%lu ms)\n",
                      schedules_[i].id, schedules_[i].label, schedules_[i].grams, durationMs);
      }
      break;
    }
  }
}