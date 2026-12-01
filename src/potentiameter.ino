#include "AlarmController.h"

#define RED_LED_PIN 6

AlarmController alarm(A2);

void setup() {
  Serial.begin(115200);

  alarm.begin();

  pinMode(RED_LED_PIN, OUTPUT);
}

void loop() {
  float tempC = 27.0;

  alarm.update(tempC);

  digitalWrite(RED_LED_PIN, alarm.isHot() ? HIGH : LOW);

  Serial.print("Temperature: ");
  Serial.print(tempC, 1);

  Serial.print(" | Warm: ");
  Serial.print(alarm.getWarmThreshold(), 1);

  Serial.print(" | Threshold: ");
  Serial.print(alarm.getHotThreshold(), 1);

  Serial.print(" | Status: ");

  if (alarm.isHot()) {
    Serial.println("HOT");
  }
  else if (alarm.isWarm()) {
    Serial.println("WARM");
  }
  else {
    Serial.println("GOOD");
  }

  delay(500);
}