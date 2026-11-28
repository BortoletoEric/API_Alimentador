#pragma once
#include "Models.h"
#include "ComportaServo.h"
#include "StorageService.h"
#include "TimeService.h"

class DispenserService {
public:
  DispenserService(ComportaServo& servo, StorageService& storage, TimeService& timeService);

  void begin();
  DispenseResult startDispense(int grams, const char* trigger, unsigned long& outDurationMs);
  void update();

  DispenserState getState() const { return state_; }
  bool isBusy() const { return state_ != DispenserState::IDLE; }

  const Calibration& getCalibration() const { return calibration_; }
  bool updateCalibration(const Calibration& newCalibration);
  const FeedRecord& getLastFeed() const { return lastFeed_; }

private:
  ComportaServo& servo_;
  StorageService& storage_;
  TimeService& timeService_;

  Calibration calibration_;
  FeedRecord lastFeed_;
  DispenserState state_;

  unsigned long stateStartMs_;
  unsigned long targetDurationMs_;
  int pendingGrams_;
  char pendingTrigger_[10];
  bool jiggleRecoilDone_;
};