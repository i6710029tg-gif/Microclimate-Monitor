#pragma once

#include <Arduino.h>
#include <DHT.h>
#include <math.h>

// Define constants
constexpr uint8_t HISTORY_SIZE = 10;

constexpr unsigned long READ_INTERVAL = 2000;
constexpr unsigned long STALE_TIMEOUT = 10000;

// Initialize Variables
struct SensorData {
  float curT = NAN;
  float curH = NAN;

  float avgT = NAN;
  float avgH = NAN;

  float minT = NAN;
  float maxT = NAN;
  float minH = NAN;
  float maxH = NAN;

  float heatIndex = NAN;

  uint8_t samples = 0;
  bool stale = false;

// Checks if data is usable
  bool ok() const {
    return samples > 0 && !stale;
  }
};

class Sensor {
public:
  Sensor(uint8_t pin, uint8_t type);

  void begin();
  bool update();

  const SensorData& data() const {
    return readings;
  }

  const char* status() const;

  float histT(uint8_t i) const;
  float histH(uint8_t i) const;

  void resetMinMax();

// Convert to Farenheit
  static float toF(float celsius) {
    return celsius * 9.0f / 5.0f + 32.0f;
  }

private:
  void store(float newT, float newH);
  void refreshAverages();

  DHT dht;

  unsigned long lastAttempt = 0;
  unsigned long lastValid = 0;

  float tBuf[HISTORY_SIZE];
  float hBuf[HISTORY_SIZE];

  uint8_t nextSlot = 0;

  SensorData readings;
};
