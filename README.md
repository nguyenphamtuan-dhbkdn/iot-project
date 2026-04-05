# Thùng rác thông minh (ESP32 + MQTT + Node-RED)

Hệ thống nhúng dùng **ESP32**, cảm biến siêu âm **HC-SR04** để phát hiện tay người, **servo SG90** để mở/đóng nắp, truyền dữ liệu và nhận lệnh qua **MQTT**, và giao diện web trên **Node-RED Dashboard**.

## Hành vi

1. Khi khoảng cách nằm trong ngưỡng (mặc định ≤ 25 cm, ≥ 2 cm để lọc nhiễu gần) → **nắp mở**.
2. Sau khi không còn phát hiện gần, đếm **~3,5 giây** → **nắp đóng**.
3. Định kỳ publish **khoảng cách** và trạng thái **nắp** lên MQTT; có thể **mở/đóng từ xa** bằng topic lệnh.

## Cấu trúc thư mục

```
iot-project/
├── esp32/                 # Firmware ESP32
│   ├── main.ino
│   ├── wifi_config.h
│   ├── mqtt_config.h
│   ├── sensor.h
│   └── servo_control.h
├── node-red/
│   └── flows.json
├── diagrams/
│   ├── system.png
│   └── wiring.png
├── README.md
└── .gitignore
```

### Lưu ý Arduino IDE

Thư mục sketch **phải trùng tên file `.ino`**. Cách làm gọn:

- Đổi tên `main.ino` thành **`esp32.ino`** (giữ nguyên các file `.h` cùng thư mục), **hoặc**
- Tạo sketch mới (ví dụ `SmartBin`), copy toàn bộ file vào và đổi `main.ino` → `SmartBin.ino`.

## Phần cứng & mạch

| Thành phần    | Kết nối gợi ý (ESP32)        |
|---------------|------------------------------|
| HC-SR04 VCC   | 5 V (hoặc 3,3 V nếu module hỗ trợ) |
| HC-SR04 GND   | GND                          |
| HC-SR04 Trig  | GPIO **5**                   |
| HC-SR04 Echo  | GPIO **18** (nên **chia áp** 5 V→3,3 V nếu cảm biến xuất 5 V) |
| SG90 tín hiệu | GPIO **13** (PWM)            |
| SG90 VCC      | 5 V ngoài (ổn dòng)          |
| SG90 GND      | GND chung                    |

Chi tiết nối dây xem `diagrams/wiring.png`. Sơ đồ khối: `diagrams/system.png`.

## Thư viện Arduino

Trong **Library Manager** cài:

- **PubSubClient** (Nick O’Leary)

Board: **ESP32** (package `esp32` by Espressif trong Board Manager).

## Cấu hình

1. `esp32/wifi_config.h` — SSID và mật khẩu Wi-Fi.
2. `esp32/mqtt_config.h` — `MQTT_SERVER`, cổng, user/pass (nếu có), `MQTT_CLIENT_ID` duy nhất.

Topic mặc định (khớp `node-red/flows.json`):

| Topic               | Hướng   | Nội dung ví dụ        |
|---------------------|---------|------------------------|
| `smartbin/distance` | ESP →   | `"12.5"` hoặc `invalid` |
| `smartbin/lid`      | ESP →   | `open` / `closed` (retain) |
| `smartbin/status`   | ESP →   | `online`, `auto_open`, … |
| `smartbin/cmd`      | → ESP   | `open` / `close`       |

Broker mặc định: `broker.hivemq.com:1883` (chỉ phù hợp thử nghiệm; production nên dùng broker riêng có bảo mật).

## Node-RED

1. Cài Node-RED: https://nodered.org/docs/getting-started/
2. Trong thư mục user của Node-RED (thường `~/.node-red`), cài dashboard:

   ```bash
   npm install node-red-dashboard
   ```

3. Khởi động Node-RED, menu **Import** → chọn `node-red/flows.json` → **Deploy**.
4. Mở giao diện web: `http://localhost:1880/ui` (hoặc IP máy chạy Node-RED).

Trong flow, node **MQTT** trỏ tới cùng broker với ESP32. Nếu dùng Mosquitto local, sửa broker trong node cấu hình MQTT thành địa chỉ của bạn.

## Điều chỉnh tham số (trong `main.ino`)

- `OPEN_THRESHOLD_CM` — ngưỡng “có tay”.
- `LID_OPEN_HOLD_MS` — thời gian giữ nắp mở sau khi hết phát hiện gần.
- `MQTT_PUBLISH_INTERVAL_MS` — tần suất gửi khoảng cách.

Góc servo: `servo_control.h` (`SERVO_ANGLE_CLOSED`, `SERVO_ANGLE_OPEN`).

## Giao thức

Dự án dùng **MQTT** (TCP). **WebSocket** có thể bổ sung sau (ví dụ bridge WSS↔MQTT trên broker hoặc Node-RED) nếu môn học yêu cầu rõ WebSocket; phần hiển thị web ở đây dùng Node-RED/Dashboard qua HTTP.

## License

Dự án mẫu học tập — tùy ý sử dụng và chỉnh sửa.
