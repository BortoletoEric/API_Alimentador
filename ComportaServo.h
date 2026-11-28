#pragma once
#include <Arduino.h>
#include <ESP32Servo.h>

class ComportaServo {
public:
  void begin(uint8_t pin, int initialCloseAngle);
  void writeAngle(int angle);

private:
  Servo servo_;
};