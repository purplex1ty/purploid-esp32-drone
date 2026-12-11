#include <Arduino.h>

const uint8_t motor_pins[4] = { 33, 25, 26, 27 };
#define delay_time 2000

void setup() {
  for (uint8_t i = 0; i < 4; i++)
    ledcAttachChannel(motor_pins[i], 5000, 8, i);
}

void loop() {
  for (uint8_t i = 0; i < 4; i++)
    ledcWrite(motor_pins[i], 0);
  delay(delay_time);
  for (uint8_t i = 0; i < 4; i++)
    ledcWrite(motor_pins[i], 255);
  delay(delay_time);
  for (uint8_t i = 0; i < 4; i++)
    ledcWrite(motor_pins[i], 0);
  delay(delay_time);
  for (uint8_t i = 0; i < 4; i++) {
    ledcWrite(motor_pins[i], 255);
    delay(delay_time);
    ledcWrite(motor_pins[i], 0);
  }
  delay(delay_time);
  for (uint8_t speed = 0; speed < 255; speed += 25) {
    for (uint8_t i = 0; i < 4; i++)
      ledcWrite(motor_pins[i], 255);
    delay(delay_time);
  }
}
