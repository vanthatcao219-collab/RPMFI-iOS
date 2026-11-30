# RPM FI – ứng dụng iPhone (kết nối Bluetooth)

Ứng dụng riêng cho iPhone (iOS 15 trở lên). **Không dùng WiFi, không dùng trang web**: iPhone nói chuyện
thẳng với đồng hồ RPM FI qua **Bluetooth (BLE)**.

## 1. Nạp code mới cho đồng hồ (ESP32)

1. Mở `RPM_FI.ino` (v2.2.0) bằng Arduino IDE.
2. **Tools → Partition Scheme → "Huge APP (3MB No OTA/1MB SPIFFS)"** – bắt buộc, vì Bluetooth làm chương trình lớn hơn.
   (Đổi kiểu phân vùng sẽ xoá bản sửa bảng đã lưu trong ESP32 – nếu đang có ô sửa quan trọng, gửi xuống ECU trước.)
3. Upload. Màn hình chào hiện dòng `Bluetooth: "RPM FI"`.

Trong `RPM_FI.ino`: `BLE_ENABLE 1` (Bluetooth bật), `WIFI_ENABLE 0` (WiFi / web tắt). Không cần cài thêm thư viện.

## 2. Cài app lên iPhone

Apple chỉ cho build ứng dụng iPhone trên **máy Mac**. Có 2 cách:

### Cách A – Có máy Mac
1. Cài **Xcode** (miễn phí, App Store).
2. Mở `RPMFI.xcodeproj`.
3. Bấm vào dự án **RPMFI** → tab **Signing & Capabilities** → **Team**: chọn Apple ID của bạn
   (chưa có thì **Add Account…** – Apple ID thường, miễn phí).
   Nếu báo trùng *Bundle Identifier*, đổi `vn.rpmfi.ios` thành tên khác, ví dụ `vn.tenban.rpmfi`.
4. Cắm iPhone bằng cáp, chọn iPhone ở thanh trên cùng, bấm ▶ (Run).
5. Lần đầu trên iPhone: **Cài đặt → Quyền riêng tư & Bảo mật → Chế độ nhà phát triển → Bật** (iOS 16+), và
   **Cài đặt → Cài đặt chung → VPN & Quản lý thiết bị → tin cậy Apple ID của bạn**.

### Cách B – Chỉ có máy Windows (GitHub build + Sideloadly)
1. Tạo kho (repository) trên GitHub, tải toàn bộ thư mục `RPMFI_iOS` lên (giữ cả thư mục ẩn `.github`).
2. Tab **Actions → Build iPhone IPA** → chờ khoảng 5 phút → bấm lần chạy mới nhất → **Artifacts → RPMFI-ipa**
   → tải về, giải nén được `RPMFI.ipa`.
3. Cài **iTunes** (bản tải từ apple.com, không phải bản Microsoft Store) và **Sideloadly** (sideloadly.io) trên Windows.
4. Cắm iPhone, mở Sideloadly, kéo `RPMFI.ipa` vào, nhập Apple ID → **Start**.
5. Trên iPhone: bật **Chế độ nhà phát triển** và **tin cậy** Apple ID như bước 5 cách A.

**Lưu ý Apple ID miễn phí:** ứng dụng chạy được **7 ngày**, sau đó cài lại (Xcode bấm ▶ lại / Sideloadly Start lại).
Muốn dùng lâu dài không phải cài lại: tài khoản Apple Developer (99 USD/năm), app chạy 1 năm.

## 3. Dùng app

1. Bật đồng hồ, bật **Bluetooth** trên iPhone.
2. Mở app **RPM FI** → lần đầu bấm **Cho phép** dùng Bluetooth.
3. App tự tìm và kết nối đồng hồ (không cần ghép đôi trong Cài đặt Bluetooth). Góc trên bên phải hiện **ECU OK** là xong.

| Trang | Nội dung |
|---|---|
| **DASH** | Thanh vòng tua, RPM, MAX, KM/H, TPS, AFR, VOLT, 4 nút **đổi MAP**. Màn hình không tự tắt |
| **XĂNG / LỬA** | Cả bảng 14 × 30 có màu, vuốt để xem, chạm ô xem số hiện tại / số gốc trong ECU, ô đã sửa trên đồng hồ viền vàng. **ĐỌC LẠI TỪ ECU**, xuất **CSV** |
| **ECU** | Gói dữ liệu 53 byte (byte vừa đổi sáng vàng), số gói đúng / lỗi, byte thô |
| **THÔNG TIN** | Trạng thái Bluetooth, cường độ sóng, phiên bản, map, GPS…; đọc và lưu **dump.bin**; xuất CSV |

Mất kết nối (đi xa, tắt đồng hồ) → app tự tìm lại. Chạm dải đỏ trên cùng để tìm lại ngay.

## Ghi chú kỹ thuật

- Dịch vụ BLE `A1C50001-7D3B-4E1A-9F2C-52504D46490A`; TX `…0002` (notify), RX `…0003` (write).
- Dữ liệu gửi dạng JSON (giống bản WiFi), chia thành nhiều gói Bluetooth; app tự ghép lại.
- Mã nguồn: `RPMFI/` – `BLEManager.swift` (Bluetooth), `DashView.swift`, `TableScreen.swift`, `EcuView.swift`,
  `InfoView.swift`, `Models.swift`, `Theme.swift`.
