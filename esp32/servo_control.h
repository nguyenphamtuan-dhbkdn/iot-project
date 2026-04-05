#ifndef SERVO_CONTROL_H
#define SERVO_CONTROL_H

#include <Arduino.h>

#ifndef SERVO_PWM_PIN
#define SERVO_PWM_PIN 13
#endif

#ifndef SERVO_LEDC_CHANNEL
#define SERVO_LEDC_CHANNEL 0
#endif

#ifndef SERVO_LEDC_FREQ_HZ
#define SERVO_LEDC_FREQ_HZ 50
#endif

#ifndef SERVO_LEDC_RES_BITS
#define SERVO_LEDC_RES_BITS 14
#endif

// Góc đóng/mở nắp (tùy lắp cơ khí — chỉnh thực tế).
#ifndef SERVO_ANGLE_CLOSED
#define SERVO_ANGLE_CLOSED 0
#endif
#ifndef SERVO_ANGLE_OPEN
#define SERVO_ANGLE_OPEN 90
#endif

static inline uint32_t angleToDuty(int angle) {
  angle = constrain(angle, 0, 180);
  const uint32_t maxDuty = (1UL << SERVO_LEDC_RES_BITS) - 1;
  // Xấp xỉ xung 0,5 ms – 2,5 ms trong chu kỳ 20 ms (50 Hz).
  const uint32_t minUs = 500;
  const uint32_t maxUs = 2500;
  const uint32_t pulseUs = map(angle, 0, 180, minUs, maxUs);
  return (pulseUs * maxDuty) / 20000UL;
}

inline void servoSetup() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcAttach(SERVO_PWM_PIN, static_cast<double>(SERVO_LEDC_FREQ_HZ),
             static_cast<uint8_t>(SERVO_LEDC_RES_BITS));
  ledcWrite(SERVO_PWM_PIN, angleToDuty(SERVO_ANGLE_CLOSED));
#else
  ledcSetup(SERVO_LEDC_CHANNEL, SERVO_LEDC_FREQ_HZ, SERVO_LEDC_RES_BITS);
  ledcAttachPin(SERVO_PWM_PIN, SERVO_LEDC_CHANNEL);
  ledcWrite(SERVO_LEDC_CHANNEL, angleToDuty(SERVO_ANGLE_CLOSED));
#endif
}

inline void servoWriteAngle(int angle) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcWrite(SERVO_PWM_PIN, angleToDuty(angle));
#else
  ledcWrite(SERVO_LEDC_CHANNEL, angleToDuty(angle));
#endif
}

inline void servoOpen() {
  servoWriteAngle(SERVO_ANGLE_OPEN);
}

inline void servoClose() {
  servoWriteAngle(SERVO_ANGLE_CLOSED);
}

#endif
