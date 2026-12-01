#include "AlarmController.h"
#include <math.h>

AlarmController::AlarmController(uint8_t pin) {
  potPin = pin;
}

void AlarmController::begin() {
  pinMode(potPin, INPUT);
}

void AlarmController::update(float tempC) {
  int potValue = analogRead(potPin);

  // Adjustable temperature threshold
  hotTempC = 20.0f + potValue * 20.0f / 1023.0f;
  warmTempC = hotTempC - 5.0f;

  // Sensor error handling
  if (isnan(tempC)) {
    alarmActive = false;
    warmActive = false;
    return;
  }

  // Hysteresis control
  if (tempC >= hotTempC) {
    alarmActive = true;
  }
  else if (tempC <= hotTempC - 1.0f) {
    alarmActive = false;
  }

  warmActive = !alarmActive && tempC >= warmTempC;
}

float AlarmController::getHotThreshold() {
  return hotTempC;
}

float AlarmController::getWarmThreshold() {
  return warmTempC;
}

bool AlarmController::isHot() {
  return alarmActive;
}

bool AlarmController::isWarm() {
  return warmActive;
}