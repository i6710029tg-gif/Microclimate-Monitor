#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>

class AlarmController {
public:
  explicit AlarmController(uint8_t pin) : _potPin(pin) {}

  void begin() {
    pinMode(_potPin, INPUT);
  }

  void update(float tempC) {
    const int potValue = analogRead(_potPin);
    // Hot threshold ranges from 20-40 C; warm is 5 C below hot.
    _hotTempC = 20.0f + potValue * 20.0f / 1023.0f;
    _warmTempC = _hotTempC - 5.0f;

    if (isnan(tempC)) {
      _alarmActive = false;
      _warmActive = false;
      return;
    }

    if (tempC >= _hotTempC) {
      _alarmActive = true;
    } else if (tempC <= _hotTempC - 1.0f) {
      _alarmActive = false;
    }

    _warmActive = !_alarmActive && tempC >= _warmTempC;
  }

  float getHotThreshold() const { return _hotTempC; }
  float getWarmThreshold() const { return _warmTempC; }
  bool isHot() const { return _alarmActive; }
  bool isWarm() const { return _warmActive; }

private:
  uint8_t _potPin;
  // Defaults apply until the first potentiometer reading.
  float _hotTempC = 30.0f;
  float _warmTempC = 25.0f;
  bool _alarmActive = false;
  bool _warmActive = false;
};

class MicroclimateMonitor {
public:
  static constexpr uint8_t COLS = 20;
  static constexpr uint8_t ROWS = 4;

  explicit MicroclimateMonitor(bool useFahrenheit = false)
      : _useFahrenheit(useFahrenheit), _initialized(false) {}

  bool begin() {
    Wire.begin();
    int status = _lcd.begin(COLS, ROWS);
    if (status != 0) {
      hd44780::fatalError(status);
      return false;
    }
    _lcd.backlight();
    _lcd.clear();
    _initialized = true;
    resetCache();
    drawStaticLayout();
    return true;
  }

  void setFahrenheit(bool enabled) {
    _useFahrenheit = enabled;
  }

  void setDisplayMode(uint8_t mode) {
    mode %= 4;
    if (_displayMode == mode) return;

    _displayMode = mode;
    _lastHumidity = NAN;

    if (_initialized) {
      _lcd.clear();
      _lastLayoutDrawn = false;
      drawStaticLayout();
    }
  }

  bool isFahrenheit() const { return _useFahrenheit; }

  void setBacklight(bool on) {
    if (!_initialized) return;
    if (on) {
      _lcd.backlight();
    } else {
      _lcd.noBacklight();
    }
  }

  void resetCache() {
    _lastHumidity = NAN;
    _lastLayoutDrawn = false;
  }

  void drawStaticLayout() {
    if (!_initialized) return;

    uint8_t sunIcon[8] = {
      B00100,
      B10101,
      B01110,
      B11111,
      B01110,
      B10101,
      B00100,
      B00000
    };
    uint8_t flameIcon[8] = {
      B00100,
      B00100,
      B01110,
      B01100,
      B10110,
      B10110,
      B01110,
      B00100
    };
    uint8_t moonIcon[8] = {
      B00110,
      B01100,
      B11000,
      B11000,
      B11000,
      B01100,
      B00110,
      B00000
    };
    _lcd.createChar(0, sunIcon);
    _lcd.createChar(1, flameIcon);
    _lcd.createChar(2, moonIcon);

    _lcd.setCursor(0, 0);
    if (_displayMode == 0) {
      _lcd.print("MICROCLIMATE MONITOR");
      _lcd.setCursor(0, 1);
      _lcd.print("TEMP:               ");
      _lcd.setCursor(0, 2);
      _lcd.print("HUMID:              ");
      _lcd.setCursor(0, 3);
      _lcd.print("                    ");
    } else if (_displayMode == 1) {
      _lcd.print(" SESSION MIN/MAX/AVG");
      _lcd.setCursor(0, 1);
      _lcd.print("T LOW/HIGH:         ");
      _lcd.setCursor(0, 2);
      _lcd.print("HUM LOW/HIGH:       ");
      _lcd.setCursor(0, 3);
      _lcd.print("AVG TEMP/HUM:       ");
    } else if (_displayMode == 2) {
      _lcd.print(" FEELS LIKE / DEWPT ");
      _lcd.setCursor(0, 1);
      _lcd.print("HEAT INDEX:         ");
      _lcd.setCursor(0, 2);
      _lcd.print("DEW POINT:          ");
      _lcd.setCursor(0, 3);
      _lcd.print("HUMIDITY:           ");
    } else {
      _lcd.print(" LIGHT / DAY-NIGHT  ");
      _lcd.setCursor(0, 1);
      _lcd.print("LIGHT ADC:          ");
      _lcd.setCursor(0, 2);
      _lcd.print("                    ");
      _lcd.setCursor(0, 3);
      _lcd.print("RAW RANGE: 0-1023   ");
    }
    _lastLayoutDrawn = true;
  }

  void update(float tempC, float humidityPct, const char* status = "OK",
              float heatIndexC = NAN, float dewPointC = NAN,
              int lightRaw = 0, bool isDaytime = true) {
    if (!_initialized) return;
    // Temperature minimum and maximum
    if (!isnan(tempC)) {
      if (isnan(_minTempC) || tempC < _minTempC) _minTempC = tempC;
      if (isnan(_maxTempC) || tempC > _maxTempC) _maxTempC = tempC;
    }
    // Humidity minimum an maximum
    if (!isnan(humidityPct)) {
      if (isnan(_minHumidity) || humidityPct < _minHumidity) {
        _minHumidity = humidityPct;
      }
      if (isnan(_maxHumidity) || humidityPct > _maxHumidity) {
        _maxHumidity = humidityPct;
      }
    }
    // Saves readings to history
    if (!isnan(tempC) && !isnan(humidityPct) &&
        humidityPct >= 0.0f && humidityPct <= 100.0f) {
      _tempHistory[_nextHistorySlot] = tempC;
      _humidityHistory[_nextHistorySlot] = humidityPct;
      _nextHistorySlot = (_nextHistorySlot + 1) % HISTORY_SIZE;
      if (_historySamples < HISTORY_SIZE) {
        ++_historySamples;
      }
      // Calculate averages from history
      float tempSum = 0.0f;
      float humiditySum = 0.0f;
      for (uint8_t i = 0; i < _historySamples; ++i) {
        tempSum += _tempHistory[i];
        humiditySum += _humidityHistory[i];
      }
      _averageTempC = tempSum / _historySamples;
      _averageHumidity = humiditySum / _historySamples;
    }

    if (!_lastLayoutDrawn) {
      drawStaticLayout();
    }

    if (_displayMode == 1) {
      drawExtremes();
      return;
    }
    if (_displayMode == 2) {
      drawDerivedReadings(heatIndexC, dewPointC, humidityPct);
      return;
    }
    if (_displayMode == 3) {
      drawAuxReadings(lightRaw, isDaytime);
      return;
    }

    drawLiveTemperature(tempC, status);

    // Update humidity row if changed by at least 0.05 %RH
    if (isnan(humidityPct) || isnan(_lastHumidity) ||
      fabsf(humidityPct - _lastHumidity) >= 0.05f) {
      _lastHumidity = humidityPct;
      char line[COLS + 1];
      char numBuf[10];

      if (isnan(humidityPct)) {
        snprintf(line, sizeof(line), "HUMID: --.- %%RH     ");
      } else {
        dtostrf(humidityPct, 5, 1, numBuf);
        snprintf(line, sizeof(line), "HUMID:%s %%RH      ", numBuf);
      }
      writeRow(2, line);
    }
  }

  hd44780_I2Cexp& raw() { return _lcd; }

private:
  void drawLiveTemperature(float tempC, const char* status) {
    char line[COLS + 1];
    char numBuf[10];

    if (isnan(tempC)) {
      snprintf(line, sizeof(line), "TEMP:--.- %c%c",
               static_cast<char>(0xDF), _useFahrenheit ? 'F' : 'C');
    } else {
      float displayTemp = _useFahrenheit ? (tempC * 1.8f + 32.0f) : tempC;
      dtostrf(displayTemp, 5, 1, numBuf);
      snprintf(line, sizeof(line), "TEMP:%s %c%c",
               numBuf, static_cast<char>(0xDF), _useFahrenheit ? 'F' : 'C');
    }

    writeRow(1, line);
    uint8_t iconColumn = strlen(line) + 1;
    if (status != nullptr) {
      if (strcmp(status, "GOOD") == 0) {
        _lcd.setCursor(iconColumn, 1);
        _lcd.print(":)");
      } else if (strcmp(status, "WARM") == 0) {
        _lcd.setCursor(iconColumn, 1);
        _lcd.write((uint8_t)0);
      } else if (strcmp(status, "HOT") == 0) {
        _lcd.setCursor(iconColumn, 1);
        _lcd.write((uint8_t)1);
      }
    }
  }

  void writeTemperatureRow(uint8_t row, const char* label, float tempC) {
    char value[12];
    char numBuf[10];
    char line[COLS + 1];

    if (isnan(tempC)) {
      snprintf(value, sizeof(value), "--.- %c%c",
               static_cast<char>(0xDF), _useFahrenheit ? 'F' : 'C');
    } else {
      float displayTemp = _useFahrenheit ? (tempC * 1.8f + 32.0f) : tempC;
      dtostrf(displayTemp, 5, 1, numBuf);
      snprintf(value, sizeof(value), "%s %c%c",
               numBuf, static_cast<char>(0xDF), _useFahrenheit ? 'F' : 'C');
    }

    snprintf(line, sizeof(line), "%s:%s", label, value);
    writeRow(row, line);
  }

  void drawExtremes() {
    char line[COLS + 1];
    char minTemp[8];
    char maxTemp[8];
    char averageTemp[8];
    char minHumidity[6];
    char maxHumidity[6];
    char averageHumidity[6];
    char temperaturePlaceholder[] = "--.-";
    char humidityPlaceholder[] = "---";

    if (isnan(_minTempC)) {
      strcpy(minTemp, temperaturePlaceholder);
    } else {
      float value = _useFahrenheit ? (_minTempC * 1.8f + 32.0f) : _minTempC;
      dtostrf(value, 5, 1, minTemp);
    }
    if (isnan(_maxTempC)) {
      strcpy(maxTemp, temperaturePlaceholder);
    } else {
      float value = _useFahrenheit ? (_maxTempC * 1.8f + 32.0f) : _maxTempC;
      dtostrf(value, 5, 1, maxTemp);
    }
    snprintf(line, sizeof(line), "TLO:%s THI:%s%c", minTemp, maxTemp,
             _useFahrenheit ? 'F' : 'C');
    writeRow(1, line);

    if (isnan(_minHumidity)) {
      strcpy(minHumidity, humidityPlaceholder);
    } else {
      dtostrf(_minHumidity, 3, 0, minHumidity);
    }
    if (isnan(_maxHumidity)) {
      strcpy(maxHumidity, humidityPlaceholder);
    } else {
      dtostrf(_maxHumidity, 3, 0, maxHumidity);
    }
    snprintf(line, sizeof(line), "HLO:%s%% HHI:%s%%",
             minHumidity, maxHumidity);
    writeRow(2, line);

    if (isnan(_averageTempC)) {
      strcpy(averageTemp, temperaturePlaceholder);
    } else {
      float value = _useFahrenheit
          ? (_averageTempC * 1.8f + 32.0f) : _averageTempC;
      dtostrf(value, 5, 1, averageTemp);
    }
    if (isnan(_averageHumidity)) {
      strcpy(averageHumidity, humidityPlaceholder);
    } else {
      dtostrf(_averageHumidity, 3, 0, averageHumidity);
    }
    snprintf(line, sizeof(line), "AVG T:%s%c H:%s%%", averageTemp,
             _useFahrenheit ? 'F' : 'C', averageHumidity);
    writeRow(3, line);
  }

  void drawDerivedReadings(float heatIndexC, float dewPointC,
                           float humidityPct) {
    writeTemperatureRow(1, "HEAT INDEX", heatIndexC);
    writeTemperatureRow(2, "DEW POINT", dewPointC);

    char line[COLS + 1];
    if (isnan(humidityPct)) {
      snprintf(line, sizeof(line), "HUMIDITY: --.-%%RH");
    } else {
      char numBuf[10];
      dtostrf(humidityPct, 5, 1, numBuf);
      snprintf(line, sizeof(line), "HUMIDITY:%s%%RH", numBuf);
    }
    writeRow(3, line);
  }

  void drawAuxReadings(int lightRaw, bool isDaytime) {
    char line[COLS + 1];
    snprintf(line, sizeof(line), "LIGHT ADC: %4d", lightRaw);
    writeRow(1, line);
    writeRow(2, isDaytime ? " DAYTIME" : " NIGHTTIME");
    _lcd.setCursor(0, 2);
    _lcd.write(isDaytime ? (uint8_t)0 : (uint8_t)2);
  }

  void writeRow(uint8_t row, const char* text) {
    if (row >= ROWS) return;
    char padded[COLS + 1];
    size_t len = strlen(text);
    for (size_t i = 0; i < COLS; ++i) {
      padded[i] = (i < len) ? text[i] : ' ';
    }
    padded[COLS] = '\0';

    _lcd.setCursor(0, row);
    _lcd.print(padded);
  }

  hd44780_I2Cexp _lcd;
  bool _useFahrenheit;
  bool _initialized;
  uint8_t _displayMode = 0;
  bool _lastLayoutDrawn = false;
  float _lastHumidity = NAN;
  float _minTempC = NAN;
  float _maxTempC = NAN;
  float _minHumidity = NAN;
  float _maxHumidity = NAN;
  static constexpr uint8_t HISTORY_SIZE = 10;
  float _tempHistory[HISTORY_SIZE] = {};
  float _humidityHistory[HISTORY_SIZE] = {};
  uint8_t _nextHistorySlot = 0;
  uint8_t _historySamples = 0;
  float _averageTempC = NAN;
  float _averageHumidity = NAN;
};