#pragma once
#include "Config.h"
#include "Models.h"

class StorageService {
public:
  bool begin();

  bool loadCalibration(Calibration& outCalibration);
  bool saveCalibration(const Calibration& calibration);

  bool loadSchedules(Schedule* outSchedules, size_t& outCount, int& outNextId);
  bool saveSchedules(const Schedule* schedules, size_t count, int nextId);

  bool loadLastFeed(FeedRecord& outRecord);
  bool saveLastFeed(const FeedRecord& record);
};