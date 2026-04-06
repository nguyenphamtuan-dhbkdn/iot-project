# Thùng rác thông minh (ESP32 + MQTT + Node-RED)

Hệ thống nhúng dùng **ESP32**, cảm biến siêu âm **HC-SR04** để phát hiện tay người, **servo SG90** để mở/đóng nắp, truyền dữ liệu và nhận lệnh qua **MQTT**, và giao diện web trên **Node-RED Dashboard**.

## Hành vi

1. Khi khoảng cách nằm trong ngưỡng (mặc định ≤ 25 cm, ≥ 2 cm để lọc nhiễu gần) → **nắp mở**.
2. Sau khi không còn phát hiện gần, đếm **~3,5 giây** → **nắp đóng**.
3. Định kỳ publish **khoảng cách** (mặc định **mỗi 1 giây**) và trạng thái **nắp** lên MQTT; có thể **mở/đóng từ xa** bằng topic lệnh.

### Serial Monitor (log chi tiết)

Sau khi Wi-Fi kết nối, firmware đồng bộ **NTP** (UTC+7) và in thời gian địa phương. Mỗi lần servo đổi trạng thái có dòng cố định và các dòng chi tiết:

- `Servo: OPEN` / `Servo: CLOSE`
- Dòng tiếp theo: **thời gian** (`YYYY-MM-DD HH:MM:SS`), **uptime** (`millis`), **lý do** (`auto_sensor`, `auto_timeout`, `remote_cmd`), **khoảng cách** gần nhất (cm).
- Khi **mở** nắp do cảm biến mà khoảng cách **dưới 20 cm**, thêm dòng `[DETECT] vat gan < 20 cm` để gắn với cột mốc trên biểu đồ Node-RED.

### Node-RED — biểu đồ đường

Trong **Dashboard** (`/ui`), nhóm **Biểu đồ khoảng cách** vẽ đường theo thời gian thực (mẫu theo chu kỳ MQTT ~1 Hz):

- **Đỏ** (`lid_closed`): khoảng cách khi **nắp đóng**.
- **Xanh** (`lid_open`): khi **nắp mở**.
- **Cam** (`detect_lt20`): điểm khi **2 cm ≤ khoảng cách < 20 cm** (phát hiện vật gần).

Luồng **Chart** gửi **ba tin MQTT liên tiếp** (mỗi tin một `msg.topic`), đúng [hướng dẫn node-red-dashboard](https://github.com/node-red/node-red-dashboard/blob/master/Charts.md) cho nhiều đường. Không dùng `msg.payload` là mảng có phần tử đầu là `null` — sẽ gây lỗi `hasOwnProperty` trên `ui_chart`.

Trạng thái nắp được lưu trong luồng từ topic retain `smartbin/lid` (node **Lưu trạng thái nắp**).

### Node-RED — nhật ký đóng/mở theo thời gian thực

Mỗi lần nắp **OPEN** hoặc **CLOSE**, ESP32 gửi một tin JSON (không retain) lên topic **`smartbin/lid_log`**, ví dụ:

`{"ts":"2026-04-05 22:16:30","action":"OPEN","reason":"auto_sensor","distance_cm":4.9}`

Trường **`ts`** lấy từ **NTP** (cùng mốc thời gian với Serial). Nếu chưa đồng bộ giờ, firmware dùng nhãn dạng `uptime_…_ms`.

Trong Dashboard, nhóm **Nhật ký đóng/mở nắp** hiển thị các dòng mới nhất **ở trên cùng** (tối đa 50 dòng). Cần **Import lại** `flows.json` và **Deploy** sau khi cập nhật.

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
| `smartbin/lid_log`  | ESP →   | JSON: `ts`, `action` (OPEN/CLOSE), `reason`, `distance_cm` |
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
