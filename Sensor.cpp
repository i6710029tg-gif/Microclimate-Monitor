#include "Sensor.h"

Sensor::Sensor(uint8_t pin, uint8_t type) : dht(pin, type) {}

// Timing
void Sensor::begin() {
  dht.begin();

  lastAttempt = millis();
  lastValid = lastAttempt;
}

// Readings - Timing and Valid Values
bool Sensor::update() {
  unsigned long current = millis();

  readings.stale = (current - lastValid) > STALE_TIMEOUT;

  if (current - lastAttempt < READ_INTERVAL) return false;
  lastAttempt = current;

  float newH = dht.readHumidity();
  float newT = dht.readTemperature();

  if (isnan(newH) || isnan(newT)) return false;

  lastValid = current;
  readings.stale = false;

  store(newT, newH);

  return true;
}

// Storing the readings in the array
void Sensor::store(float newT, float newH) {
  tBuf[nextSlot] = newT;
  hBuf[nextSlot] = newH;

  nextSlot = (nextSlot + 1) % HISTORY_SIZE;

  if (readings.samples < HISTORY_SIZE) {
    readings.samples++;
  }

// Check for new max/min
  if (isnan(readings.minT) || newT < readings.minT)
    readings.minT = newT;

  if (isnan(readings.maxT) || newT > readings.maxT)
    readings.maxT = newT;

  if (isnan(readings.minH) || newH < readings.minH)
    readings.minH = newH;

  if (isnan(readings.maxH) || newH > readings.maxH)
    readings.maxH = newH;

  readings.curT = newT;
  readings.curH = newH;

// Compute heat index
  readings.heatIndex = dht.computeHeatIndex(newT, newH, false);

  refreshAverages();
}

// Calculate averages -u Updates every reading
void Sensor::refreshAverages() {
  float sumT = 0;
  float sumH = 0;

  for (uint8_t i = 0; i < readings.samples; i++) {
    sumT += tBuf[i];
    sumH += hBuf[i];
  }

  readings.avgT = sumT / readings.samples;
  readings.avgH = sumH / readings.samples;
}

// Retrieves previous data
float Sensor::histT(uint8_t i) const {
  if (i >= readings.samples) return NAN;

  uint8_t index = (nextSlot + HISTORY_SIZE - readings.samples + i) % HISTORY_SIZE;

  return tBuf[index];
}

float Sensor::histH(uint8_t i) const {
  if (i >= readings.samples) return NAN;

  uint8_t index = (nextSlot + HISTORY_SIZE - readings.samples + i) % HISTORY_SIZE;

  return hBuf[index];
}

// Reset the max/min
void Sensor::resetMinMax() {
  readings.minT = readings.maxT = readings.curT;
  readings.minH = readings.maxH = readings.curH;
}

// Returns sensor status
const char* Sensor::status() const {
  if (readings.samples == 0) return "WAIT";
  if (readings.stale) return "STALE";

  return "OK";
}
