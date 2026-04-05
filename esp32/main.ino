/*
 * Thùng rác thông minh — ESP32
 * HC-SR04 phát hiện tay → mở nắp (servo SG90); sau vài giây → đóng.
 * MQTT: publish khoảng cách / trạng thái nắp; subscribe lệnh từ xa.
 */
#include <WiFi.h>
#include <cstring>
#include <cctype>
#include <PubSubClient.h>
#include "wifi_config.h"
#include "mqtt_config.h"
#include "sensor.h"
#include "servo_control.h"  // Uncomment để sử dụng servo thực

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

// Ngưỡng phát hiện (cm): nhỏ hơn hoặc bằng → coi như có tay.
const float OPEN_THRESHOLD_CM = 25.0f;
// Thời gian giữ nắp mở sau khi không còn phát hiện gần (ms).
const unsigned long LID_OPEN_HOLD_MS = 3500;
// Chu kỳ publish MQTT tối thiểu (ms).
const unsigned long MQTT_PUBLISH_INTERVAL_MS = 500;

bool lidOpen = false;
unsigned long lidOpenUntilMs = 0;
unsigned long lastPublishMs = 0;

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
    Serial.println("Servo: OPEN");  // Giữ nguyên log
    servoOpen();  // Thêm lệnh điều khiển servo
    mqtt.publish(MQTT_TOPIC_LID, "open", true);
    mqtt.publish(MQTT_TOPIC_STATUS, "remote_open", false);
  } else if (strcmp(buf, "close") == 0) {
    lidOpen = false;
    Serial.println("Servo: CLOSE");  // Giữ nguyên log
    servoClose();  // Thêm lệnh điều khiển servo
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
  const unsigned long now = millis();

  const bool near =
      (cm >= 2.0f && cm <= OPEN_THRESHOLD_CM);

  if (near) {
    if (!lidOpen) {
      lidOpen = true;
      Serial.println("Servo: OPEN");  // Giữ nguyên log
      servoOpen();  // Thêm lệnh điều khiển servo
      mqtt.publish(MQTT_TOPIC_LID, "open", true);
      mqtt.publish(MQTT_TOPIC_STATUS, "auto_open", false);
    }
    lidOpenUntilMs = now + LID_OPEN_HOLD_MS;
  } else if (lidOpen && now >= lidOpenUntilMs) {
    lidOpen = false;
    Serial.println("Servo: CLOSE");  // Giữ nguyên log
    servoClose();  // Thêm lệnh điều khiển servo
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
