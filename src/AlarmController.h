#pragma once
#include <Arduino.h>

class AlarmController {
public:
  AlarmController(uint8_t pin);

  void begin();
  void update(float tempC);

  float getHotThreshold();
  float getWarmThreshold();

  bool isHot();
  bool isWarm();

private:
  uint8_t potPin;

  float hotTempC = 30.0;
  float warmTempC = 25.0;

  bool alarmActive = false;
  bool warmActive = false;
};