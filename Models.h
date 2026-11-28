#pragma once
#include <stdint.h>
#include <stddef.h>

struct Schedule {
  int id;
  char label[31];
  char time[6]; // Formato "HH:MM\0"
  int grams;
  bool enabled;
};

struct Calibration {
  float gramsPerSecond;
  int openAngle;
  int closeAngle;
  bool antiJamJiggle;
};

struct FeedRecord {
  char timestamp[30]; // Formato "YYYY-MM-DDTHH:MM:SS-03:00\0"
  int grams;
  char trigger[10];   // "MANUAL" ou "SCHEDULE"
  bool hasRecord;
};

enum class DispenserState : uint8_t {
  IDLE,
  OPEN_DISPENSING,
  JIGGLE_RELIEF,
  CLOSING
};

enum class DispenseResult : uint8_t {
  OK,
  BUSY,
  INVALID_GRAMS
};