/*
 * Thùng rác thông minh — ESP32
 * HC-SR04 phát hiện tay → mở nắp (servo SG90); sau vài giây → đóng.
 * MQTT: publish khoảng cách / trạng thái nắp; subscribe lệnh từ xa.
 */
#include <WiFi.h>
#include <time.h>
#include <cstring>
#include <cctype>
#include <PubSubClient.h>
#include "wifi_config.h"
#include "mqtt_config.h"
#include "sensor.h"
#include "servo_control.h"

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

// Ngưỡng phát hiện (cm): nhỏ hơn hoặc bằng → coi như có tay.
const float OPEN_THRESHOLD_CM = 25.0f;
// Cột mốc / gợi ý đồ thị Node-RED: vật gần dưới 20 cm.
const float DETECTION_MARKER_CM = 20.0f;
// Thời gian giữ nắp mở sau khi không còn phát hiện gần (ms).
const unsigned long LID_OPEN_HOLD_MS = 3500;
// Publish MQTT & mẫu biểu đồ: mỗi 1 giây.
const unsigned long MQTT_PUBLISH_INTERVAL_MS = 1000;

#ifndef NTP_SERVER_1
#define NTP_SERVER_1 "pool.ntp.org"
#endif
#ifndef NTP_SERVER_2
#define NTP_SERVER_2 "time.nist.gov"
#endif
// Giờ địa phương (VN: UTC+7, không DST).
#ifndef NTP_GMT_OFFSET_SEC
#define NTP_GMT_OFFSET_SEC (7 * 3600)
#endif
#ifndef NTP_DAYLIGHT_OFFSET_SEC
#define NTP_DAYLIGHT_OFFSET_SEC 0
#endif

bool lidOpen = false;
unsigned long lidOpenUntilMs = 0;
unsigned long lastPublishMs = 0;
float lastDistanceCm = -1.0f;

void syncNtpTime() {
  configTime(NTP_GMT_OFFSET_SEC, NTP_DAYLIGHT_OFFSET_SEC, NTP_SERVER_1, NTP_SERVER_2);
  struct tm timeinfo;
  int retries = 0;
  while (!getLocalTime(&timeinfo) && retries < 25) {
    delay(400);
    retries++;
  }
}

void printSerialTimestamp() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.print(F("[time chua dong bo] "));
    return;
  }
  char buf[28];
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &timeinfo);
  Serial.print(buf);
}

void publishLidEventMqtt(const char *action, const char *reason) {
  if (!mqtt.connected()) {
    return;
  }
  char ts[28];
  struct tm ti;
  if (!getLocalTime(&ti)) {
    snprintf(ts, sizeof(ts), "uptime_%lu_ms", millis());
  } else {
    strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &ti);
  }
  char json[220];
  if (lastDistanceCm >= 0) {
    snprintf(json, sizeof(json),
             "{\"ts\":\"%s\",\"action\":\"%s\",\"reason\":\"%s\",\"distance_cm\":%.1f}",
             ts, action, reason, lastDistanceCm);
  } else {
    snprintf(json, sizeof(json),
             "{\"ts\":\"%s\",\"action\":\"%s\",\"reason\":\"%s\",\"distance_cm\":null}",
             ts, action, reason);
  }
  mqtt.publish(MQTT_TOPIC_LID_LOG, json, false);
}

void logServoOpen(const char *reason) {
  Serial.println(F("Servo: OPEN"));
  Serial.print(F("  "));
  printSerialTimestamp();
  Serial.print(F(" | uptime_ms="));
  Serial.print(millis());
  Serial.print(F(" | reason="));
  Serial.print(reason);
  Serial.print(F(" | distance_cm="));
  if (lastDistanceCm >= 0) {
    Serial.println(lastDistanceCm, 1);
  } else {
    Serial.println(F("invalid"));
  }
  publishLidEventMqtt("OPEN", reason);
  if (lastDistanceCm >= 2.0f && lastDistanceCm < DETECTION_MARKER_CM) {
    Serial.print(F("  [DETECT] vat gan < "));
    Serial.print(DETECTION_MARKER_CM, 0);
    Serial.print(F(" cm (khoang_cach="));
    Serial.print(lastDistanceCm, 1);
    Serial.println(F(" cm)"));
  }
}

void logServoClose(const char *reason) {
  Serial.println(F("Servo: CLOSE"));
  Serial.print(F("  "));
  printSerialTimestamp();
  Serial.print(F(" | uptime_ms="));
  Serial.print(millis());
  Serial.print(F(" | reason="));
  Serial.print(reason);
  Serial.print(F(" | distance_cm="));
  if (lastDistanceCm >= 0) {
    Serial.println(lastDistanceCm, 1);
  } else {
    Serial.println(F("invalid"));
  }
  publishLidEventMqtt("CLOSE", reason);
}

void mqttCallback(char *topic, byte *payload, unsigned int length) {
  if (strcmp(topic, MQTT_TOPIC_CMD) != 0) {
    return;
  }
  char buf[32];
  if (length >= sizeof(buf)) {
    length = sizeof(buf) - 1;
  }
  memcpy(buf, payload, length);
  buf[length] = '\0';
  for (size_t i = 0; buf[i]; i++) {
    buf[i] = static_cast<char>(tolower(static_cast<unsigned char>(buf[i])));
  }
  if (strcmp(buf, "open") == 0) {
    lidOpen = true;
    lidOpenUntilMs = millis() + LID_OPEN_HOLD_MS;
    logServoOpen("remote_cmd");
    servoOpen();
    mqtt.publish(MQTT_TOPIC_LID, "open", true);
    mqtt.publish(MQTT_TOPIC_STATUS, "remote_open", false);
  } else if (strcmp(buf, "close") == 0) {
    lidOpen = false;
    logServoClose("remote_cmd");
    servoClose();
    mqtt.publish(MQTT_TOPIC_LID, "closed", true);
    mqtt.publish(MQTT_TOPIC_STATUS, "remote_close", false);
  }
}

bool wifiConnect() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  const unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000UL) {
    delay(250);
  }
  return WiFi.status() == WL_CONNECTED;
}

bool mqttReconnect() {
  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }
  const bool hasUser = (strlen(MQTT_USER) > 0);
  if (hasUser) {
    if (!mqtt.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS)) {
      return false;
    }
  } else {
    if (!mqtt.connect(MQTT_CLIENT_ID)) {
      return false;
    }
  }
  mqtt.subscribe(MQTT_TOPIC_CMD);
  mqtt.publish(MQTT_TOPIC_STATUS, "online", true);
  mqtt.publish(MQTT_TOPIC_LID, lidOpen ? "open" : "closed", true);
  return true;
}

void setup() {
  Serial.begin(115200);
  sensorSetup();
  servoSetup();  // Uncomment để khởi tạo servo
  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  mqtt.setCallback(mqttCallback);

  if (!wifiConnect()) {
    Serial.println(F("[WiFi] Ket noi that bai. Kiem tra wifi_config.h"));
    return;
  }
  Serial.print(F("[WiFi] IP: "));
  Serial.println(WiFi.localIP());

  syncNtpTime();
  Serial.print(F("[NTP] Gio dia phuong: "));
  printSerialTimestamp();
  Serial.println();

  if (!mqttReconnect()) {
    Serial.println(F("[MQTT] Ket noi that bai. Kiem tra broker va mang."));
  } else {
    Serial.println(F("[MQTT] Da ket noi."));
  }
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    wifiConnect();
  }

  if (!mqtt.connected()) {
    static unsigned long lastTry = 0;
    if (millis() - lastTry > 3000UL) {
      lastTry = millis();
      mqttReconnect();
    }
  } else {
    mqtt.loop();
  }

  const float cm = readDistanceCm();
  if (cm >= 0) {
    lastDistanceCm = cm;
  }
  const unsigned long now = millis();

  const bool near =
      (cm >= 2.0f && cm <= OPEN_THRESHOLD_CM);

  if (near) {
    if (!lidOpen) {
      lidOpen = true;
      logServoOpen("auto_sensor");
      servoOpen();
      mqtt.publish(MQTT_TOPIC_LID, "open", true);
      mqtt.publish(MQTT_TOPIC_STATUS, "auto_open", false);
    }
    lidOpenUntilMs = now + LID_OPEN_HOLD_MS;
  } else if (lidOpen && now >= lidOpenUntilMs) {
    lidOpen = false;
    logServoClose("auto_timeout");
    servoClose();
    mqtt.publish(MQTT_TOPIC_LID, "closed", true);
    mqtt.publish(MQTT_TOPIC_STATUS, "auto_close", false);
  }

  if (mqtt.connected() && (now - lastPublishMs >= MQTT_PUBLISH_INTERVAL_MS)) {
    lastPublishMs = now;
    if (cm >= 0) {
      char payload[24];
      snprintf(payload, sizeof(payload), "%.1f", cm);
      mqtt.publish(MQTT_TOPIC_DISTANCE, payload, false);
    } else {
      mqtt.publish(MQTT_TOPIC_DISTANCE, "invalid", false);
    }
  }

  delay(30);
}
