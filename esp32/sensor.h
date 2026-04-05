#ifndef SENSOR_H
#define SENSOR_H

#include <Arduino.h>

#ifndef HCSR04_TRIG_PIN
#define HCSR04_TRIG_PIN 5
#endif
#ifndef HCSR04_ECHO_PIN
#define HCSR04_ECHO_PIN 18
#endif

// Giới hạn đo (micro giây); tránh treo khi không có phản hồi.
#ifndef HCSR04_TIMEOUT_US
#define HCSR04_TIMEOUT_US 30000UL
#endif

inline void sensorSetup() {
  pinMode(HCSR04_TRIG_PIN, OUTPUT);
  pinMode(HCSR04_ECHO_PIN, INPUT);
  digitalWrite(HCSR04_TRIG_PIN, LOW);
}

// Trả về khoảng cách (cm); < 0 nếu lỗi / không đo được.
inline float readDistanceCm() {
  digitalWrite(HCSR04_TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(HCSR04_TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(HCSR04_TRIG_PIN, LOW);

  const unsigned long duration = pulseIn(HCSR04_ECHO_PIN, HIGH, HCSR04_TIMEOUT_US);
  if (duration == 0) {
    return -1.0f;
  }
  // Tốc độ âm thanh ~343 m/s → cm/us * 2 (đi-về)
  return (duration * 0.0343f) / 2.0f;
}

#endif
