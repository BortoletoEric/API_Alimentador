#pragma once
#include <Arduino.h>
#include <stddef.h>

class TimeService {
public:
  void begin();
  bool isSynced() const;
  bool getCurrentTimeISO(char* outBuffer, size_t bufferSize) const;
  bool getCurrentHHMM(char* outBuffer, size_t bufferSize) const;
};