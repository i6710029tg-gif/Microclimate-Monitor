#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>

class TempHumidityLcd2004 {
public:
  static constexpr uint8_t COLS = 20;
  static constexpr uint8_t ROWS = 4;

  explicit TempHumidityLcd2004(bool useFahrenheit = false)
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
    if (_useFahrenheit != enabled) {
      _useFahrenheit = enabled;
      _lastTemp = NAN; // Force temperature line refresh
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
    _lastTemp = NAN;
    _lastHumidity = NAN;
    _lastStatus = "";
    _lastLayoutDrawn = false;
  }

  void drawStaticLayout() {
    if (!_initialized) return;
    _lcd.setCursor(0, 0);
    _lcd.print("  ENV MONITOR 20x04 ");

    _lcd.setCursor(0, 1);
    _lcd.print("Temp:               ");

    _lcd.setCursor(0, 2);
    _lcd.print("Hum :               ");

    _lcd.setCursor(0, 3);
    _lcd.print("Status: OK          ");

    _lastLayoutDrawn = true;
  }

  void update(float tempC, float humidityPct, const char* status = "OK") {
    if (!_initialized) return;
    if (!_lastLayoutDrawn) {
      drawStaticLayout();
    }

    // Update temperature row if changed by at least 0.05 units
    if (isnan(_lastTemp) || fabsf(tempC - _lastTemp) >= 0.05f) {
      _lastTemp = tempC;
      char line[COLS + 1];
      char numBuf[10];

      if (isnan(tempC)) {
        snprintf(line, sizeof(line), "Temp: --.- %c%c       ",
                 static_cast<char>(0xDF), _useFahrenheit ? 'F' : 'C');
      } else {
        float displayTemp = _useFahrenheit ? (tempC * 1.8f + 32.0f) : tempC;
        dtostrf(displayTemp, 5, 1, numBuf);
        // 0xDF is the degree symbol (°) in standard HD44780 A00 character ROM
        snprintf(line, sizeof(line), "Temp:%s %c%c      ",
                 numBuf, static_cast<char>(0xDF), _useFahrenheit ? 'F' : 'C');
      }
      writeRow(1, line);
    }

    // Update humidity row if changed by at least 0.05 %RH
    if (isnan(_lastHumidity) || fabsf(humidityPct - _lastHumidity) >= 0.05f) {
      _lastHumidity = humidityPct;
      char line[COLS + 1];
      char numBuf[10];

      if (isnan(humidityPct)) {
        snprintf(line, sizeof(line), "Hum : --.- %%        ");
      } else {
        dtostrf(humidityPct, 5, 1, numBuf);
        snprintf(line, sizeof(line), "Hum :%s %%RH       ", numBuf);
      }
      writeRow(2, line);
    }

    // Update status row if text changed
    String statusStr = (status != nullptr) ? String(status) : String("");
    if (statusStr != _lastStatus) {
      _lastStatus = statusStr;
      char line[COLS + 1];
      snprintf(line, sizeof(line), "Status: %-12s", statusStr.c_str());
      writeRow(3, line);
    }
  }

  hd44780_I2Cexp& raw() { return _lcd; }

private:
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
  bool _lastLayoutDrawn = false;
  float _lastTemp = NAN;
  float _lastHumidity = NAN;
  String _lastStatus = "";
};
