#include "DispenserService.h"
#include "Config.h"
#include <math.h>
#include <string.h>

DispenserService::DispenserService(ComportaServo& servo, StorageService& storage, TimeService& timeService)
  : servo_(servo),
    storage_(storage),
    timeService_(timeService),
    state_(DispenserState::IDLE),
    stateStartMs_(0),
    targetDurationMs_(0),
    pendingGrams_(0),
    jiggleRecoilDone_(false) {
  calibration_ = {
    Config::DEFAULT_GRAMS_PER_SEC,
    Config::DEFAULT_OPEN_ANGLE,
    Config::DEFAULT_CLOSE_ANGLE,
    Config::DEFAULT_ANTI_JAM_JIGGLE
  };
  lastFeed_ = {"", 0, "", false};
  pendingTrigger_[0] = '\0';
}

void DispenserService::begin() {
  storage_.loadCalibration(calibration_);
  storage_.loadLastFeed(lastFeed_);
  servo_.begin(Config::PIN_SERVO, calibration_.closeAngle);
}

DispenseResult DispenserService::startDispense(int grams, const char* trigger, unsigned long& outDurationMs) {
  if (state_ != DispenserState::IDLE) {
    return DispenseResult::BUSY;
  }
  if (grams < Config::MIN_GRAMS || grams > Config::MAX_GRAMS) {
    return DispenseResult::INVALID_GRAMS;
  }

  float rawMs = (static_cast<float>(grams) / calibration_.gramsPerSecond) * 1000.0f;
  outDurationMs = static_cast<unsigned long>(lroundf(rawMs));
  if (outDurationMs < 50UL) outDurationMs = 50UL;

  pendingGrams_ = grams;
  strlcpy(pendingTrigger_, trigger, sizeof(pendingTrigger_));
  targetDurationMs_ = outDurationMs;
  stateStartMs_ = millis();
  state_ = DispenserState::OPEN_DISPENSING;

  servo_.writeAngle(calibration_.openAngle);
  return DispenseResult::OK;
}

void DispenserService::update() {
  if (state_ == DispenserState::IDLE) return;

  unsigned long elapsed = millis() - stateStartMs_;
  int span = calibration_.openAngle - calibration_.closeAngle;

  switch (state_) {
    case DispenserState::OPEN_DISPENSING:
      if (elapsed >= targetDurationMs_) {
        stateStartMs_ = millis();
        if (calibration_.antiJamJiggle) {
          // Corta o fluxo principal indo próximo ao fechamento antes do micro-recuo
          int nearClose = calibration_.closeAngle + (span * 10) / 100;
          servo_.writeAngle(nearClose);
          jiggleRecoilDone_ = false;
          state_ = DispenserState::JIGGLE_RELIEF;
        } else {
          servo_.writeAngle(calibration_.closeAngle);
          state_ = DispenserState::CLOSING;
        }
      }
      break;

    case DispenserState::JIGGLE_RELIEF:
      if (!jiggleRecoilDone_ && elapsed >= (Config::JIGGLE_DURATION_MS / 2)) {
        // Micro-recuo de alívio para liberar grãos presos na borda da lâmina
        int reliefAngle = calibration_.closeAngle + (span * 30) / 100;
        servo_.writeAngle(reliefAngle);
        jiggleRecoilDone_ = true;
      }
      if (elapsed >= Config::JIGGLE_DURATION_MS) {
        servo_.writeAngle(calibration_.closeAngle);
        stateStartMs_ = millis();
        state_ = DispenserState::CLOSING;
      }
      break;

    case DispenserState::CLOSING:
      if (elapsed >= Config::CLOSING_SETTLE_MS) {
        timeService_.getCurrentTimeISO(lastFeed_.timestamp, sizeof(lastFeed_.timestamp));
        lastFeed_.grams = pendingGrams_;
        strlcpy(lastFeed_.trigger, pendingTrigger_, sizeof(lastFeed_.trigger));
        lastFeed_.hasRecord = true;

        storage_.saveLastFeed(lastFeed_);
        state_ = DispenserState::IDLE;
      }
      break;

    default:
      state_ = DispenserState::IDLE;
      break;
  }
}

bool DispenserService::updateCalibration(const Calibration& newCalibration) {
  if (newCalibration.gramsPerSecond < Config::MIN_FLOW || newCalibration.gramsPerSecond > Config::MAX_FLOW) {
    return false;
  }
  if (newCalibration.openAngle < Config::MIN_ANGLE || newCalibration.openAngle > Config::MAX_ANGLE) {
    return false;
  }
  if (newCalibration.closeAngle < Config::MIN_ANGLE || newCalibration.closeAngle > Config::MAX_ANGLE) {
    return false;
  }
  if (newCalibration.openAngle == newCalibration.closeAngle) {
    return false;
  }

  calibration_ = newCalibration;
  bool saved = storage_.saveCalibration(calibration_);

  if (state_ == DispenserState::IDLE) {
    servo_.writeAngle(calibration_.closeAngle);
  }
  return saved;
}