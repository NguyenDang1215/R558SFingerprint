# R558S Fingerprint Arduino / ESP32 Library

Thư viện Arduino/ESP32 dùng cho **cảm biến vân tay R558S (R558-S)**.  
Thư viện được viết **từ đầu theo datasheet**, không phụ thuộc thư viện Adafruit.

Phù hợp cho các dự án:
- Smart Lock
- Access Control
- Attendance System
- ESP32 / Arduino / PlatformIO

---

## ✨ Tính năng

- Handshake & verify password
- Chụp ảnh vân tay
- Tạo template & lưu vân tay
- Tìm kiếm nhanh (Fast Search)
- Xóa từng ID hoặc xóa toàn bộ database
- Lấy ID trống tự động (bitmap)
- Debug packet TX/RX (HEX)

---

## 🔧 Thông số mặc định

| Tham số | Giá trị |
|-------|--------|
| Baudrate | `57600` |
| UART | 8N1 |
| Password | `0xFFFFFFFF` |
| Giao thức | UART (TTL) |

---

## 🔌 Kết nối phần cứng (ESP32)

| R558S | ESP32 |
|------|-------|
| TX   | RX2 (GPIO16) |
| RX   | TX2 (GPIO17) |
| VCC  | 5V |
| GND  | GND |

⚠️ **Lưu ý**: R558S dùng 5V, cần nguồn đủ dòng (≥500mA).

---

## 🚀 Ví dụ sử dụng nhanh

```cpp
#include <R558SFingerprint.h>

R558SFingerprint finger(Serial2);

void setup() {
  Serial.begin(115200);
  Serial2.begin(57600, SERIAL_8N1, 16, 17);

  finger._debug = true;

  if (finger.begin() == FINGERPRINT_OK) {
    Serial.println("R558S ready");
  } else {
    Serial.println("Init failed");
  }
}

void loop() {
  uint16_t id, score;
  if (finger.fingerID(&id, &score) == FINGERPRINT_OK) {
    Serial.printf("Matched ID=%d | Score=%d\n", id, score);
    delay(1000);
  }
}
