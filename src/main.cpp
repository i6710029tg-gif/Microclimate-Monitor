#include "MicroclimateMonitor.h"
#include <DHT.h>
#include "AlarmController.h"
#include <math.h>
#define DHTPIN 3        // DHT11 data pin
#define DHTTYPE DHT11
#define BUTTON_PIN 2
#define MODE_BUTTON_PIN 8
#define GREEN_LED_PIN 4
#define YELLOW_LED_PIN 5
#define RED_LED_PIN 6
#define BUZZER_PIN 7
#define DAYLIGHT_THRESHOLD 512
DHT dht(DHTPIN, DHTTYPE);
AlarmController alarm(A2);
// Pass false for Celsius (default) or true for Fahrenheit
MicroclimateMonitor lcd(false);
 
bool useFahrenheit = false;
bool lastButtonState = HIGH;
bool lastButtonReading = HIGH;
unsigned long lastDebounceTime = 0;
bool lastModeButtonState = HIGH;
bool lastModeButtonReading = HIGH;
unsigned long lastModeDebounceTime = 0;
uint8_t displayMode = 0;

void setup() {
  Serial.begin(115200);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(MODE_BUTTON_PIN, INPUT_PULLUP);
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(YELLOW_LED_PIN, OUTPUT);
  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  dht.begin();

  if (!lcd.begin()) {
    while (true) {
      delay(1000);
    }
  }
}

void loop() {
  bool reading = digitalRead(BUTTON_PIN);

  if (reading != lastButtonReading) {
    lastDebounceTime = millis();
    lastButtonReading = reading;
    Serial.println(reading == LOW ? "button pressed" : "button released");
  }

  if (millis() - lastDebounceTime > 30 &&
      reading != lastButtonState) {
    lastButtonState = reading;

    if (lastButtonState == LOW) {
      useFahrenheit = !useFahrenheit;
      lcd.setFahrenheit(useFahrenheit);
    }
  }

  bool modeReading = digitalRead(MODE_BUTTON_PIN);
  if (modeReading != lastModeButtonReading) {
    lastModeDebounceTime = millis();
    lastModeButtonReading = modeReading;
  }

  if (millis() - lastModeDebounceTime > 30 &&
      modeReading != lastModeButtonState) {
    lastModeButtonState = modeReading;

    if (lastModeButtonState == LOW) {
      displayMode = (displayMode + 1) % 4;
      lcd.setDisplayMode(displayMode);
    }
  }

  static unsigned long lastSensorRead = 0;
  if (millis() - lastSensorRead >= 2000) {
    lastSensorRead = millis();

    float tempC = dht.readTemperature(false);
    const float warmTempC = 25.0; // 77 F
    const float hotTempC = 30.0;  // 86 F
    const char* status = "SENSOR ERROR";

    if (!isnan(tempC)) {
      bool isWarm = tempC >= warmTempC && tempC < hotTempC;
      bool isHot = tempC >= hotTempC;

      digitalWrite(GREEN_LED_PIN, (!isWarm && !isHot) ? HIGH : LOW);
      digitalWrite(YELLOW_LED_PIN, isWarm ? HIGH : LOW);
      digitalWrite(RED_LED_PIN, isHot ? HIGH : LOW);
      status = isHot ? "HOT" : (isWarm ? "WARM" : "GOOD");

      if (isHot) {
        tone(BUZZER_PIN, 1000);
      } else {
        noTone(BUZZER_PIN);
      }
    } else {
      digitalWrite(GREEN_LED_PIN, LOW);
      digitalWrite(YELLOW_LED_PIN, LOW);
      digitalWrite(RED_LED_PIN, LOW);
      noTone(BUZZER_PIN);
    }

    float humidity = dht.readHumidity();
    int lightRaw = analogRead(A0);
    bool isDaytime = lightRaw >= DAYLIGHT_THRESHOLD;
    float heatIndexC = NAN;
    float dewPointC = NAN;

    if (!isnan(tempC) && !isnan(humidity) &&
        humidity > 0.0f && humidity <= 100.0f) {
      heatIndexC = dht.computeHeatIndex(tempC, humidity, false);
      float gamma = logf(humidity / 100.0f) +
                    (17.62f * tempC) / (243.12f + tempC);
      float denominator = 17.62f - gamma;
      if (fabsf(denominator) > 0.0001f) {
        dewPointC = (243.12f * gamma) / denominator;
      }
    }

    lcd.update(tempC, humidity, status, heatIndexC, dewPointC,
               lightRaw, isDaytime);
  }
}