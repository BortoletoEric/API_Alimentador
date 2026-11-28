#include "ComportaServo.h"
#include "Config.h"

void ComportaServo::begin(uint8_t pin, int initialCloseAngle) {
  ESP32PWM::allocateTimer(0);
  servo_.setPeriodHertz(50);
  servo_.attach(pin, 500, 2400);
  writeAngle(initialCloseAngle);
}

void ComportaServo::writeAngle(int angle) {
  int clamped = constrain(angle, Config::MIN_ANGLE, Config::MAX_ANGLE);
  servo_.write(clamped);
}