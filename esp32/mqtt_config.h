#ifndef MQTT_CONFIG_H
#define MQTT_CONFIG_H

// Broker MQTT (ví dụ: Mosquitto local, HiveMQ public, hoặc EMQX Cloud).
#define MQTT_SERVER "broker.hivemq.com"
#define MQTT_PORT 1883

// Để trống nếu broker không yêu cầu xác thực.
#define MQTT_USER ""
#define MQTT_PASS ""

// ID duy nhất trên broker (đổi khi có nhiều thiết bị).
#define MQTT_CLIENT_ID "esp32_smartbin_001"

// Tiền tố topic — khớp với Node-RED flows.json
#define MQTT_TOPIC_DISTANCE "smartbin/distance"
#define MQTT_TOPIC_LID "smartbin/lid"
#define MQTT_TOPIC_STATUS "smartbin/status"
#define MQTT_TOPIC_CMD "smartbin/cmd"
// Mỗi lần đóng/mở nắp: JSON có thời gian thực (NTP) — hiển thị trên Node-RED.
#define MQTT_TOPIC_LID_LOG "smartbin/lid_log"

#endif
