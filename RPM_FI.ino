/*
 * RPM FI – đồng hồ CYD 2.8" (ESP32-2432S028, 320x240, ST7789) – BẢN 1 FILE
 * Hiển thị: RPM – KM/H – TPS (bướm ga) – AFR (tỉ lệ gió/xăng) – VOLT (bình)
 *
 * Dùng LẠI NGUYÊN giao thức UART Redleo của bản CVT_CYD_Gauge_v4:
 *   - UART 38400, 8 bit, parity EVEN, 2 stop (SERIAL_8E2)
 *   - Lệnh hỏi:  69 <No.> <~sum> <sum> 05   (sum = 0x69 + No.)  -> ECU trả gói  A1 ... <sum> 5E
 *       CDI Redleo cũ: 15 byte.  ECU FI (đo thực tế 28/11/2026): 53 byte. Đồng hồ TỰ NHẬN độ dài gói.
 *       byte 00 = A1 ; byte (dài-2) = checksum = tổng byte 00..(dài-3) ; byte cuối = 5E
 *       Vị trí RPM / TPS / VOLT / AFR trong gói 53 byte: tìm ở trang DATA rồi sửa *_IDX bên dưới
 *   - Đổi map:   00 00 n ~n n 06  -> ECU trả  AB n 08 09 <sum> 54
 *
 * AFR: gói 15 byte CHƯA biết byte nào là AFR (bản cũ là CDI, không có cảm biến oxy).
 *   Chọn nguồn AFR ở AFR_SOURCE:
 *     1 = lấy từ gói ECU (byte AFR_IDX) -> dùng trang "DU LIEU ECU" để tìm đúng byte rồi sửa AFR_IDX / AFR_SCALE
 *     2 = cảm biến WIDEBAND (LC-2, Spartan, AEM...) ngõ ra 0-5V -> chân analog AFR_ADC_PIN
 *     0 = không có AFR (ô AFR hiện --.-)
 *
 * 6 TRANG (vuốt ngang, hoặc bấm nhanh nút BOOT):
 *   1. DASH        – thanh vòng tua + RPM + KM/H + TPS + AFR + VOLT + 4 nút MAP
 *                    chạm nút MAP 1..4 = đổi map ; giữ 1 giây = xoá MAX
 *   2. REMAP XANG  – BẢNG XĂNG (ms) lấy từ file map phần mềm Redleo (.tqECU), 14 hàng TPS x 30 mốc RPM
 *   3. REMAP LUA   – BẢNG LỬA (độ) lấy từ file map phần mềm Redleo
 *                    Cả bảng 14x30 trên 1 trang (màu xanh = ít, đỏ = nhiều). Chạm / kéo ngón tay
 *                    trên lưới = chọn ô ; KÉO = chọn nhiều ô ; NHẬP SỐ = bàn phím số (GÁN =, THÊM %,
 *                    THÊM +/-) cho tất cả ô đã chọn ; nút giữa = LƯU / GỬI ECU (giữ 2s) / ĐỌC LẠI
 *                    nút XEM SO trên tiêu đề = kiểu SỐ: 14 hàng có số, 10 cột / trang (nút TRANG
 *                    = sang trang cột RPM khác) ; nút XEM MAU = về bản đồ màu
 *                    giữ nút NHẬP SỐ 3 giây = bỏ sửa ; vuốt ngang ở phần tiêu đề hoặc bấm BOOT = đổi trang
 *                    Map thay đổi trên PC -> lưu file .tqECU mới -> thay khối "BẢNG MAP" bên dưới
 *   4. BANG ECU    – đọc dữ liệu bảng THÔ từ ECU (lệnh AB ..), xem HEX, SO SÁNH 2 LẦN ĐỌC
 *                    (dùng để tìm vị trí bảng trong ECU – cần cho chức năng GHI sau này). CHƯA CÓ GHI.
 *   5. DATA        – xem gói dữ liệu ECU trực tiếp (ô nào vừa đổi giá trị sẽ sáng viền)
 *   6. RX          – byte THÔ nhận trên dây ECU + bộ đếm (chẩn đoán khi không có dữ liệu)
 *   Giữ nút BOOT 3 giây = cân chỉnh cảm ứng (lần đầu bật máy tự chạy).
 *
 * ĐIỆN THOẠI:
 *   v2.2 – BLUETOOTH (BLE_ENABLE 1, mặc định): ứng dụng iPhone "RPM FI" (thư mục RPMFI_iOS) tự dò và kết nối
 *          Bluetooth -> xem RPM, KM/H, TPS, AFR, VOLT, đổi MAP, cả bảng XĂNG / LỬA, gói ECU, byte thô, GPS, dump.
 *   v2.1 – WIFI (WIFI_ENABLE 1, mặc định TẮT): ESP32 phát WiFi "RPM_FI", mở trình duyệt gõ 192.168.4.1
 *          (hoặc dùng app Android RPMFI_App).
 *
 * Đấu dây (giống bản cũ, đầu cắm CN1):
 *   IO27 <- 1k <- dây TRẮNG (ECU TX), 2k từ IO27 xuống GND
 *   IO22 -> diode 1N4148 (vạch về IO22) -> dây VÀNG (ECU RX), 10k từ dây vàng lên dây ĐỎ 5V
 *   GND  -> dây ĐEN.   GPS TX -> IO35 (cổng P3)
 *   Wideband (khi AFR_SOURCE 2): ngõ ra 0-5V -> 10k -> chân AFR_ADC_PIN, 20k từ chân đó xuống GND (chia áp còn 0-3,3V)
 *
 * Thư viện: "LovyanGFX" (by lovyan03). Board: ESP32 Dev Module. WiFi / WebServer có sẵn trong bộ ESP32, không cần cài thêm.
 *   Bluetooth (BLE) cũng có sẵn trong bộ ESP32. Bluetooth làm chương trình lớn hơn -> BẮT BUỘC chọn
 *   Tools -> Partition Scheme -> "Huge APP (3MB No OTA/1MB SPIFFS)" (nếu không sẽ báo "Sketch too big").
 */
#define LGFX_USE_V1
#define DBG(...) do { if (!MAP_SWITCH || MAP_PORT == 1) Serial.printf(__VA_ARGS__); } while (0)
#include <LovyanGFX.hpp>
#include <Preferences.h>
#include <LittleFS.h>
#include <math.h>
#include <WiFi.h>
#include <WebServer.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include <string>

// ================== CẤU HÌNH ==================
#define DEVICE_NAME  "RPM FI"
#define FW_VERSION   "2.2.0"
#define SIMULATE     0        // 1 = giả lập dữ liệu để test màn hình. Nối ECU thật thì để 0
#define SHOW_SPLASH  1        // 1 = hiện chữ "RPM FI" khi bật máy
#define STARTUP_SWEEP 1       // 1 = RPM & km/h quét lên tối đa rồi về 0 khi vào giao diện
#define SWEEP_UP_MS   900
#define SWEEP_HOLD_MS 250
#define SWEEP_DOWN_MS 900

// --- Màn hình ---
#define USE_ST7789   1        // 1 = ST7789 (board TPM408-2.8). 0 = ILI9341
#define PANEL_INVERT 0        // nền TRẮNG / màu âm bản -> đổi 0 <-> 1
#define PANEL_BGR    0        // màu đỏ hiện xanh dương -> đổi 0 <-> 1
#define ROTATION     1        // 1 = ngang (USB bên phải); 3 = ngang lật ngược

// --- Cổng ECU (giữ nguyên như CVT_CYD_Gauge_v4) ---
#define ECU_RX_PIN   27
#define ECU_TX_PIN   22
#define ECU_BAUD     38400
#define ECU_CONFIG   SERIAL_8E2
#define ECU_POLL_MS  100
#define ECU_TIMEOUT  2000     // ms không có gói hợp lệ -> "NO ECU"
#define ECU_DEBUG    0        // 1 = in từng gói ra Serial Monitor (115200)
#define ECU_FRAME_LEN 0       // 0 = tự nhận độ dài gói ; hoặc ghi cố định (53 cho ECU FI này, 15 cho CDI cũ)
// Vị trí dữ liệu trong gói (byte 00 = A1). *_16BIT 1 = giá trị 2 byte (byte IDX là byte cao), 0 = 1 byte
#define RPM_IDX      -1       // RPM: CHƯA TÌM RA byte nào (-1 = tắt, hiện 0). Byte 1-2 (02 FF = 767) KHÔNG phải RPM:
                              //      máy tắt vẫn báo 767. Nổ máy, xem trang DATA byte nào đổi theo ga rồi ghi số vào đây
#define RPM_16BIT    1
#define RPM_MODE     0        // 0 = RPM = giá trị x RPM_SCALE ; 1 = giá trị là CHU KỲ: RPM = RPM_PERIOD_K / giá trị (FFFF = máy tắt)
#define RPM_SCALE    1.0f
#define RPM_PERIOD_K 600000.0f   // chỉ dùng khi RPM_MODE 1 (chỉnh cho khớp đồng hồ vòng tua thật)
// (ghi chú ECU FI 53 byte: byte 45 = VOLT x 0.0625 ; byte 46 = map đang chạy 00..03 = MAP 1..4)
#define VOLT_IDX     45       // VOLT – DỰ ĐOÁN: byte 45 = CB (203) x 0.0625 = 12.7V. Đo bình bằng đồng hồ vạn năng để xác nhận
#define VOLT_16BIT   0
#define VOLT_SCALE   0.0625f  // chỉnh 1 điểm: SCALE_MỚI = SCALE_CŨ x (vôn đo thật / vôn đồng hồ báo)
#define VOLT_OFFSET  0.0f
#define TPS_IDX      7        // TPS (CHƯA XÁC NHẬN – vặn ga, xem byte nào đổi ở trang DATA)
#define TPS_16BIT    1
#define TPS_RAW_MIN  207      // giá trị thô khi ĐÓNG ga hết
#define TPS_RAW_MAX  880      // giá trị thô khi MỞ ga hết

// --- AFR ---
#define AFR_SOURCE   1        // 0 = không có ; 1 = từ gói ECU ; 2 = wideband 0-5V vào chân analog
// AFR_SOURCE 1: AFR = (giá trị byte) x AFR_SCALE + AFR_OFFSET
#define AFR_IDX      11       // byte bắt đầu (CHƯA XÁC NHẬN – tìm ở trang DATA)
#define AFR_16BIT    0        // 1 = AFR là 2 byte (AFR_IDX, AFR_IDX+1) ; 0 = 1 byte
#define AFR_SCALE    0.1f     // vd byte = 147 -> 14.7. ECU báo LAMBDA x100 thì để 0.147f
#define AFR_OFFSET   0.0f
// AFR_SOURCE 2: wideband ngõ ra tuyến tính 0V..5V = AFR_AT_0V..AFR_AT_5V (xem sách của bộ wideband)
#define AFR_ADC_PIN  35       // IO35 (cổng P3) -> khi dùng chân này phải tắt GPS (USE_GPS 0)
#define AFR_DIV      1.5f     // hệ số cầu chia áp: 10k/20k -> (10+20)/20 = 1.5
#define AFR_AT_0V    10.0f    // Spartan / LC-2 mặc định: 0V = 10.0 ; AEM X-series: 8.5
#define AFR_AT_5V    20.0f    //                          5V = 20.0 ; AEM X-series: 18.0
// thang màu AFR (xăng):
#define AFR_STOICH   14.7f
#define AFR_RICH     12.0f    // dưới mức này = GIÀU (đậm xăng)
#define AFR_LEAN     15.5f    // trên mức này = NGHÈO (loãng) -> đỏ nháy
#define AFR_BAR_MIN  10.0f
#define AFR_BAR_MAX  20.0f

// --- ĐỔI 4 MAP (giống bản cũ) ---
#define MAP_SWITCH   1        // 1 = có 4 nút MAP trên màn hình ; 0 = tắt
#define MAP_PORT     1        // 1 = phát chung dây IO22 ; 0 = phát qua P5 TX (GPIO1)
#define MAP_TX_PIN   1
#define MAP_BAUD     38400
#define MAP_CONFIG   SERIAL_8E2
#define MAP_CODES    { 0, 1, 2, 3 }   // MAP 1..4 -> đường cong No.1..No.4 (0 = No.1 ... 8 = No.9)
#define MAP_FRAME_MS 104
#define MAP_SYNC_FROM_ECU 1
#define MAP_QUIET_MS 0
#define MAP_POLL_PAUSE_MS 400
#define POLL_FOLLOW_MAP 1     // số map trong lệnh hỏi đi theo map đang chọn (gửi cố định 02 sẽ kéo ECU về No.2)

// --- KM/H theo RPM (khi không có GPS) ---
const float SPD_RPM[] = { 0, 3800, 4500, 5500, 6500, 8500, 9500, 10000, 12000 };
const float SPD_KMH[] = { 0,    0,    5,   13,   55,   75,   95,   150,  299 };

// --- GPS ---
#define USE_GPS       1
#define GPS_RX_PIN    35
#define GPS_TX_PIN    -1
#define GPS_BAUD      9600
#define SPEED_SOURCE  2       // 0 = theo RPM ; 1 = chỉ GPS ; 2 = GPS, mất tín hiệu thì theo RPM
#define GPS_MIN_KMH   3

// --- REMAP XĂNG / LỬA: đọc bảng từ ECU ---
#define TBL_READ_CMD  0xAB    // lệnh đọc bảng: AB <No.> <~sum> <sum> 05 (giống CDI Redleo)
#define TBL_FIRST_MS  2500    // chờ byte đầu tiên tối đa (ms)
#define TBL_GAP_MS    150     // ngừng nhận bấy nhiêu ms = hết dữ liệu
#define TBL_SAVE_FS   1       // 1 = lưu lần đọc gần nhất vào flash (LittleFS) để SO SÁNH với lần đọc sau
// Vị trí bảng trong dữ liệu đọc về (byte 0 = byte đầu tiên ECU trả). -1 = chưa biết -> hiện dạng HEX.
// ECU FI = REDLEO ECU Pro LC150 (phần mềm PC v9.12). Đã xác nhận bằng phần mềm PC (28/11/2026):
//   byte 29..88 : trục RPM 30 mốc, 2 byte (cao trước) = 25..750 -> x20 = 500..15000 rpm   (KHỚP PC)
//   byte 16..28 : trục TPS 13 mốc (÷2 = %) + hàng IDLE = 14 hàng                          (KHỚP PC)
//   Mỗi bảng trên PC = 14 hàng TPS (100%..2%, IDLE) x 30 mốc RPM = 420 ô
//     "Lượng dầu phun" (BÙ XĂNG, 0 = zin) ; "Mũi phun dầu trước" (39..593 -> 2 byte/ô) ;
//     "Châm lửa bằng xi-lanh" (BẢNG LỬA)
//   VỊ TRÍ các bảng trong dữ liệu: CHƯA XÁC ĐỊNH -> dùng chức năng SO SÁNH 2 LẦN ĐỌC (xem trang HEX)
// (dữ liệu 355 byte kiểu CDI Redleo cũ vẫn được TỰ NHẬN như trước)
#define TBL_AXIS_OFS   29     // trục RPM chung cho 2 bảng (-1 = không có)
#define TBL_AXIS_SCALE 20     // giá trị trục x hệ số = vòng tua
#define IGN_OFS       -1      // CHƯA BIẾT (vùng 579 trước đây đoán SAI: chỉ 11 hàng)
#define IGN_ROWS      14
#define IGN_COLS      30
#define IGN_SCALE     0.5f    // độ = thô x IGN_SCALE (DỰ ĐOÁN)
#define FUEL_OFS      -1      // CHƯA BIẾT (vùng 909 trước đây đoán SAI: chỉ 11 hàng)
#define FUEL_ROWS     14
#define FUEL_COLS     30
#define FUEL_16BIT    0       // 1 = mỗi ô 2 byte
#define FUEL_SCALE    1.0f    // giá trị hiển thị = thô x FUEL_SCALE
#define SWIPE_MIN_PX  60
#define TOAST_MS      1500    // thời gian hiện chữ "DA KET NOI ECU" (ms)

// --- WIFI: xem đồng hồ trên ĐIỆN THOẠI (iPhone / Android, không cần cài app) ---
//   Điện thoại vào WiFi tên WIFI_SSID (mật khẩu WIFI_PASS) -> mở trình duyệt -> gõ 192.168.4.1
#define WIFI_ENABLE   0       // 1 = bật WiFi + trang web 192.168.4.1 (cho Android / trình duyệt)
#define WIFI_SSID     "RPM_FI"
#define WIFI_PASS     "12345678"   // ít nhất 8 ký tự
#define WIFI_CHANNEL  6

// --- BLUETOOTH (BLE): kết nối với ỨNG DỤNG iPhone "RPM FI" (không cần WiFi / web) ---
//   iPhone chỉ cho app kết nối Bluetooth loại BLE. Bật Bluetooth trên iPhone, mở app RPM FI là tự kết nối.
#define BLE_ENABLE    1       // 0 = tắt Bluetooth
#define BLE_NAME      "RPM FI"     // tên đồng hồ khi dò Bluetooth
#define BLE_CHUNK_MS  8       // khoảng cách giữa 2 gói Bluetooth (ms)
// ==============================================

// ===== BẢNG MAP TỪ PHẦN MỀM REDLEO (file .tqECU) – TỰ SINH, KHÔNG SỬA TAY =====
// ECU: YAMAHA LC150 PC exFour | Ver 11.1 | ngày 2026-11-28 | map No.4
#define MAPF_INFO "LC150 Ver 11.1 No.4 2026-11-28"
constexpr int MAPF_ROWS = 14, MAPF_COLS = 30;
const uint8_t  MAPF_TPS[MAPF_ROWS] = { 100, 90, 80, 70, 60, 50, 40, 30, 20, 14, 8, 5, 2, 0 };   // 0 = IDLE
const uint16_t MAPF_RPM[MAPF_COLS] = { 500, 1000, 1500, 2000, 2500, 3000, 3500, 4000, 4500, 5000, 5500, 6000, 6500, 7000, 7500, 8000, 8500, 9000, 9500, 10000, 10500, 11000, 11500, 12000, 12500, 13000, 13500, 14000, 14500, 15000 };
// XĂNG "Lượng dầu phun" (Dgv_Oil_Time4): thời gian phun x100 (ms)
const int16_t MAPF_FUEL[MAPF_ROWS][MAPF_COLS] = {
  { 1090, 1090, 1090, 1080, 1050, 1040, 989, 920, 920, 920, 960, 1020, 1030, 1030, 1030, 1010, 989, 970, 931, 890, 850, 810, 771, 730, 690, 660, 630, 600, 570, 540 },   // TPS 100
  { 1090, 1090, 1090, 1080, 1050, 1040, 989, 920, 920, 920, 960, 1020, 1030, 1030, 1030, 1010, 989, 970, 931, 890, 850, 810, 771, 730, 690, 660, 630, 600, 570, 540 },   // TPS 90
  { 1090, 1090, 1090, 1080, 1050, 1040, 989, 920, 920, 920, 960, 1020, 1030, 1030, 1030, 1010, 989, 970, 931, 890, 850, 810, 771, 730, 690, 660, 630, 600, 570, 540 },   // TPS 80
  { 1090, 1090, 1080, 1060, 1040, 1010, 970, 920, 920, 920, 960, 1000, 1010, 1010, 1000, 980, 960, 931, 900, 870, 829, 790, 750, 710, 669, 640, 611, 580, 550, 520 },   // TPS 70
  { 1080, 1080, 1060, 1040, 1020, 1000, 960, 920, 920, 920, 931, 960, 980, 970, 950, 931, 900, 870, 840, 810, 780, 750, 710, 669, 630, 600, 570, 540, 509, 480 },   // TPS 60
  { 1060, 1060, 1040, 1020, 1000, 980, 950, 910, 910, 910, 910, 920, 910, 890, 870, 850, 829, 800, 771, 740, 710, 680, 650, 620, 590, 561, 530, 500, 470, 440 },   // TPS 50
  { 1030, 1030, 1030, 1010, 989, 960, 931, 890, 850, 829, 820, 820, 800, 780, 760, 740, 719, 700, 680, 660, 640, 620, 590, 561, 530, 500, 475, 451, 425, 399 },   // TPS 40
  { 989, 989, 989, 989, 970, 940, 881, 800, 750, 710, 700, 690, 685, 675, 650, 630, 611, 590, 575, 561, 540, 520, 500, 480, 460, 440, 420, 399, 380, 360 },   // TPS 30
  { 900, 900, 900, 860, 820, 780, 719, 669, 620, 590, 570, 561, 550, 540, 520, 500, 490, 480, 470, 460, 440, 420, 399, 380, 370, 360, 349, 340, 330, 320 },   // TPS 20
  { 820, 790, 750, 710, 660, 611, 570, 530, 490, 470, 465, 454, 445, 435, 420, 404, 390, 380, 369, 360, 352, 344, 337, 328, 320, 312, 305, 296, 288, 280 },   // TPS 14
  { 719, 669, 620, 570, 530, 490, 451, 420, 396, 375, 355, 340, 325, 310, 300, 296, 292, 288, 284, 280, 276, 271, 268, 264, 260, 256, 252, 248, 244, 241 },   // TPS 8
  { 590, 540, 490, 440, 399, 370, 346, 320, 300, 280, 275, 271, 268, 262, 259, 255, 251, 247, 243, 239, 236, 232, 228, 224, 220, 216, 212, 207, 204, 200 },   // TPS 5
  { 509, 410, 360, 320, 300, 280, 260, 255, 250, 241, 236, 230, 227, 223, 219, 215, 211, 207, 204, 198, 196, 192, 188, 184, 180, 177, 172, 168, 164, 160 },   // TPS 2
  { 470, 360, 305, 275, 244, 230, 225, 220, 215, 211, 206, 202, 197, 193, 188, 184, 179, 175, 170, 165, 161, 156, 152, 147, 143, 138, 134, 129, 125, 120 },   // TPS IDLE
};
// LỬA "Châm lửa bằng xi-lanh" (Dgv_Ign_Angle4): góc lửa x10 (độ)
const int16_t MAPF_IGN[MAPF_ROWS][MAPF_COLS] = {
  { 98, 98, 98, 98, 120, 141, 162, 179, 200, 221, 239, 260, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281 },   // TPS 100
  { 98, 98, 98, 98, 120, 141, 162, 179, 200, 221, 239, 260, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281 },   // TPS 90
  { 98, 98, 98, 98, 120, 141, 162, 179, 200, 221, 239, 260, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281, 281 },   // TPS 80
  { 98, 98, 98, 98, 141, 162, 179, 200, 221, 239, 260, 281, 299, 299, 299, 299, 299, 299, 299, 299, 299, 299, 299, 299, 299, 299, 299, 299, 299, 299 },   // TPS 70
  { 120, 120, 120, 120, 162, 179, 200, 221, 239, 260, 281, 299, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320, 320 },   // TPS 60
  { 120, 120, 120, 120, 162, 200, 221, 239, 260, 281, 299, 320, 341, 341, 341, 341, 341, 341, 341, 341, 341, 341, 341, 341, 341, 341, 341, 341, 341, 341 },   // TPS 50
  { 120, 120, 120, 120, 162, 200, 239, 260, 281, 299, 320, 341, 359, 359, 359, 359, 359, 359, 359, 359, 359, 359, 359, 359, 359, 359, 359, 359, 359, 359 },   // TPS 40
  { 120, 120, 120, 120, 162, 200, 239, 281, 299, 320, 341, 359, 380, 380, 380, 380, 380, 380, 380, 380, 380, 380, 380, 380, 380, 380, 380, 380, 380, 380 },   // TPS 30
  { 120, 120, 120, 120, 162, 200, 239, 281, 320, 341, 359, 380, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401 },   // TPS 20
  { 120, 120, 120, 120, 162, 200, 239, 281, 320, 359, 380, 401, 418, 418, 418, 418, 418, 418, 418, 418, 418, 418, 418, 418, 418, 418, 418, 418, 418, 418 },   // TPS 14
  { 120, 120, 120, 120, 162, 200, 239, 281, 320, 359, 401, 418, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439 },   // TPS 8
  { 120, 120, 120, 120, 162, 200, 239, 281, 320, 359, 401, 418, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439 },   // TPS 5
  { 120, 120, 120, 120, 162, 211, 260, 299, 341, 380, 401, 418, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439 },   // TPS 2
  { 70, 70, 70, 91, 162, 229, 299, 341, 380, 401, 418, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439, 439 },   // TPS IDLE
};
// ===== HẾT BẢNG MAP =====


#if AFR_SOURCE == 2 && USE_GPS && AFR_ADC_PIN == GPS_RX_PIN
#error "AFR_ADC_PIN dang trung chan GPS. Dat USE_GPS 0 hoac doi AFR_ADC_PIN"
#endif

constexpr int RPM_LIMIT = 12000;
constexpr int ECU_FRAME = 64;           // độ dài gói tối đa nhận được

struct DashData {
  float rpm = 0, kmh = 0, tps = 0;
  float afr = NAN, vbat = NAN;
  float rpmPeak = 0;
  uint8_t link = 0;        // 0 = mất ECU, 1 = OK (có gói dữ liệu), 2 = DEMO, 3 = chỉ có trả lời MAP, chưa có gói dữ liệu
  uint8_t gpsSt = 0;       // 0 = không GPS, 1 = không dữ liệu, 2 = chưa có vệ tinh, 3 = có định vị
  uint8_t sats = 0;
  int  selMap = 0, mapIdx = -1, curveNo = 0;
  bool mapBusy = false;
  bool toast = false;      // đang hiện thông báo "DA KET NOI ECU"
};

struct RawView {
  uint8_t b[ECU_FRAME] = {0};
  int len = 0;                      // độ dài gói đang dùng
  bool have = false;
  uint32_t age = 0;                 // ms kể từ gói cuối
  uint32_t good = 0, bad = 0;
  uint8_t changed[ECU_FRAME] = {0}; // 1 = byte vừa đổi giá trị (< 600 ms)
  int afrRaw = -1;                  // giá trị thô AFR (byte hoặc mV)
};

// bảng xăng/lửa đã sửa, lưu trong flash ESP32 (/edits.bin)
struct EditSave {
  uint32_t magic = 0x52504D33;     // "RPM3" (v1.7: xăng + lửa đọc/ghi bằng lệnh 9A / CD, theo map)
  int8_t fmap = 0, imap = 0;       // map No. (1..4) của bảng đã lưu, 0 = không có
  uint8_t pad[2] = {0, 0};
  uint16_t fuel[MAPF_ROWS][MAPF_COLS]; uint8_t ign[MAPF_ROWS][MAPF_COLS];
};

// byte THÔ nhận được từ dây ECU (chẩn đoán khi không có gói dữ liệu)
constexpr int RX_LOG = 64;
struct RxView {
  uint8_t log[RX_LOG] = {0};   // log[0] = cũ nhất
  int n = 0;
  uint32_t total = 0, polls = 0, mapReplies = 0, good = 0, bad = 0;
  uint32_t lastByteAgo = 0;
  uint8_t pollNo = 0;
};

// trang REMAP (XĂNG / LỬA)
enum TblState : uint8_t { TB_NONE = 0, TB_READING, TB_DONE, TB_FAIL };
struct TblView {
  bool fuel = false;              // true = XĂNG, false = LỬA
  uint8_t st = TB_NONE;
  const uint8_t* buf = nullptr; int len = 0; bool sumOk = false; int rxNow = 0;
  int ofs = -1, rows = 0, cols = 0, axisOfs = -1; bool w16 = false;   // vị trí bảng (ofs < 0 = chưa biết)
  bool cdi = false; int axisScale = 1;   // cdi = bảng lửa CDI cũ (độ = (thô-64)*360/1024)
  uint32_t total = 0;
  // so sánh với lần đọc trước
  bool hasPrev = false; int diffN = 0;            // số byte khác
  const uint16_t* diffOfs = nullptr; const uint8_t* diffOld = nullptr; int diffList = 0;   // danh sách (tối đa DIFF_MAX)
  int page = 0, pages = 1;
  int curRow = -1;                // hàng của map ECU đang chạy (tô xanh)
  bool linkOk = false;
  const char* msg = "";
};

// trang REMAP XĂNG / LỬA (bảng từ file .tqECU)
struct MapView {
  bool fuel = true;
  int row = 13;                   // hàng TPS của ô đang chọn (0 = 100% ... 13 = IDLE)
  int liveRow = -1, liveCol = -1; // ô xe đang chạy (-1 = không có)
  bool ecu = false;               // true = số đọc từ ECU ; false = số trong file PC
  const int16_t (*T)[30] = nullptr;      // giá trị hiển thị (xăng ms x100 / lửa độ x10)
  const uint8_t (*dirty)[30] = nullptr;  // ô đã sửa chưa gửi
  const int16_t (*orig)[30] = nullptr;   // số gốc trong ECU (để so)
  int sel = -1;                   // cột của ô đang chọn (-1 = không)
  int ofs = -1, match = 0, nDirty = 0;
  bool saved = false, fromSave = false;
  const char* msg = ""; bool msgOk = true;
  bool busy = false;              // đang đọc / gửi bảng xăng
  const char* busyTxt = "";
  bool canSend = false;           // bảng này gửi được xuống ECU (hiện chỉ có XĂNG)
  float holdFrac = 0;             // tiến trình giữ nút GỬI (0..1)
  int mapNo = 0;                  // map No. của bảng đang hiện (1..4)
  bool numView = false;           // false = kiểu MÀU (A) ; true = kiểu SỐ (B)
  int r2 = -1, c2 = -1;           // góc thứ 2 của vùng chọn (kéo ngón tay chọn nhiều ô)
};

// bàn phím số để nhập giá trị cho các ô đang chọn
struct KpView {
  bool fuel = true;
  char title[48] = "";            // ô nào đang sửa
  char buf[10] = "";              // số đang gõ
  bool neg = false;               // dấu âm (chỉ dùng cho % và +)
  int mode = 0;                   // 0 = GÁN số ; 1 = + % ; 2 = + số
  char cur[28] = "";              // giá trị hiện tại (nhỏ nhất ~ lớn nhất)
  char pre[40] = "";              // xem trước kết quả
  bool preWarn = false;           // có ô bị chặn giới hạn
};

// Hàm toàn cục ĐẦU TIÊN trong file: Arduino IDE chèn khai báo các hàm ngay trước hàm này,
// tức là SAU các struct ở trên và NGOÀI namespace ui (tránh lỗi "was not declared" / "ambiguous").
inline bool inRange(int v, int lo, int hi) { return v >= lo && v <= hi; }

namespace ui {
constexpr int   RPM_MAX = RPM_LIMIT;
constexpr int   YELLOW_FROM = 6000, RED_FROM = 8000, SHIFT_AT = 8500;
constexpr float VBAT_LOW = 11.8, VBAT_HIGH = 15.2;

constexpr uint16_t C(uint32_t h) { return lgfx::color565((h >> 16) & 255, (h >> 8) & 255, h & 255); }
constexpr uint16_t BG = C(0x03060c), PANEL = C(0x0a1220), EDGE = C(0x1a2a42), TRACK = C(0x111b2c);
constexpr uint16_t TXT = C(0xeaf6ff), DIM = C(0x6b809c), MUTED = C(0x34445c);
constexpr uint16_t CYAN = C(0x00e5ff), LIME = C(0xb6ff3b), GREEN = C(0x22e07a), AMBER = C(0xffbe1a);
constexpr uint16_t ORANGE = C(0xff8a1f), RED = C(0xff3355), BLUE = C(0x3d8bff);
constexpr uint16_t RED_DK = C(0x2c0c16), CYAN_DK = C(0x06303c), GREEN_DK = C(0x08291a);
constexpr uint16_t AMBER_DK = C(0x2e2408), RED_BG = C(0x30101a);

inline uint16_t lerpCol(uint32_t a, uint32_t b, float t) {
  int r = ((a >> 16) & 255) + (((int)((b >> 16) & 255) - (int)((a >> 16) & 255)) * t);
  int g = ((a >> 8) & 255) + (((int)((b >> 8) & 255) - (int)((a >> 8) & 255)) * t);
  int bl = (a & 255) + (((int)(b & 255) - (int)(a & 255)) * t);
  return lgfx::color565(r, g, bl);
}
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float frac(float v, float a, float b) { return clampf((v - a) / (b - a), 0, 1); }
inline uint16_t rpmCol(float r) {
  if (r < YELLOW_FROM) return lerpCol(0x00e5ff, 0xb6ff3b, r / YELLOW_FROM);
  if (r < RED_FROM) return lerpCol(0xffbe1a, 0xff8a1f, (r - YELLOW_FROM) / (float)(RED_FROM - YELLOW_FROM));
  return RED;
}
// màu AFR: giàu = xanh dương, quanh 12-13.5 (công suất) = xanh lá, quanh 14.7 = xanh chanh, nghèo = đỏ
inline uint16_t afrCol(float a) {
  if (isnan(a)) return DIM;
  if (a < AFR_RICH) return BLUE;
  if (a < 13.5f) return GREEN;
  if (a <= AFR_LEAN) return LIME;
  return RED;
}

// ======= BỐ CỤC 320 x 240 =======
constexpr int M = 8;
constexpr int TACH_N = 38, TACH_X = M, TACH_STEP = 8, TACH_W = 6;
constexpr int TACH_BOT = 34, TACH_HMIN = 5, TACH_HMAX = 28;
constexpr int CL_Y = 52, CL_H = 76;                          // RPM + KM/H
constexpr int RP_X = M, RP_W = 196;
constexpr int SP_X = RP_X + RP_W + 6, SP_W = 320 - M - SP_X;
constexpr int TL_Y = 133, TL_H = 72, TL_G = 6, TL_W = (320 - 2 * M - 2 * TL_G) / 3;   // TPS – AFR – VOLT
constexpr int HM_X0 = 22, HM_Y = 25, HM_W = 320 - HM_X0 - 5, HM_CH = 10;   // lưới màu 14 x 30
inline int hmX(int c) { return HM_X0 + (c * HM_W + 15) / 30; }
constexpr int NB_X0 = 22, NB_Y = 33, NB_W = 320 - NB_X0 - 5, NB_CH = 11, NB_NC = 10;   // kiểu SỐ: 14 x 10
inline int nbX(int i) { return NB_X0 + (i * NB_W + 5) / NB_NC; }
constexpr int VB_X = 136, VB_W = 54;                  // nút XEM SỐ / XEM MÀU trên tiêu đề
constexpr int KB_LW = 84, KB_RW = 70;                  // nút NHẬP SỐ (trái) / TRANG (phải, kiểu SỐ)
constexpr int KP_Y = 60, KP_G = 4, KP_H = 41, KP_W = (320 - 2 * 8 - 3 * KP_G) / 4;   // bàn phím 4 x 4
constexpr int MB_Y = 211, MB_H = 25, MB_G = 6, MB_W = (320 - 2 * M - 3 * MB_G) / 4;  // 4 nút MAP
// trang DATA
constexpr int DT_C = 8, DT_Y = 23, DT_G = 3, DT_W = (320 - 2 * M - (DT_C - 1) * DT_G) / DT_C, DT_H = 25;   // 8 x 7 ô

template <class GFX>
class Painter {
public:
  GFX& s; int yo;
  Painter(GFX& g, int yOffset) : s(g), yo(yOffset) {}
  bool vis(int y, int h) { return y + h > yo && y < yo + s.height(); }
  void bgFill() { s.fillScreen(BG); }
  void tint(int x, int y, int w, int h, int rad, uint16_t col) { s.fillRoundRect(x, y - yo, w, h, rad, col); }
  void panel(int x, int y, int w, int h, uint16_t accent = 0, uint16_t fill = PANEL) {
    if (!vis(y, h)) return;
    tint(x, y, w, h, 6, fill);
    s.drawRoundRect(x, y - yo, w, h, 6, EDGE);
    if (accent) s.fillRoundRect(x + 10, y - yo, w - 20, 2, 1, accent);
  }
  void pill(int x, int y, int w, int h, uint16_t fill, uint16_t edge = 0) {
    s.fillRoundRect(x, y - yo, w, h, h / 2, fill);
    if (edge) s.drawRoundRect(x, y - yo, w, h, h / 2, edge);
  }
  void text(const char* str, int x, int y, const lgfx::IFont* f, uint16_t col,
            lgfx::textdatum_t datum = lgfx::textdatum_t::top_left, float size = 1) {
    s.setFont(f); s.setTextSize(size); s.setTextDatum(datum); s.setTextColor(col);
    s.drawString(str, x, y - yo);
  }
  void fitText(const char* str, int x, int y, const lgfx::IFont* f, uint16_t col, int maxW,
               float maxSize, lgfx::textdatum_t datum = lgfx::textdatum_t::top_left) {
    s.setFont(f); s.setTextSize(1);
    int w = s.textWidth(str);
    float sz = maxSize;
    if (w > 0 && w * sz > maxW) sz = (float)maxW / w;
    text(str, x, y, f, col, datum, sz);
  }
  int tw(const char* str, const lgfx::IFont* f) { s.setFont(f); s.setTextSize(1); return s.textWidth(str); }
  void bar(int x, int y, int w, int h, float t, uint16_t col) {
    s.fillRoundRect(x, y - yo, w, h, h / 2, TRACK);
    int fw = (int)(w * clampf(t, 0, 1));
    if (fw >= h) s.fillRoundRect(x, y - yo, fw, h, h / 2, col);
  }
  void linkPill(const DashData& d, int xr, int y) {     // xr = mép phải
    uint16_t sc = d.link == 1 ? GREEN : (d.link == 2 || d.link == 3 ? AMBER : RED);
    const char* st = d.link == 1 ? "ECU OK" : (d.link == 2 ? "DEMO" : (d.link == 3 ? "NO DATA" : "NO ECU"));
    int w = tw(st, &fonts::Font0) + 18;
    pill(xr - w, y, w, 14, d.link == 1 ? GREEN_DK : (d.link == 2 || d.link == 3 ? AMBER_DK : RED_BG));
    s.fillCircle(xr - w + 7, y + 7 - yo, 2, sc);
    text(st, xr - w + 12, y + 3, &fonts::Font0, sc);
  }

  // ---------- thông báo giữa màn hình khi vừa kết nối ECU ----------
  void toastOverlay(const DashData& d) {
    if (!d.toast) return;
    const int w = 240, h = 52, x = (320 - w) / 2, y = (240 - h) / 2;
    if (!vis(y, h)) return;
    tint(x, y, w, h, 10, GREEN_DK);
    s.drawRoundRect(x, y - yo, w, h, 10, GREEN);
    s.drawRoundRect(x + 1, y + 1 - yo, w - 2, h - 2, 9, GREEN);
    text("DA KET NOI ECU", 160, y + h / 2 + 1, &fonts::FreeSansBold12pt7b, GREEN, lgfx::textdatum_t::middle_center);
  }

  // ---------- thanh vòng tua ----------
  void tach(float rpm, bool flashOn) {
    if (!vis(0, TACH_BOT + 16)) return;
    const float step = (float)RPM_MAX / TACH_N;
    bool shift = rpm >= SHIFT_AT;
    int lit = (int)ceilf(rpm / step - 0.001f);
    for (int i = 0; i < TACH_N; i++) {
      float t = (float)i / (TACH_N - 1);
      int h = TACH_HMIN + (int)((TACH_HMAX - TACH_HMIN) * powf(t, 1.35f));
      int x = TACH_X + i * TACH_STEP + 1, y = TACH_BOT - h;
      float r = i * step;
      uint16_t c;
      if (i < lit) c = shift ? (flashOn ? RED : TXT) : (i == lit - 1 ? TXT : rpmCol(r));
      else c = r >= RED_FROM ? RED_DK : TRACK;
      s.fillRect(x, y - yo, TACH_W, h, c);
    }
    s.drawFastHLine(TACH_X, TACH_BOT + 2 - yo, TACH_N * TACH_STEP, EDGE);
    int xr = TACH_X + (int)(RED_FROM / step) * TACH_STEP;
    s.fillRect(xr, TACH_BOT + 2 - yo, TACH_X + TACH_N * TACH_STEP - xr, 2, RED);
    for (int k = 0; k <= RPM_MAX / 1000; k += 2) {
      int x = TACH_X + (int)roundf(k * 1000 / step) * TACH_STEP;
      if (x > TACH_X + TACH_N * TACH_STEP - 4) x = TACH_X + TACH_N * TACH_STEP - 4;
      char b[4]; snprintf(b, sizeof b, "%d", k);
      text(b, x + (k ? 0 : 3), TACH_BOT + 6, &fonts::Font0, k * 1000 >= RED_FROM ? RED : (k * 1000 <= rpm ? TXT : DIM),
           lgfx::textdatum_t::top_center);
    }
    // tên máy ở góc trái trên (vùng vạch còn thấp)
    text(DEVICE_NAME, M, 2, &fonts::Font2, CYAN);
  }

  // ---------- 1 ô nhỏ: nhãn, đơn vị/ghi chú, số to, thanh ----------
  void tile(int i, const char* lab, uint16_t lc, const char* note, uint16_t nc, const char* val, uint16_t vc) {
    int x = M + i * (TL_W + TL_G);
    panel(x, TL_Y, TL_W, TL_H, lc);
    text(lab, x + 8, TL_Y + 7, &fonts::Font2, lc);
    text(note, x + TL_W - 8, TL_Y + 10, &fonts::Font0, nc, lgfx::textdatum_t::top_right);
    fitText(val, x + TL_W - 8, TL_Y + 42, &fonts::FreeSansBold18pt7b, vc, TL_W - 14, 1.0f, lgfx::textdatum_t::middle_right);
  }

  // ================= TRANG 1: DASH =================
  void dashScreen(const DashData& d, bool flashOn) {
    bgFill();
    bool shift = d.rpm >= SHIFT_AT;
    tach(d.rpm, flashOn);
    char b[20];

    // ---- RPM ----
    if (vis(CL_Y, CL_H)) {
      bool hot = shift && flashOn;
      panel(RP_X, CL_Y, RP_W, CL_H, shift ? RED : CYAN, hot ? RED_BG : PANEL);
      text("RPM", RP_X + 10, CL_Y + 7, &fonts::Font2, shift ? RED : CYAN);
      if (shift) text("SHIFT", RP_X + 46, CL_Y + 7, &fonts::Font2, hot ? TXT : RED);
      else { snprintf(b, sizeof b, "MAX %d", (int)d.rpmPeak); text(b, RP_X + 46, CL_Y + 10, &fonts::Font0, DIM); }
      snprintf(b, sizeof b, "%d", ((int)d.rpm / 10) * 10);
      text(b, RP_X + RP_W - 10, CL_Y + CL_H / 2 + 11, &fonts::Font7, shift ? (hot ? TXT : RED) : TXT, lgfx::textdatum_t::middle_right);
    }

    // ---- KM/H ----
    if (vis(CL_Y, CL_H)) {
      panel(SP_X, CL_Y, SP_W, CL_H, LIME);
      text("KM/H", SP_X + 10, CL_Y + 7, &fonts::Font2, LIME);
      const char* gs; uint16_t gc; char gb[12];
      if (d.gpsSt == 0) { gs = "RPM"; gc = DIM; }
      else if (d.gpsSt == 1) { gs = "GPS"; gc = RED; }
      else if (d.gpsSt == 2) { gs = "GPS.."; gc = AMBER; }
      else { snprintf(gb, sizeof gb, "GPS%d", d.sats); gs = gb; gc = GREEN; }
      text(gs, SP_X + SP_W - 8, CL_Y + 10, &fonts::Font0, gc, lgfx::textdatum_t::top_right);
      snprintf(b, sizeof b, "%d", (int)roundf(d.kmh < 0 ? 0 : d.kmh));
      fitText(b, SP_X + SP_W - 8, CL_Y + CL_H / 2 + 11, &fonts::Font7, TXT, SP_W - 14, 1.0f, lgfx::textdatum_t::middle_right);
    }

    // ---- 3 ô: TPS – AFR – VOLT ----
    if (vis(TL_Y, TL_H)) {
      int bx, by = TL_Y + TL_H - 11, bw = TL_W - 16;
      // TPS
      snprintf(b, sizeof b, "%d", (int)roundf(d.tps));
      tile(0, "TPS", ORANGE, "%", DIM, b, TXT);
      bx = M + 8;
      bar(bx, by, bw, 5, d.tps / 100.0f, ORANGE);

      // AFR
      bool afrOk = !isnan(d.afr);
      uint16_t ac = afrCol(d.afr);
      const char* st = !afrOk ? "" : (d.afr < AFR_RICH ? "GIAU" : (d.afr > AFR_LEAN ? "NGHEO" : "OK"));
      if (afrOk) snprintf(b, sizeof b, "%.1f", d.afr); else strcpy(b, "--.-");
      bool leanFlash = afrOk && d.afr > AFR_LEAN && d.rpm > 1500;
      tile(1, "AFR", CYAN, st, ac, b, !afrOk ? MUTED : (leanFlash && !flashOn ? TXT : ac));
      bx = M + TL_W + TL_G + 8;
      s.fillRoundRect(bx, by - yo, bw, 5, 2, TRACK);
      // vạch màu cố định: giàu | công suất | tiết kiệm | nghèo
      auto X = [&](float a) { return bx + (int)(bw * frac(a, AFR_BAR_MIN, AFR_BAR_MAX)); };
      s.fillRect(bx + 2, by + 6 - yo, X(AFR_RICH) - bx - 2, 1, C(0x1a3a70));
      s.fillRect(X(AFR_RICH), by + 6 - yo, X(13.5f) - X(AFR_RICH), 1, GREEN_DK);
      s.fillRect(X(13.5f), by + 6 - yo, X(AFR_LEAN) - X(13.5f), 1, C(0x2a3a10));
      s.fillRect(X(AFR_LEAN), by + 6 - yo, bx + bw - 2 - X(AFR_LEAN), 1, RED_DK);
      s.fillRect(X(AFR_STOICH) - 1, by - 2 - yo, 2, 9, DIM);          // vạch 14.7
      if (afrOk) {
        int px = X(d.afr);
        s.fillRoundRect(px - 3, by - 2 - yo, 6, 9, 2, ac);             // con trỏ
      }

      // VOLT
      uint16_t vc = TXT;
      if (isnan(d.vbat)) strcpy(b, "--.-");
      else {
        snprintf(b, sizeof b, "%.1f", d.vbat);
        if (d.vbat < VBAT_LOW) vc = flashOn ? RED : TXT; else if (d.vbat > VBAT_HIGH) vc = AMBER;
      }
      bool vlow = !isnan(d.vbat) && d.vbat < VBAT_LOW;
      tile(2, "VOLT", vlow ? RED : GREEN, "V", DIM, b, vc);
      bx = M + 2 * (TL_W + TL_G) + 8;
      bar(bx, by, bw, 5, isnan(d.vbat) ? 0 : frac(d.vbat, 10, 15), vlow ? RED : GREEN);
    }

    // ---- 4 nút MAP ----
    if (vis(MB_Y, MB_H)) {
#if MAP_SWITCH
      for (int i = 0; i < 4; i++) {
        int x = M + i * (MB_W + MB_G);
        bool sel = i == d.selMap;
        bool run = sel && d.mapIdx == i && !d.mapBusy;
        uint16_t fill = run ? GREEN_DK : (sel ? AMBER_DK : PANEL);
        uint16_t edge = run ? GREEN : (sel ? AMBER : EDGE);
        uint16_t tc = run ? GREEN : (sel ? AMBER : DIM);
        tint(x, MB_Y, MB_W, MB_H, 6, fill);
        s.drawRoundRect(x, MB_Y - yo, MB_W, MB_H, 6, edge);
        snprintf(b, sizeof b, "MAP %d", i + 1);
        text(b, x + MB_W / 2, MB_Y + MB_H / 2 + 1, &fonts::Font2, tc, lgfx::textdatum_t::middle_center);
      }
#else
      panel(M, MB_Y, 320 - 2 * M, MB_H);
      if (d.curveNo > 0) snprintf(b, sizeof b, "ECU No.%d", d.curveNo); else strcpy(b, "ECU No.-");
      text(b, M + 10, MB_Y + MB_H / 2 + 1, &fonts::Font2, DIM, lgfx::textdatum_t::middle_left);
      text("FW " FW_VERSION, 320 - M - 10, MB_Y + MB_H / 2 + 1, &fonts::Font0, MUTED, lgfx::textdatum_t::middle_right);
#endif
    }

    if (shift && flashOn) {        // viền đỏ nháy khi tới vòng tua lên số
      s.fillRect(0, 0 - yo, 320, 3, RED); s.fillRect(0, 237 - yo, 320, 3, RED);
      s.fillRect(0, 0 - yo, 3, 240, RED); s.fillRect(317, 0 - yo, 3, 240, RED);
    }
  }

  // ================= TRANG 2: DATA (toàn bộ gói ECU, tối đa 56 byte) =================
  void dataScreen(const DashData& d, const RawView& v) {
    bgFill();
    char b[72];
    if (vis(0, 22)) {
      snprintf(b, sizeof b, "DU LIEU ECU (%d byte)", v.len);
      text(b, M, 3, &fonts::FreeSansBold9pt7b, TXT);
    }
    auto role = [&](int i) -> uint16_t {
      if (i == 0 || i == v.len - 1 || i == v.len - 2) return MUTED;
      if (i == RPM_IDX || (RPM_16BIT && i == RPM_IDX + 1)) return CYAN;
      if (i == TPS_IDX || (TPS_16BIT && i == TPS_IDX + 1)) return ORANGE;
      if (i == VOLT_IDX || (VOLT_16BIT && i == VOLT_IDX + 1)) return GREEN;
#if AFR_SOURCE == 1
      if (i == AFR_IDX || (AFR_16BIT && i == AFR_IDX + 1)) return LIME;
#endif
      return DIM;
    };
    for (int i = 0; i < v.len && i < 56; i++) {
      int x = M + (i % DT_C) * (DT_W + DT_G), y = DT_Y + (i / DT_C) * (DT_H + DT_G);
      if (!vis(y, DT_H)) continue;
      bool ch = v.changed[i];
      uint16_t rc = role(i);
      tint(x, y, DT_W, DT_H, 3, ch ? AMBER_DK : PANEL);
      s.drawRoundRect(x, y - yo, DT_W, DT_H, 3, ch ? AMBER : (rc != DIM && rc != MUTED ? rc : EDGE));
      snprintf(b, sizeof b, "%d", i);
      text(b, x + 3, y + 2, &fonts::Font0, rc);
      snprintf(b, sizeof b, "%02X", v.b[i]);
      text(b, x + DT_W - 3, y + DT_H, &fonts::Font2, ch ? AMBER : TXT, lgfx::textdatum_t::bottom_right);
    }
    if (!v.have && vis(100, 40)) text("CHUA CO GOI DU LIEU", 160, 120, &fonts::Font2, RED, lgfx::textdatum_t::middle_center);
    // dòng cuối: giá trị đang đọc
    const int iy = 240 - 15;
    if (vis(iy, 15)) {
      char vb[8], ab[8];
      if (isnan(d.vbat)) strcpy(vb, "--"); else snprintf(vb, sizeof vb, "%.2f", d.vbat);
      if (isnan(d.afr)) strcpy(ab, "--"); else snprintf(ab, sizeof ab, "%.1f", d.afr);
      snprintf(b, sizeof b, "RPM %d  TPS %d%%  V %s  AFR %s  OK %lu", (int)d.rpm, (int)roundf(d.tps), vb, ab,
               (unsigned long)v.good);
      text(b, M, iy + 3, &fonts::Font0, DIM);
    }
  }

  // ================= TRANG REMAP XĂNG / LỬA: CẢ BẢNG 14 x 30 =================
  //   kiểu A (MÀU): bản đồ màu cả bảng, số của ô đang chọn hiện lớn bên dưới
  //   kiểu B (SỐ) : đủ 14 hàng có số, 10 cột RPM / trang (3 trang)
  static uint32_t heatRGB(float t) {                    // xanh lá -> vàng -> cam -> đỏ
    t = clampf(t, 0, 1);
    uint32_t a, b; float u;
    if (t < 0.35f) { a = 0x22a03c; b = 0xc8d228; u = t / 0.35f; }
    else if (t < 0.65f) { a = 0xc8d228; b = 0xf0961e; u = (t - 0.35f) / 0.30f; }
    else { a = 0xf0961e; b = 0xe14628; u = (t - 0.65f) / 0.35f; }
    uint32_t o = 0;
    for (int sh = 0; sh <= 16; sh += 8) { int x = (a >> sh) & 255, y = (b >> sh) & 255; o |= (uint32_t)(x + (y - x) * u) << sh; }
    return o;
  }
  static uint16_t heat(float t) { return C(heatRGB(t)); }
  // dòng trạng thái nhỏ dùng chung
  uint16_t mapStatus(const DashData& d, const MapView& v, char* b, int n, bool shortTxt) {
    const float k = v.fuel ? 0.01f : 0.1f;
    int sr = v.row, sc = v.sel;
    bool dt = v.dirty && sr >= 0 && sc >= 0 && v.dirty[sr][sc];
    if (v.msg && v.msg[0]) { strncpy(b, v.msg, n - 1); b[n - 1] = 0; return v.msgOk ? GREEN : RED; }
    if (dt && v.orig) { snprintf(b, n, v.fuel ? "goc %.2f | %d o sua" : "goc %.1f | %d o sua", v.orig[sr][sc] * k, v.nDirty); return ORANGE; }
    if (v.nDirty) { snprintf(b, n, shortTxt ? "%d o chua gui" : "%d o chua gui | giu - 3s=bo", v.nDirty); return ORANGE; }
    if (!v.ecu) { strcpy(b, shortTxt ? "so file PC" : "so file PC - bam DOC ECU"); return MUTED; }
    if (v.liveRow >= 0) { snprintf(b, n, "XE %d rpm TPS %d%%", (int)d.rpm, (int)roundf(d.tps)); return GREEN; }
    if (v.fromSave) { strcpy(b, shortTxt ? "ban luu ESP32" : "ban da luu trong ESP32"); return GREEN; }
    strcpy(b, shortTxt ? "so trong ECU" : "so dang co trong ECU"); return GREEN;
  }
  void selRange(const MapView& v, int& r0, int& r1, int& c0, int& c1) {
    int ra = v.row, rb = v.r2 < 0 ? v.row : v.r2, ca = v.sel, cb = v.c2 < 0 ? v.sel : v.c2;
    r0 = ra < rb ? ra : rb; r1 = ra < rb ? rb : ra; c0 = ca < cb ? ca : cb; c1 = ca < cb ? cb : ca;
  }
  void rangeTxt(const MapView& v, int r0, int r1, int c0, int c1, char* b, int n) {   // "4.20~4.51"
    const float k = v.fuel ? 0.01f : 0.1f;
    int lo = 32767, hi = -32768;
    for (int r = r0; r <= r1; r++) for (int c = c0; c <= c1; c++) { int x = v.T[r][c]; lo = x < lo ? x : lo; hi = x > hi ? x : hi; }
    const char* f1 = v.fuel ? "%.2f" : "%.1f";
    char x1[10], x2[10]; snprintf(x1, sizeof x1, f1, lo * k); snprintf(x2, sizeof x2, f1, hi * k);
    if (lo == hi) snprintf(b, n, "%s", x1); else snprintf(b, n, "%s~%s", x1, x2);
  }
  void mapScreen(const DashData& d, const MapView& v) {
    bgFill();
    char b[72];
    const char* title = v.fuel ? "REMAP XANG" : "REMAP LUA";
    uint16_t acc = v.fuel ? ORANGE : AMBER;
    const int sr = v.row, sc = v.sel, pg = sc >= 0 ? sc / NB_NC : 0;
    int r0, r1, c0, c1; selRange(v, r0, r1, c0, c1);
    const int nSel = (r1 - r0 + 1) * (c1 - c0 + 1);
    if (vis(0, 22)) {
      text(title, M, 3, &fonts::FreeSansBold9pt7b, TXT);
      int tw0 = tw(title, &fonts::FreeSansBold9pt7b);
      s.fillRect(M, 19 - yo, tw0, 2, acc);
      text(v.fuel ? "ms" : "do", M + tw0 + 6, 7, &fonts::Font0, DIM);
      tint(VB_X, 2, VB_W, 17, 4, CYAN_DK);                // nút đổi kiểu xem MÀU <-> SỐ
      s.drawRoundRect(VB_X, 2 - yo, VB_W, 17, 4, CYAN);
      text(v.numView ? "XEM MAU" : "XEM SO", VB_X + VB_W / 2, 11, &fonts::Font0, CYAN, lgfx::textdatum_t::middle_center);
      if (v.numView) {
        if (v.ecu) snprintf(b, sizeof b, "MAP %d  %d/3", v.mapNo, pg + 1); else snprintf(b, sizeof b, "FILE PC  %d/3", pg + 1);
        text(b, 320 - M, 7, &fonts::Font0, v.ecu ? GREEN : MUTED, lgfx::textdatum_t::top_right);
      } else if (v.ecu) { snprintf(b, sizeof b, "ECU MAP %d", v.mapNo); text(b, 320 - M, 7, &fonts::Font0, GREEN, lgfx::textdatum_t::top_right); }
      else text("FILE PC", 320 - M, 7, &fonts::Font0, MUTED, lgfx::textdatum_t::top_right);
    }
    const int16_t (*T)[MAPF_COLS] = v.T;
    const float k = v.fuel ? 0.01f : 0.1f;
    int lo = 32767, hi = -32768;                        // thang màu theo cả bảng
    for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++) { lo = T[r][c] < lo ? T[r][c] : lo; hi = T[r][c] > hi ? T[r][c] : hi; }
    auto tOf = [&](int r, int c) { return hi > lo ? (T[r][c] - lo) / (float)(hi - lo) : 0.0f; };
    auto inSel = [&](int r, int c) { return r >= r0 && r <= r1 && c >= c0 && c <= c1; };
    char rng[24]; if (sc >= 0) rangeTxt(v, r0, r1, c0, c1, rng, sizeof rng); else rng[0] = 0;

    if (!v.numView) {
      // ---------- KIỂU A: bản đồ màu ----------
      for (int r = 0; r < MAPF_ROWS; r++) {
        int y = HM_Y + r * HM_CH;
        if (!vis(y, HM_CH)) continue;
        if (MAPF_TPS[r]) snprintf(b, sizeof b, "%d", MAPF_TPS[r]); else strcpy(b, "ID");
        text(b, HM_X0 - 3, y + HM_CH / 2, &fonts::Font0, (r >= r0 && r <= r1) ? CYAN : DIM, lgfx::textdatum_t::middle_right);
        for (int c = 0; c < MAPF_COLS; c++) {
          int xa = hmX(c), w = hmX(c + 1) - xa;
          s.fillRect(xa, y - yo, w, HM_CH, heat(tOf(r, c)));
          if (nSel > 1 && inSel(r, c)) s.drawFastHLine(xa, y + HM_CH / 2 - yo, w, BG);       // vùng chọn: gạch ngang
          if (v.dirty && v.dirty[r][c]) s.fillRect(xa + w / 2 - 2, y + 3 - yo, 4, 4, BG);     // ô đã sửa: chấm đen
          if (r == v.liveRow && c == v.liveCol) s.drawRect(xa, y - yo, w, HM_CH, BG);          // ô xe đang chạy
        }
      }
      if (sc >= 0) {
        int xa = hmX(c0), xb = hmX(c1 + 1), ya = HM_Y + r0 * HM_CH, yb = HM_Y + (r1 + 1) * HM_CH;
        s.drawRect(xa - 2, ya - 2 - yo, xb - xa + 4, yb - ya + 4, CYAN); s.drawRect(xa - 1, ya - 1 - yo, xb - xa + 2, yb - ya + 2, CYAN);
      }
      const int ly = HM_Y + MAPF_ROWS * HM_CH + 3;
      if (vis(ly, 9)) {
        static const int8_t lc[] = {0, 9, 19, 29};
        for (int i = 0; i < 4; i++) {
          int c = lc[i], cx = (hmX(c) + hmX(c + 1)) / 2;
          if (MAPF_RPM[c] >= 1000) snprintf(b, sizeof b, "%dk", MAPF_RPM[c] / 1000); else snprintf(b, sizeof b, "%u", MAPF_RPM[c]);
          text(b, cx, ly, &fonts::Font0, DIM, i == 3 ? lgfx::textdatum_t::top_right : (i == 0 ? lgfx::textdatum_t::top_left : lgfx::textdatum_t::top_center));
        }
        if (sc >= 0) { int xa = hmX(c0), xb = hmX(c1 + 1); s.fillRect(xa, ly - yo, xb - xa, 3, CYAN); }
      }
      const int iy = 177, ih = 30;
      panel(M, iy, 320 - 2 * M, ih);
      if (vis(iy, ih) && sc >= 0) {
        bool dt = v.dirty && v.dirty[sr][sc];
        if (nSel == 1) {
          if (MAPF_TPS[sr]) snprintf(b, sizeof b, "TPS %d%% / %u rpm", MAPF_TPS[sr], MAPF_RPM[sc]);
          else snprintf(b, sizeof b, "IDLE / %u rpm", MAPF_RPM[sc]);
          text(b, M + 7, iy + 4, &fonts::Font2, acc);
          text(v.fuel ? "ms" : "do", 320 - M - 6, iy + ih - 6, &fonts::Font0, DIM, lgfx::textdatum_t::bottom_right);
          text(rng, 320 - M - 20, iy + ih / 2 + 1, &fonts::FreeSansBold12pt7b, dt ? ORANGE : CYAN, lgfx::textdatum_t::middle_right);
        } else {
          snprintf(b, sizeof b, "%d o: %u-%u rpm", nSel, MAPF_RPM[c0], MAPF_RPM[c1]);
          text(b, M + 7, iy + 4, &fonts::Font2, acc);
          text(rng, 320 - M - 8, iy + ih / 2 + 1, &fonts::FreeSansBold9pt7b, CYAN, lgfx::textdatum_t::middle_right);
        }
        uint16_t c2 = mapStatus(d, v, b, sizeof b, nSel > 1);
        if (nSel > 1 && !(v.msg && v.msg[0])) {
          char t0[6], t1[6];
          if (MAPF_TPS[r0]) snprintf(t0, sizeof t0, "%d%%", MAPF_TPS[r0]); else strcpy(t0, "IDLE");
          if (MAPF_TPS[r1]) snprintf(t1, sizeof t1, "%d%%", MAPF_TPS[r1]); else strcpy(t1, "IDLE");
          if (r0 == r1) snprintf(b, sizeof b, "TPS %s", t0); else snprintf(b, sizeof b, "TPS %s..%s", t0, t1); c2 = DIM;
        }
        text(b, M + 7, iy + 19, &fonts::Font0, c2);
      }
    } else {
      // ---------- KIỂU B: 14 hàng có số, 10 cột / trang ----------
      const int cp = pg * NB_NC;
      if (vis(NB_Y - 10, 9)) for (int i = 0; i < NB_NC; i++) {
        int c = cp + i, xa = nbX(i), xb = nbX(i + 1);
        snprintf(b, sizeof b, "%u", MAPF_RPM[c]);
        text(b, (xa + xb) / 2, NB_Y - 2, &fonts::Font0, (c >= c0 && c <= c1) ? CYAN : DIM, lgfx::textdatum_t::bottom_center);
      }
      for (int r = 0; r < MAPF_ROWS; r++) {
        int y = NB_Y + r * NB_CH;
        if (!vis(y, NB_CH)) continue;
        if (MAPF_TPS[r]) snprintf(b, sizeof b, "%d", MAPF_TPS[r]); else strcpy(b, "ID");
        text(b, NB_X0 - 3, y + NB_CH / 2, &fonts::Font0, (r >= r0 && r <= r1) ? CYAN : DIM, lgfx::textdatum_t::middle_right);
        for (int i = 0; i < NB_NC; i++) {
          int c = cp + i, xa = nbX(i), w = nbX(i + 1) - xa - 1;
          bool dt = v.dirty && v.dirty[r][c], sl = nSel > 1 && inSel(r, c);
          s.fillRect(xa, y - yo, w, NB_CH - 1, sl ? CYAN_DK : lerpCol(heatRGB(tOf(r, c)), 0x000000, 0.5f));
          float val = T[r][c] * k;
          if (v.fuel) snprintf(b, sizeof b, val < 10 ? "%.2f" : "%.1f", val); else snprintf(b, sizeof b, "%.1f", val);
          text(b, xa + w - 2, y + NB_CH / 2, &fonts::Font0, dt ? AMBER : (sl ? CYAN : TXT), lgfx::textdatum_t::middle_right);
          if (dt) s.fillRect(xa, y - yo, 2, NB_CH - 1, AMBER);                                // ô đã sửa: vạch vàng bên trái
          if (r == v.liveRow && c == v.liveCol) s.drawRect(xa, y - yo, w, NB_CH - 1, GREEN);  // ô xe đang chạy
        }
      }
      if (sc >= 0) {
        int i0 = c0 - cp, i1 = c1 - cp;
        i0 = i0 < 0 ? 0 : i0; i1 = i1 > NB_NC - 1 ? NB_NC - 1 : i1;
        if (i0 <= i1) {
          int xa = nbX(i0) - 1, xb = nbX(i1 + 1), ya = NB_Y + r0 * NB_CH - 1, yb = NB_Y + (r1 + 1) * NB_CH;
          s.drawRect(xa, ya - yo, xb - xa, yb - ya, CYAN); s.drawRect(xa + 1, ya + 1 - yo, xb - xa - 2, yb - ya - 2, CYAN);
        }
      }
      const int iy = NB_Y + MAPF_ROWS * NB_CH + 2, ih = MB_Y - 3 - iy;
      panel(M, iy, 320 - 2 * M, ih);
      if (vis(iy, ih) && sc >= 0) {
        bool dt = v.dirty && v.dirty[sr][sc];
        if (nSel > 1) snprintf(b, sizeof b, "%d o: %s", nSel, rng);
        else if (MAPF_TPS[sr]) snprintf(b, sizeof b, "%d%%/%u: %s", MAPF_TPS[sr], MAPF_RPM[sc], rng);
        else snprintf(b, sizeof b, "ID/%u: %s", MAPF_RPM[sc], rng);
        text(b, M + 6, iy + ih / 2 + 1, &fonts::Font2, (dt && nSel == 1) ? ORANGE : CYAN, lgfx::textdatum_t::middle_left);
        uint16_t c2 = mapStatus(d, v, b, 22, true);
        text(b, 320 - M - 6, iy + ih / 2 + 1, &fonts::Font0, c2, lgfx::textdatum_t::middle_right);
      }
    }
    // nút:  [NHẬP SỐ]   [LƯU / GỬI / ĐỌC]   ([TRANG] ở kiểu SỐ)
    bool ed = v.ecu && !v.busy && sc >= 0;
    tblBtn(M, KB_LW, "NHAP SO", ed ? TXT : MUTED, ed ? CYAN : TRACK, ed ? CYAN_DK : PANEL);
    const int mx = M + KB_LW + 6, mw = v.numView ? 320 - M - KB_RW - 6 - mx : 320 - M - mx;
    char lb[28]; uint16_t fg = acc, eg = acc, fl = AMBER_DK;
    if (v.busy) { strcpy(lb, v.busyTxt); fg = MUTED; eg = TRACK; fl = PANEL; }
    else if (!v.ecu) { strcpy(lb, v.fuel ? "DOC XANG ECU" : "DOC LUA ECU"); fg = eg = CYAN; fl = CYAN_DK; }
    else if (v.nDirty && !v.saved) { snprintf(lb, sizeof lb, "LUU (%d o)", v.nDirty); fg = eg = GREEN; fl = GREEN_DK; }
    else if (v.nDirty && v.canSend) { snprintf(lb, sizeof lb, "GUI ECU (giu 2s)"); fg = eg = RED; fl = RED_BG; }
    else if (v.nDirty) { strcpy(lb, "GUI TAT"); fg = MUTED; eg = TRACK; fl = PANEL; }
    else { strcpy(lb, "DOC LAI TU ECU"); fg = eg = CYAN; fl = CYAN_DK; }
    tblBtn(mx, mw, lb, fg, eg, fl);
    if (v.holdFrac > 0 && vis(MB_Y, MB_H)) s.fillRect(mx + 6, MB_Y + MB_H - 5 - yo, (int)((mw - 12) * clampf(v.holdFrac, 0, 1)), 3, RED);
    if (v.numView) { snprintf(b, sizeof b, "TRANG %d", pg + 1 < 3 ? pg + 2 : 1); tblBtn(320 - M - KB_RW, KB_RW, b, TXT, EDGE); }
  }

  // ================= BÀN PHÍM SỐ =================
  static const char* kpLabel(int i, int mode) {
    static const char* L[16] = {"7", "8", "9", "XOA", "4", "5", "6", "", "1", "2", "3", "HUY", "-", "0", ".", "OK"};
    if (i == 7) return mode == 0 ? "KIEU =" : (mode == 1 ? "KIEU %" : "KIEU +");
    return L[i];
  }
  void keypad(const KpView& k) {
    bgFill();
    char b[48];
    uint16_t acc = k.fuel ? ORANGE : AMBER;
    panel(M, 2, 320 - 2 * M, KP_Y - 6);
    if (vis(2, KP_Y - 6)) {
      text(k.title, M + 6, 6, &fonts::Font0, acc);
      static const char* MT[3] = {"GAN SO =", "THEM %", "THEM +/-"};
      text(MT[k.mode], M + 6, 27, &fonts::Font2, CYAN, lgfx::textdatum_t::middle_left);
      const char* unit = k.mode == 1 ? "%" : (k.fuel ? "ms" : "do");
      snprintf(b, sizeof b, "%s%s", k.neg ? "-" : (k.mode ? "+" : ""), k.buf[0] ? k.buf : "_");
      text(unit, 320 - M - 6, 33, &fonts::Font2, DIM, lgfx::textdatum_t::bottom_right);
      text(b, 320 - M - 30, 27, &fonts::FreeSansBold12pt7b, TXT, lgfx::textdatum_t::middle_right);
      snprintf(b, sizeof b, "dang %s", k.cur);
      text(b, M + 6, 42, &fonts::Font0, DIM);
      text(k.pre, 320 - M - 6, 42, &fonts::Font0, k.preWarn ? AMBER : GREEN, lgfx::textdatum_t::top_right);
    }
    for (int i = 0; i < 16; i++) {
      int col = i % 4, row = i / 4, x = M + col * (KP_W + KP_G), y = KP_Y + row * (KP_H + KP_G);
      if (!vis(y, KP_H)) continue;
      uint16_t fg = TXT, ed = EDGE, fl = PANEL;
      if (i == 3) { fg = ed = AMBER; fl = AMBER_DK; }
      else if (i == 7) { fg = ed = CYAN; fl = CYAN_DK; }
      else if (i == 11) { fg = ed = RED; fl = RED_BG; }
      else if (i == 15) { fg = ed = GREEN; fl = GREEN_DK; }
      else if (i == 12 && k.mode == 0) { fg = MUTED; ed = TRACK; }
      tint(x, y, KP_W, KP_H, 6, fl);
      s.drawRoundRect(x, y - yo, KP_W, KP_H, 6, ed);
      const char* L = kpLabel(i, k.mode);
      bool digit = (L[0] >= '0' && L[0] <= '9') || ((L[0] == '.' || L[0] == '-') && !L[1]);
      text(L, x + KP_W / 2, y + KP_H / 2 + 1, digit ? (const lgfx::IFont*)&fonts::FreeSansBold12pt7b : (const lgfx::IFont*)&fonts::Font2, fg, lgfx::textdatum_t::middle_center);
    }
  }

  // ================= TRANG BẢNG ECU (dữ liệu thô đọc từ ECU) =================
  void tblBtn(int x, int w, const char* label, uint16_t fg, uint16_t edge, uint16_t fill = PANEL) {
    if (!vis(MB_Y, MB_H)) return;
    tint(x, MB_Y, w, MB_H, 6, fill);
    s.drawRoundRect(x, MB_Y - yo, w, MB_H, 6, edge);
    text(label, x + w / 2, MB_Y + MB_H / 2 + 1, &fonts::Font2, fg, lgfx::textdatum_t::middle_center);
  }
  void tableScreen(const DashData& d, const TblView& v) {
    bgFill();
    char b[72];
    const char* title = "BANG ECU";
    uint16_t acc = v.fuel ? ORANGE : AMBER;
    if (vis(0, 22)) {
      text(title, M, 3, &fonts::FreeSansBold9pt7b, TXT);
      s.fillRect(M, 19 - yo, tw(title, &fonts::FreeSansBold9pt7b), 2, acc);
      text(v.ofs >= 0 && !v.cdi ? "CHI DOC - DU DOAN" : "CHI DOC", 320 - M, 7, &fonts::Font0, v.ofs >= 0 && !v.cdi ? AMBER : MUTED,
           lgfx::textdatum_t::top_right);
    }
    const int gy = 26, gh = 152;                       // vùng nội dung
    const int iy = 182, ih = 25;                       // dòng thông tin
    if (v.st == TB_NONE || v.st == TB_READING || v.st == TB_FAIL) {
      panel(M, gy, 320 - 2 * M, gh + ih + 4);
      if (vis(gy, gh + ih + 4)) {
        const char* m1; const char* m2; uint16_t c1;
        if (v.st == TB_READING) { m1 = "DANG DOC BANG..."; c1 = AMBER; snprintf(b, sizeof b, "Da nhan %d byte", v.rxNow); m2 = b; }
        else if (v.st == TB_FAIL) { m1 = "ECU KHONG TRA LOI"; c1 = RED; m2 = "Lenh doc bang co the khac voi CDI cu"; }
        else { m1 = "CHUA DOC BANG"; c1 = TXT; m2 = v.linkOk ? "Bam DOC BANG (xe dung yen / ralanti)" : "Chua ket noi ECU"; }
        text(m1, 160, gy + 70, &fonts::FreeSansBold12pt7b, c1, lgfx::textdatum_t::middle_center);
        text(m2, 160, gy + 100, &fonts::Font2, DIM, lgfx::textdatum_t::middle_center);
      }
    } else if (v.ofs < 0) {                            // chưa biết vị trí bảng -> HEX
      panel(M, gy, 320 - 2 * M, gh);
      if (vis(gy, gh)) {
        const int per = 64, start = v.page * per;
        for (int i = 0; i < per && start + i < v.len; i++) {
          int r = i / 8, c = i % 8, y = gy + 4 + r * 18;
          if (c == 0) { snprintf(b, sizeof b, "%04d", start + i); text(b, M + 4, y + 4, &fonts::Font0, MUTED); }
          snprintf(b, sizeof b, "%02X", v.buf[start + i]);
          bool ch = false;
          for (int k = 0; k < v.diffList; k++) if (v.diffOfs[k] == start + i) { ch = true; break; }
          if (ch) tint(M + 33 + c * 33, y - 1, 22, 17, 3, AMBER_DK);
          text(b, M + 36 + c * 33, y, &fonts::Font2, ch ? AMBER : TXT);
        }
      }
    } else {                                           // bảng đã biết: 1 HÀNG / trang, 6 x 5 ô
      const int NC = 6, G = 3, cw = (320 - 2 * M - (NC - 1) * G) / NC, chh = (gh - 4 * G) / 5;
      int row = v.page;
      for (int col = 0; col < v.cols; col++) {
        int x = M + (col % NC) * (cw + G), y = gy + (col / NC) * (chh + G);
        if (!vis(y, chh)) continue;
        bool cur = v.cdi && row == v.curRow;
        tint(x, y, cw, chh, 4, PANEL);
        s.drawRoundRect(x, y - yo, cw, chh, 4, cur ? GREEN : EDGE);
        int ax = v.axisOfs >= 0 ? v.axisOfs + 2 * col : -1;          // nhãn: vòng tua
        if (ax >= 0 && ax + 1 < v.len) snprintf(b, sizeof b, "%u", (unsigned)(((v.buf[ax] << 8) | v.buf[ax + 1]) * v.axisScale));
        else snprintf(b, sizeof b, "#%d", col + 1);
        text(b, x + 3, y + 2, &fonts::Font0, DIM);
        int p = v.ofs + (row * v.cols + col) * (v.w16 ? 2 : 1);
        uint32_t rv = v.w16 ? ((v.buf[p] << 8) | v.buf[p + 1]) : v.buf[p];
        uint16_t vc = cur ? GREEN : TXT;
        if (v.fuel) {
          float pc = rv * FUEL_SCALE;
          snprintf(b, sizeof b, "%.0f", pc);
          if (pc > 100.5f) vc = BLUE; else if (pc < 99.5f) vc = ORANGE;   // giàu hơn zin = xanh, nghèo hơn = cam
        } else if (v.cdi) snprintf(b, sizeof b, "%.1f", (rv - 64) * 360.0f / 1024.0f);
        else snprintf(b, sizeof b, "%.1f", rv * IGN_SCALE);
        text(b, x + cw - 3, y + chh + 1, &fonts::Font2, vc, lgfx::textdatum_t::bottom_right);
      }
    }
    // dòng thông tin
    if ((v.st == TB_DONE) && vis(iy, ih)) {
      panel(M, iy, 320 - 2 * M, ih);
      if (v.ofs >= 0) {
        if (v.cdi) snprintf(b, sizeof b, "LUA No.%d (do)  |  CDI  |  %d/%d", v.page + 1, v.page + 1, v.pages);
        else snprintf(b, sizeof b, "HANG %d/%d  %s  | byte %d | DU DOAN", v.page + 1, v.pages, v.fuel ? "XANG %" : "LUA do",
                      v.ofs + v.page * v.cols * (v.w16 ? 2 : 1));
      } else
      {
        if (v.hasPrev && v.diffN == 0) snprintf(b, sizeof b, "%lu byte | GIONG LAN TRUOC | %d/%d", (unsigned long)v.total, v.page + 1, v.pages);
        else if (v.hasPrev && v.diffList > 0)
          snprintf(b, sizeof b, "KHAC %d byte: @%d %02X->%02X | %d/%d", v.diffN, v.diffOfs[0], v.diffOld[0], v.buf[v.diffOfs[0]],
                   v.page + 1, v.pages);
        else snprintf(b, sizeof b, "HEX %lu byte  sum %s  trang %d/%d", (unsigned long)v.total, v.sumOk ? "OK" : "?",
                      v.page + 1, v.pages);
      }
      text(v.msg && v.msg[0] ? v.msg : b, M + 8, iy + 8, &fonts::Font0, v.msg && v.msg[0] ? GREEN : DIM);
    }
    // nút: <  DOC BANG  >
    bool busy = v.st == TB_READING;
    bool nav = v.st == TB_DONE && v.pages > 1;
    const int bw = 60, mw = 320 - 2 * M - 2 * bw - 12;
    tblBtn(M, bw, "<", nav ? TXT : MUTED, nav ? EDGE : TRACK);
    tblBtn(M + bw + 6, mw, busy ? "DANG DOC.." : (v.st == TB_DONE ? "DOC LAI" : "DOC BANG"),
           busy || !v.linkOk ? MUTED : acc, busy || !v.linkOk ? TRACK : acc, busy || !v.linkOk ? PANEL : AMBER_DK);
    tblBtn(M + bw + 6 + mw + 6, bw, ">", nav ? TXT : MUTED, nav ? EDGE : TRACK);
  }

  // ================= TRANG 3: RX (byte thô trên dây ECU) =================
  void rxScreen(const DashData& d, const RxView& v) {
    bgFill();
    char b[72];
    if (vis(0, 22)) {
      text("BYTE NHAN THO", M, 3, &fonts::FreeSansBold9pt7b, TXT);
      s.fillRect(M, 19 - yo, tw("BYTE NHAN THO", &fonts::FreeSansBold9pt7b), 2, CYAN);
    }
    // bộ đếm
    const int cy = 26, ch = 46;
    panel(M, cy, 320 - 2 * M, ch);
    if (vis(cy, ch)) {
      snprintf(b, sizeof b, "Nhan: %lu byte   (byte cuoi %lu ms truoc)", (unsigned long)v.total,
               (unsigned long)(v.total ? v.lastByteAgo : 0));
      text(b, M + 8, cy + 5, &fonts::Font0, v.total ? TXT : RED);
      snprintf(b, sizeof b, "Lenh hoi: %lu (69 %02X ..)  Tra loi MAP: %lu", (unsigned long)v.polls, v.pollNo,
               (unsigned long)v.mapReplies);
      text(b, M + 8, cy + 18, &fonts::Font0, DIM);
      snprintf(b, sizeof b, "Goi A1..5E: dung %lu  sai checksum %lu", (unsigned long)v.good, (unsigned long)v.bad);
      text(b, M + 8, cy + 31, &fonts::Font0, v.good ? GREEN : (v.bad ? AMBER : RED));
    }
    // 64 byte gần nhất: 8 cột x 8 hàng, A1 tô xanh, 5E tô vàng, AB/54 (trả lời map) tô xám
    const int gy = cy + ch + 4, gh = 240 - gy - 3;
    panel(M, gy, 320 - 2 * M, gh);
    if (vis(gy, gh)) {
      for (int i = 0; i < v.n; i++) {
        int x = M + 10 + (i % 8) * 37, y = gy + 6 + (i / 8) * 17;
        uint8_t c = v.log[i];
        uint16_t col = c == 0xA1 ? CYAN : (c == 0x5E ? AMBER : ((c == 0xAB || c == 0x54) ? MUTED : TXT));
        snprintf(b, sizeof b, "%02X", c);
        text(b, x, y, &fonts::Font2, col);
      }
      if (!v.n) text("CHUA NHAN DUOC BYTE NAO", 160, gy + gh / 2, &fonts::Font2, RED, lgfx::textdatum_t::middle_center);
    }
  }
};

template <class DISP, class SPR, class FN>
void renderFrame(DISP& disp, SPR* bands[2], FN drawFn) {
  int bh = bands[0]->height();
  int idx = 0;
  for (int y = 0; y < 240; y += bh) {
    SPR& b = *bands[idx];
    Painter<SPR> p(b, y);
    drawFn(p);
    disp.waitDMA();
    b.pushSprite(&disp, 0, y);
    idx ^= 1;
  }
  disp.waitDMA();
}
} // namespace ui

// #####################################################################
// PHẦN CỨNG MÀN HÌNH CYD
// #####################################################################
class LGFX : public lgfx::LGFX_Device {
#if USE_ST7789
  lgfx::Panel_ST7789 _panel;
#else
  lgfx::Panel_ILI9341 _panel;
#endif
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;
  lgfx::Touch_XPT2046 _touch;
public:
  LGFX() {
    { auto cfg = _bus.config();
      cfg.spi_host = SPI2_HOST; cfg.spi_mode = 0;
      cfg.freq_write = 40000000; cfg.freq_read = 16000000;
      cfg.spi_3wire = false; cfg.use_lock = true; cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = 14; cfg.pin_mosi = 13; cfg.pin_miso = 12; cfg.pin_dc = 2;
      _bus.config(cfg); _panel.setBus(&_bus); }
    { auto cfg = _panel.config();
      cfg.pin_cs = 15; cfg.pin_rst = -1; cfg.pin_busy = -1;
      cfg.panel_width = 240; cfg.panel_height = 320;
      cfg.offset_x = 0; cfg.offset_y = 0; cfg.offset_rotation = 0;
      cfg.readable = true; cfg.invert = PANEL_INVERT; cfg.rgb_order = PANEL_BGR;
      cfg.dlen_16bit = false; cfg.bus_shared = false;
      _panel.config(cfg); }
    { auto cfg = _light.config();
      cfg.pin_bl = 21; cfg.invert = false; cfg.freq = 44100; cfg.pwm_channel = 7;
      _light.config(cfg); _panel.setLight(&_light); }
    { auto cfg = _touch.config();
      cfg.spi_host = SPI3_HOST; cfg.freq = 1000000;
      cfg.pin_sclk = 25; cfg.pin_mosi = 32; cfg.pin_miso = 39; cfg.pin_cs = 33; cfg.pin_int = 36;
      cfg.bus_shared = false;
      cfg.x_min = 200; cfg.x_max = 3700; cfg.y_min = 240; cfg.y_max = 3800;
      cfg.offset_rotation = 0;
      _touch.config(cfg); _panel.setTouch(&_touch); }
    setPanel(&_panel);
  }
};

LGFX tft;
LGFX_Sprite bandA(&tft), bandB(&tft);
LGFX_Sprite* bands[2] = { &bandA, &bandB };
DashData d, show;
RawView raw;
Preferences prefs;
float rpmPeak = 0;
enum { SCR_DASH = 0, SCR_FUEL, SCR_IGN, SCR_ECUTBL, SCR_DATA, SCR_RX, SCREENS };
int mapRow[2] = {13, 13};        // hàng TPS của ô đang chọn: [0] xăng, [1] lửa (13 = IDLE)
RxView rx;
uint8_t rxRing[RX_LOG]; int rxRingHead = 0;
uint32_t rxLastByteAt = 0, lastDataRx = 0;
int screen = SCR_DASH;
uint32_t sweepStart = 0;
bool sweepActive = STARTUP_SWEEP;
uint32_t lastRx = 0;
uint32_t byteChangeAt[ECU_FRAME] = {0};

// #####################################################################
// GIAO THỨC ECU REDLEO (UART)
// #####################################################################
volatile uint8_t pollMapNo = 2;          // No. map (1..9) đặt trong lệnh hỏi
uint32_t pollPauseUntil = 0;
static void ecuSendPoll() {
  uint8_t n = POLL_FOLLOW_MAP ? pollMapNo : 2;
  uint8_t sum = 0x69 + n;
  uint8_t req[5] = { 0x69, n, (uint8_t)~sum, sum, 0x05 };
  Serial2.write(req, sizeof req);
  rx.polls++; rx.pollNo = n;
}

uint8_t ecuBuf[ECU_FRAME];
int ecuPos = 0;
uint32_t ecuGood = 0, ecuBad = 0;

// gói hợp lệ: A1 ... <tổng byte 0..len-3> 5E
static bool ecuFrameOk(const uint8_t* b, int len) {
  if (len < 4 || b[0] != 0xA1 || b[len - 1] != 0x5E) return false;
  uint8_t sum = 0;
  for (int i = 0; i <= len - 3; i++) sum += b[i];
  return sum == b[len - 2];
}
// đọc 1 trường trong gói; false nếu vị trí nằm ngoài vùng dữ liệu
static bool ecuField(const uint8_t* f, int len, int idx, bool w16, uint16_t& out) {
  if (idx < 1 || idx + (w16 ? 1 : 0) > len - 3) return false;
  out = w16 ? (uint16_t)((f[idx] << 8) | f[idx + 1]) : f[idx];
  return true;
}

static void ecuOnFrame(const uint8_t* f, int len) {
  ecuGood++;
  uint32_t now = millis();
  for (int i = 0; i < len; i++) if (!raw.have || raw.len != len || raw.b[i] != f[i]) byteChangeAt[i] = now;
  memcpy(raw.b, f, len); raw.len = len; raw.have = true;

  uint16_t rpmRaw = 0, voltRaw = 0, tpsRaw = 0;
  if (ecuField(f, len, RPM_IDX, RPM_16BIT, rpmRaw)) {
#if RPM_MODE == 1
    d.rpm = (rpmRaw == 0 || rpmRaw == (RPM_16BIT ? 0xFFFF : 0xFF)) ? 0 : RPM_PERIOD_K / rpmRaw;
    if (d.rpm > 20000) d.rpm = 0;
#else
    d.rpm = rpmRaw * RPM_SCALE;
#endif
  } else d.rpm = 0;                                              // chưa cấu hình byte RPM
  if (ecuField(f, len, TPS_IDX, TPS_16BIT, tpsRaw))
    d.tps = constrain((tpsRaw - (float)TPS_RAW_MIN) * 100.0f / (TPS_RAW_MAX - TPS_RAW_MIN), 0.0f, 100.0f);
  float v = NAN;
  if (ecuField(f, len, VOLT_IDX, VOLT_16BIT, voltRaw)) {
    v = voltRaw * VOLT_SCALE + VOLT_OFFSET;
    d.vbat = isnan(d.vbat) ? v : d.vbat * 0.7f + v * 0.3f;
  }
#if AFR_SOURCE == 1
  uint16_t afrRaw = 0;
  if (ecuField(f, len, AFR_IDX, AFR_16BIT, afrRaw)) {
    raw.afrRaw = afrRaw;
    float a = afrRaw * AFR_SCALE + AFR_OFFSET;
    if (a < 6.0f || a > 25.0f) d.afr = NAN;                     // ngoài khoảng hợp lý -> không hiện
    else d.afr = isnan(d.afr) ? a : d.afr * 0.6f + a * 0.4f;
  } else d.afr = NAN;
#endif
  lastRx = now; lastDataRx = now;
#if ECU_DEBUG
  for (int i = 0; i < len; i++) DBG("%02X ", f[i]);
  DBG("| len=%d RPM=%u VoltRAW=%u V=%.2f TpsRAW=%u TPS=%.0f%%\n", len, rpmRaw, voltRaw, v, tpsRaw, d.tps);
#endif
}

/* nhận gói có độ dài thay đổi: gom byte từ A1, gặp 5E thì thử checksum.
   Độ dài chỉ được dùng khi 2 gói liên tiếp cùng độ dài (tránh nhầm byte 5E nằm giữa dữ liệu). */
int ecuLockLen = ECU_FRAME_LEN, ecuCandLen = 0, ecuCandCnt = 0;
static void ecuFeed(uint8_t c) {
  if (ecuPos == 0 && c != 0xA1) return;
  ecuBuf[ecuPos++] = c;
  if (c == 0x5E && ecuFrameOk(ecuBuf, ecuPos)) {
    int L = ecuPos;
    if (L == ecuLockLen) { ecuOnFrame(ecuBuf, L); ecuPos = 0; return; }
    if (ECU_FRAME_LEN == 0) {
      if (L == ecuCandLen) { if (++ecuCandCnt >= 2) { ecuLockLen = L; ecuOnFrame(ecuBuf, L); } }
      else { ecuCandLen = L; ecuCandCnt = 1; }
      ecuPos = 0; return;
    }
    // độ dài cố định mà gặp 5E sớm hơn: coi như dữ liệu, gom tiếp
  }
  if (ecuPos >= (ecuLockLen ? ecuLockLen : ECU_FRAME)) {         // quá dài: gói lỗi -> đồng bộ lại ở A1 kế tiếp
    ecuBad++;
    int k = 1;
    while (k < ecuPos && ecuBuf[k] != 0xA1) k++;
    memmove(ecuBuf, ecuBuf + k, ecuPos - k);
    ecuPos -= k;
  }
}

/* ------------------------------------------------------------------
 * ĐỌC BẢNG (XĂNG / LỬA) TỪ ECU – CHỈ ĐỌC
 * Gửi: TBL_READ_CMD <No.> <~sum> <sum> 05. Mọi byte ECU trả về được gom vào tblBuf
 * cho tới khi ngừng TBL_GAP_MS. Trong lúc đọc: ngừng lệnh hỏi + gói map.
 * ------------------------------------------------------------------ */
constexpr int TBL_MAX = 16384;          // ECU FI trả hơn 4096 byte
uint8_t tblBuf[TBL_MAX];
int tblLen = 0;
uint32_t tblTotal = 0;                 // tổng byte nhận (kể cả phần vượt bộ đệm)
uint8_t tblSt = TB_NONE;
uint32_t tblT0 = 0, tblLastByte = 0, tblMsgUntil = 0;
const char* tblMsg = "";
bool tblSumOk = false;
int tblPage[2] = {0, 0};               // trang đang xem: [0] xăng, [1] lửa
bool tblHex[2] = {false, false};       // true = xem dạng HEX (chạm dòng thông tin để đổi)
// SO SÁNH 2 LẦN ĐỌC: lần đọc trước nằm trong tblPrev (và file /dump.bin trong flash)
uint8_t tblPrev[TBL_MAX];
int tblPrevLen = 0;
bool fsOk = false;
constexpr int DIFF_MAX = 256;
uint16_t diffOfs[DIFF_MAX]; uint8_t diffOld[DIFF_MAX];
int diffN = 0, diffList = 0; bool diffHasPrev = false;
void tblPrevLoad() {
#if TBL_SAVE_FS
  if (!fsOk) return;
  File f = LittleFS.open("/dump.bin", "r");
  if (!f) return;
  tblPrevLen = f.read(tblPrev, TBL_MAX);
  f.close();
  DBG("[TBL] da nap lan doc truoc: %d byte\n", tblPrevLen);
#endif
}
void tblSaveCurrent() {
  memcpy(tblPrev, tblBuf, tblLen); tblPrevLen = tblLen;
#if TBL_SAVE_FS
  if (!fsOk) return;
  File f = LittleFS.open("/dump.bin", "w");
  if (!f) return;
  f.write(tblBuf, tblLen);
  f.close();
#endif
}
// so sánh lần đọc mới với lần trước, in danh sách ra Serial
void tblCompare() {
  diffN = 0; diffList = 0; diffHasPrev = tblPrevLen > 0;
  if (!diffHasPrev) return;
  int n = tblLen < tblPrevLen ? tblLen : tblPrevLen;
  for (int i = 0; i < n; i++) if (tblBuf[i] != tblPrev[i]) {
    if (diffList < DIFF_MAX) { diffOfs[diffList] = i; diffOld[diffList] = tblPrev[i]; diffList++; }
    diffN++;
  }
  DBG("[TBL] SO SANH voi lan truoc (%d byte): khac %d byte%s\n", tblPrevLen, diffN,
      tblLen != tblPrevLen ? " (do dai khac)" : "");
  for (int k = 0; k < diffList; k++) DBG("  @%d: %02X -> %02X\n", diffOfs[k], diffOld[k], tblBuf[diffOfs[k]]);
}
extern volatile uint8_t pollMapNo;

void tblStartRead() {
  if (tblSt == TB_READING) return;
  delay(30);
  while (Serial2.available()) Serial2.read();
  tblLen = 0; tblTotal = 0; tblSt = TB_READING; tblT0 = millis(); tblLastByte = 0;
  uint8_t n = pollMapNo, sum = TBL_READ_CMD + n;
  uint8_t req[5] = { TBL_READ_CMD, n, (uint8_t)~sum, sum, 0x05 };
  Serial2.write(req, sizeof req);
  DBG("[TBL] gui lenh doc: %02X %02X %02X %02X %02X\n", req[0], req[1], req[2], req[3], req[4]);
}
static void tblFinish() {
  if (tblLen == 0) { tblSt = TB_FAIL; DBG("[TBL] ECU khong tra loi\n"); return; }
  uint8_t sum = 0;
  for (int i = 0; i < tblLen - 2; i++) sum += tblBuf[i];
  tblSumOk = tblLen >= 3 && sum == tblBuf[tblLen - 2];
  tblSt = TB_DONE; tblPage[0] = tblPage[1] = 0;
  tblCompare();
  tblSaveCurrent();

  if (diffList > 0) { tblPage[0] = tblPage[1] = diffOfs[0] / 64; tblHex[0] = tblHex[1] = true; }   // nhảy tới byte khác đầu tiên
  tblMsg = !diffHasPrev ? "DA DOC XONG (lan dau)" : (diffN ? "DA DOC - CO BYTE KHAC (to vang)" : "DA DOC - GIONG HET LAN TRUOC");
  tblMsgUntil = millis() + 2500;
  // in HEX ra Serial Monitor để gửi phân tích
  DBG("[TBL] nhan %lu byte (giu %d), checksum %s\n", (unsigned long)tblTotal, tblLen, tblSumOk ? "OK" : "KHONG KHOP");
  for (int i = 0; i < tblLen; i += 32) {
    DBG("%04d:", i);
    for (int k = i; k < i + 32 && k < tblLen; k++) DBG(" %02X", tblBuf[k]);
    DBG("\n");
  }
}
// gọi trong readEcu: true = đang đọc bảng (byte thuộc về bảng)
static bool tblTick() {
  if (tblSt != TB_READING) return false;
  uint32_t now = millis();
  if (!tblLastByte && now - tblT0 > TBL_FIRST_MS) { tblFinish(); return false; }
  if (tblLastByte && now - tblLastByte > TBL_GAP_MS) { tblFinish(); return false; }
  return true;
}
// vị trí bảng: theo cấu hình, hoặc tự nhận dữ liệu 355 byte kiểu CDI Redleo (chỉ có bảng LỬA)
void tblLayout(bool fuel, TblView& v) {
  v.ofs = -1;
  v.cdi = false; v.axisScale = TBL_AXIS_SCALE;
  if (tblLen == 355 && tblBuf[0] == 0xAB && tblBuf[1] == 0x31 && tblSumOk) {        // CDI Redleo cũ: chỉ có bảng lửa
    if (!fuel) { v.ofs = 103; v.rows = 9; v.cols = 25; v.w16 = false; v.axisOfs = 15; v.cdi = true; v.axisScale = 1; }
  } else if (fuel) {
    if (FUEL_OFS >= 0) { v.ofs = FUEL_OFS; v.rows = FUEL_ROWS; v.cols = FUEL_COLS; v.w16 = FUEL_16BIT; v.axisOfs = TBL_AXIS_OFS; }
  } else {
    if (IGN_OFS >= 0) { v.ofs = IGN_OFS; v.rows = IGN_ROWS; v.cols = IGN_COLS; v.w16 = false; v.axisOfs = TBL_AXIS_OFS; }
  }
  if (v.cols > 30) v.ofs = -1;                                                       // 1 trang tối đa 30 ô
  if (tblHex[fuel ? 0 : 1]) v.ofs = -1;
  if (v.ofs >= 0 && v.ofs + v.rows * v.cols * (v.w16 ? 2 : 1) > tblLen) v.ofs = -1;   // không đủ dữ liệu
}

/* ------------------------------------------------------------------
 * BẢNG XĂNG / LỬA TRONG ECU – giao thức BẮT TỪ PHẦN MỀM REDLEO PC (28/11/2026)
 *  Mã bảng (id) theo map No.n (1..4):  XĂNG = 0x12 + 2(n-1)  (No.1 = 12, No.4 = 18 – đã bắt cả hai)
 *                                      LỬA  = 0x32 + 2(n-1)  (No.1 = 32 đã bắt)
 *  Đọc : 9A <id> <~sum> <sum> 05      (sum = 9A + id)
 *        XĂNG trả 843 byte: <id> + 840 (420 ô x 2 byte, cao trước) + <sum8 byte 0..840> + 1 byte
 *        LỬA  trả 423 byte: <id> + 420 (420 ô x 1 byte)            + <sum8 byte 0..420> + 1 byte
 *  Ghi : CD <id> + 420 byte + <~sum> <sum> A9   (sum = tổng byte 0..421 ; A9 = 425 & FF)
 *        XĂNG 2 gói: id = 7 hàng IDLE..30% ; id+1 = 7 hàng 40..100%.  LỬA 1 gói: id = cả 14 hàng
 *        ECU xác nhận mỗi gói bằng 2 byte: CD <id>.  Ghi xong ESP32 đọc lại để kiểm tra từng ô.
 *  Ô   : XĂNG ms = thô x 0.002 ; LỬA độ = (thô - 64) x 360/1024 ; hàng IDLE trước, 100% sau cùng
 * ------------------------------------------------------------------ */
struct TblLoc { int ofs = -1; bool idleFirst = true; int match = 0; int off = 0; };   // ofs >= 0 = đã đọc
TblLoc locFuel, locIgn;
int tblMapNo[2] = {0, 0};                     // map No. của bảng đang có: [0] xăng [1] lửa
uint16_t ecuFuel[MAPF_ROWS][MAPF_COLS];      // thô, theo hàng file (0 = 100% .. 13 = IDLE)
uint8_t  ecuIgn[MAPF_ROWS][MAPF_COLS];
uint16_t ecuFuel0[MAPF_ROWS][MAPF_COLS];     // số đang có trong ECU (lần đọc cuối)
uint8_t  ecuIgn0[MAPF_ROWS][MAPF_COLS];
uint8_t  dirtyFuel[MAPF_ROWS][MAPF_COLS], dirtyIgn[MAPF_ROWS][MAPF_COLS];
int16_t  dispFuel[MAPF_ROWS][MAPF_COLS], dispIgn[MAPF_ROWS][MAPF_COLS];
int16_t  origFuel[MAPF_ROWS][MAPF_COLS], origIgn[MAPF_ROWS][MAPF_COLS];     // số gốc ECU (hiển thị)   // giá trị hiển thị
#define IGN_OFF 64

inline int fuelRawFromMs100(int ms100) { return ms100 * 5; }                 // xăng: thô = ms / 0.002
inline int ms100FromFuelRaw(int raw) { return (int)lroundf(raw / 5.0f); }
inline int ignRawFromDeg10(int d10, int off) { return (int)lroundf(d10 * 1024.0f / 3600.0f) + off; }
inline int deg10FromIgnRaw(int raw, int off) { return (int)lroundf((raw - off) * 3600.0f / 1024.0f); }
inline uint8_t tblIdFor(bool fuel, int mapNo) { return (fuel ? 0x12 : 0x32) + 2 * (mapNo - 1); }
// map No. ECU đang chạy (1..4)
int curMapNo() {
  extern volatile int ecuMapCode; extern volatile uint8_t pollMapNo;
  int c = (ecuMapCode >= 0 && ecuMapCode < 4) ? ecuMapCode : (int)pollMapNo - 1;
  return c < 0 ? 1 : (c > 3 ? 4 : c + 1);
}

int countDirty(bool fuel) {
  int n = 0;
  for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++) n += fuel ? dirtyFuel[r][c] : dirtyIgn[r][c];
  return n;
}
// GIỚI HẠN AN TOÀN mỗi lần sửa (so với số ĐANG CÓ TRONG ECU) + giới hạn tuyệt đối
#define EDIT_FUEL_PCT   25       // xăng: tối đa +-25% so với số trong ECU
#define EDIT_FUEL_MIN   25       // xăng: không dưới 0.50 ms (x100 ms... đơn vị: ms x 50 -> xem mapEditStep)
#define EDIT_IGN_UP     30       // lửa: tối đa +3.0 độ so với số trong ECU
#define EDIT_IGN_DOWN   80       // lửa: tối đa -8.0 độ so với số trong ECU
#define EDIT_IGN_MAX    450      // lửa: không vượt 45.0 độ
// bước chỉnh: xăng 10 thô = 0.02 ms ; lửa 1 thô = 0.35 độ
bool editUnsaved = false;          // có chỗ sửa chưa bấm LƯU
bool mapEditStep(bool fuel, int row, int col, int dir) {
  if (fuel) {
    if (locFuel.ofs < 0) return false;
    int nv = ecuFuel[row][col] + dir * 10;
    int ref = ecuFuel0[row][col];
    if (nv < ref * (100 - EDIT_FUEL_PCT) / 100 || nv > ref * (100 + EDIT_FUEL_PCT) / 100 || nv < 250 || nv > 10000) return false;
    ecuFuel[row][col] = nv; dirtyFuel[row][col] = nv != ecuFuel0[row][col]; editUnsaved = true;
  } else {
    if (locIgn.ofs < 0) return false;
    int nv = ecuIgn[row][col] + dir;
    int d10 = deg10FromIgnRaw(nv, IGN_OFF), ref = deg10FromIgnRaw(ecuIgn0[row][col], IGN_OFF);
    if (d10 > ref + EDIT_IGN_UP || d10 < ref - EDIT_IGN_DOWN || d10 > EDIT_IGN_MAX || d10 < 0 || nv > 255) return false;
    ecuIgn[row][col] = nv; dirtyIgn[row][col] = nv != ecuIgn0[row][col]; editUnsaved = true;
  }
  return true;
}

/* ---- LƯU BẢNG ĐÃ SỬA TRÊN ESP32 (file /edits.bin trong flash) ----
 *  Đọc ECU xong: nếu bản lưu cùng map -> áp lại, ô khác ECU tô cam (chưa gửi). */
bool editsSaved = false;
bool showingSave = false;          // (không còn dùng: bảng chỉ hiện sau khi đọc ECU)
uint32_t editMsgUntil = 0; const char* editMsg = "";
bool editSave() {
  static EditSave e;
  e = EditSave();
  e.fmap = locFuel.ofs >= 0 ? tblMapNo[0] : 0; e.imap = locIgn.ofs >= 0 ? tblMapNo[1] : 0;
  memcpy(e.fuel, ecuFuel, sizeof e.fuel); memcpy(e.ign, ecuIgn, sizeof e.ign);
  bool ok = false;
  if (fsOk) { File f = LittleFS.open("/edits.bin", "w"); if (f) { ok = f.write((const uint8_t*)&e, sizeof e) == sizeof e; f.close(); } }
  editsSaved = ok; if (ok) editUnsaved = false;
  editMsg = ok ? "DA LUU VAO ESP32" : "LUU LOI (flash)"; editMsgUntil = millis() + 2500;
  return ok;
}
bool editLoad(EditSave& e) {
  if (!fsOk) return false;
  File f = LittleFS.open("/edits.bin", "r");
  if (!f) return false;
  bool ok = f.read((uint8_t*)&e, sizeof e) == (int)sizeof e && e.magic == 0x52504D33;
  f.close();
  return ok;
}
void editApply(bool fuel) {         // sau khi đọc 1 bảng từ ECU
  static EditSave e;
  if (!editLoad(e)) return;
  editsSaved = true;
  if (fuel && e.fmap && e.fmap == tblMapNo[0])
    for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++) { ecuFuel[r][c] = e.fuel[r][c]; dirtyFuel[r][c] = ecuFuel[r][c] != ecuFuel0[r][c]; }
  if (!fuel && e.imap && e.imap == tblMapNo[1])
    for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++) { ecuIgn[r][c] = e.ign[r][c]; dirtyIgn[r][c] = ecuIgn[r][c] != ecuIgn0[r][c]; }
}
// bỏ mọi chỗ sửa chưa gửi: trả về số đang có trong ECU
void editRevert(bool fuel) {
  if (fuel) { memcpy(ecuFuel, ecuFuel0, sizeof ecuFuel); memset(dirtyFuel, 0, sizeof dirtyFuel); }
  else { memcpy(ecuIgn, ecuIgn0, sizeof ecuIgn); memset(dirtyIgn, 0, sizeof dirtyIgn); }
  editSave();
  editUnsaved = false;
  editMsg = "DA BO SUA - VE SO CUA ECU"; editMsgUntil = millis() + 2500;
}

/* ---- ĐỌC / GHI (máy trạng thái chạy trong readEcu) ---- */
#define FUEL_SEND_ENABLE 1        // 0 = tắt GỬI bảng xăng
#define IGN_SEND_ENABLE  1        // 0 = tắt GỬI bảng lửa
enum FioState : uint8_t { FIO_IDLE = 0, FIO_READ, FIO_WA, FIO_WB };
uint8_t fioSt = FIO_IDLE;
bool fioFuel = true;               // đang làm việc với bảng xăng (true) hay lửa (false)
uint8_t fioId = 0; int fioMap = 1;
bool fioVerify = false;            // đang đọc lại để kiểm tra sau khi ghi
uint32_t fioDeadline = 0;
uint8_t fioBuf[843]; int fioPos = 0;
uint8_t fioPkt[425];
uint16_t fioSentF[MAPF_ROWS][MAPF_COLS]; uint8_t fioSentI[MAPF_ROWS][MAPF_COLS];
const char* fioMsg = ""; uint32_t fioMsgUntil = 0; bool fioMsgOk = true; bool fioMsgFuel = true;
uint32_t fioReadOkAt = 0;
void fioSay(const char* m, bool ok) { fioMsg = m; fioMsgOk = ok; fioMsgFuel = fioFuel; fioMsgUntil = millis() + 3500; DBG("[MAP] %s\n", m); }

static void fioFlushRx() { delay(20); while (Serial2.available()) Serial2.read(); }
// đọc 1 bảng của map No.mapNo từ ECU
void tableReadStart(bool fuel, int mapNo, bool verify) {
  if (fioSt != FIO_IDLE || tblSt == TB_READING) return;
  fioFuel = fuel; fioMap = mapNo; fioId = tblIdFor(fuel, mapNo); fioVerify = verify;
  fioFlushRx();
  uint8_t sum = 0x9A + fioId;
  uint8_t req[5] = { 0x9A, fioId, (uint8_t)~sum, sum, 0x05 };
  fioPos = 0; fioSt = FIO_READ; fioDeadline = millis() + 1500;
  Serial2.write(req, sizeof req);
}
void fuelReadStart(bool verify) { tableReadStart(true, verify ? tblMapNo[0] : curMapNo(), verify); }
void ignReadStart(bool verify) { tableReadStart(false, verify ? tblMapNo[1] : curMapNo(), verify); }
// gói ghi. XĂNG: part 0 = hàng IDLE..30% (file row 13..7), part 1 = 40..100% (6..0). LỬA: part 0 = cả bảng
static void fioBuildPacket(int part) {
  fioPkt[0] = 0xCD; fioPkt[1] = fioId + part;
  int p = 2;
  if (fioFuel) {
    for (int sr = part * 7; sr < part * 7 + 7; sr++) {        // sr = hàng trong ECU (0 = IDLE)
      int fr = MAPF_ROWS - 1 - sr;
      for (int c = 0; c < MAPF_COLS; c++) { uint16_t v = ecuFuel[fr][c]; fioPkt[p++] = v >> 8; fioPkt[p++] = v & 0xFF; }
    }
  } else {
    for (int sr = 0; sr < MAPF_ROWS; sr++) {
      int fr = MAPF_ROWS - 1 - sr;
      for (int c = 0; c < MAPF_COLS; c++) fioPkt[p++] = ecuIgn[fr][c];
    }
  }
  uint8_t sum = 0;
  for (int i = 0; i < 422; i++) sum += fioPkt[i];
  fioPkt[422] = ~sum; fioPkt[423] = sum; fioPkt[424] = sizeof fioPkt & 0xFF;   // 0xA9
}
// gửi bảng đang sửa xuống ECU (đúng map đã đọc)
bool tableSendStart(bool fuel) {
  if (fuel ? !FUEL_SEND_ENABLE : !IGN_SEND_ENABLE) return false;
  if (fioSt != FIO_IDLE || tblSt == TB_READING || (fuel ? locFuel.ofs : locIgn.ofs) < 0) return false;
  fioFuel = fuel; fioMap = tblMapNo[fuel ? 0 : 1]; fioId = tblIdFor(fuel, fioMap);
  if (fuel) memcpy(fioSentF, ecuFuel, sizeof fioSentF); else memcpy(fioSentI, ecuIgn, sizeof fioSentI);
  fioFlushRx();
  fioBuildPacket(0);
  fioPos = 0; fioSt = FIO_WA; fioDeadline = millis() + 2000;
  Serial2.write(fioPkt, sizeof fioPkt);
  DBG("[MAP] gui goi CD %02X (map No.%d)\n", fioPkt[1], fioMap);
  return true;
}
static void fioReadDone() {
  const int L = fioFuel ? 843 : 423, D = fioFuel ? 840 : 420;
  if (fioPos != L || fioBuf[0] != fioId) { fioSay(fioFuel ? "DOC XANG LOI" : "DOC LUA LOI", false); return; }
  uint8_t sum = 0;
  for (int i = 0; i <= D; i++) sum += fioBuf[i];
  if (sum != fioBuf[D + 1]) { fioSay("DOC BANG SAI CHECKSUM", false); return; }
  fioReadOkAt = millis();
  if (fioFuel) {
    static uint16_t t[MAPF_ROWS][MAPF_COLS];
    for (int sr = 0; sr < MAPF_ROWS; sr++) for (int c = 0; c < MAPF_COLS; c++) {
      int i = 1 + (sr * MAPF_COLS + c) * 2;
      t[MAPF_ROWS - 1 - sr][c] = (fioBuf[i] << 8) | fioBuf[i + 1];
    }
    memcpy(ecuFuel0, t, sizeof t);
    if (fioVerify) {
      fioVerify = false;
      bool same = memcmp(t, fioSentF, sizeof t) == 0;
      for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++) dirtyFuel[r][c] = ecuFuel[r][c] != ecuFuel0[r][c];
      fioSay(same ? "GUI XANG THANH CONG" : "GUI XONG NHUNG DOC LAI KHAC!", same);
      return;
    }
    memcpy(ecuFuel, t, sizeof t); memset(dirtyFuel, 0, sizeof dirtyFuel);
    locFuel.ofs = 0; tblMapNo[0] = fioMap; locFuel.match = 0;
    for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++)
      if (abs((int)t[r][c] - fuelRawFromMs100(MAPF_FUEL[r][c])) <= 3) locFuel.match++;
    editApply(true);
    fioSay("DA DOC BANG XANG TU ECU", true);
  } else {
    static uint8_t t[MAPF_ROWS][MAPF_COLS];
    for (int sr = 0; sr < MAPF_ROWS; sr++) for (int c = 0; c < MAPF_COLS; c++) t[MAPF_ROWS - 1 - sr][c] = fioBuf[1 + sr * MAPF_COLS + c];
    memcpy(ecuIgn0, t, sizeof t);
    if (fioVerify) {
      fioVerify = false;
      bool same = memcmp(t, fioSentI, sizeof t) == 0;
      for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++) dirtyIgn[r][c] = ecuIgn[r][c] != ecuIgn0[r][c];
      fioSay(same ? "GUI LUA THANH CONG" : "GUI XONG NHUNG DOC LAI KHAC!", same);
      return;
    }
    memcpy(ecuIgn, t, sizeof t); memset(dirtyIgn, 0, sizeof dirtyIgn);
    locIgn.ofs = 0; locIgn.off = IGN_OFF; tblMapNo[1] = fioMap; locIgn.match = 0;
    for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++)
      if (abs((int)t[r][c] - ignRawFromDeg10(MAPF_IGN[r][c], IGN_OFF)) <= 1) locIgn.match++;
    editApply(false);
    fioSay("DA DOC BANG LUA TU ECU", true);
  }
}
static void fioFeed(uint8_t c) {
  if (fioSt == FIO_READ) {
    const int L = fioFuel ? 843 : 423;
    if (fioPos == 0 && c != fioId) return;                     // chờ byte đầu = id bảng
    if (fioPos < L) fioBuf[fioPos++] = c;
    if (fioPos == L) { fioSt = FIO_IDLE; fioReadDone(); }
    return;
  }
  if (fioSt == FIO_WA || fioSt == FIO_WB) {                    // chờ xác nhận: CD <id>
    uint8_t want = fioId + (fioSt == FIO_WB ? 1 : 0);
    if (fioPos == 0) { if (c == 0xCD) fioPos = 1; return; }
    if (c == want) {
      if (fioSt == FIO_WA && fioFuel) {                        // xăng: gửi gói thứ 2
        fioBuildPacket(1);
        fioPos = 0; fioSt = FIO_WB; fioDeadline = millis() + 2000;
        Serial2.write(fioPkt, sizeof fioPkt);
        DBG("[MAP] gui goi CD %02X\n", fioPkt[1]);
      } else {                                                 // xong -> đọc lại kiểm tra
        fioSt = FIO_IDLE;
        tableReadStart(fioFuel, fioMap, true);
      }
      return;
    }
    fioPos = (c == 0xCD) ? 1 : 0;
  }
}
// gọi trong readEcu: true = đang đọc/ghi bảng (byte nhận được thuộc về bảng)
static bool fioTick() {
  if (fioSt == FIO_IDLE) return false;
  if ((int32_t)(millis() - fioDeadline) > 0) {
    bool wr = fioSt != FIO_READ;
    fioSt = FIO_IDLE;
    if (fioVerify) { fioVerify = false; fioSay("GUI XONG - KHONG DOC LAI DUOC", false); }
    else fioSay(wr ? "ECU KHONG XAC NHAN GOI GHI" : "ECU KHONG TRA BANG", false);
    return false;
  }
  return true;
}

#if AFR_SOURCE == 2
/* wideband 0-5V: đọc ADC ~50 lần/giây, làm mượt */
void readAfrAnalog() {
  static uint32_t t = 0;
  if (millis() - t < 20) return;
  t = millis();
  uint32_t mv = analogReadMilliVolts(AFR_ADC_PIN);
  raw.afrRaw = (int)mv;
  float vin = mv / 1000.0f * AFR_DIV;                            // điện áp thật ở ngõ ra wideband
  if (vin < 0.05f || vin > 4.95f) { d.afr = NAN; return; }       // mất tín hiệu / cảm biến chưa nóng
  float a = AFR_AT_0V + (AFR_AT_5V - AFR_AT_0V) * vin / 5.0f;
  d.afr = isnan(d.afr) ? a : d.afr * 0.8f + a * 0.2f;
}
#endif

// ---------------- ĐỔI MAP (giống CVT_CYD_Gauge_v4) ----------------
int activeMap = 0;
volatile int mapCode = 0, mapRepeats = 0, mapPendingCode = -1;
volatile uint32_t mapSendAt = 0;
volatile int ecuMapCode = -1;
int mapWaitIdx = -1;
uint32_t mapWaitT = 0;

static void mapCheckPending() {
  if (mapPendingCode >= 0 && (int32_t)(millis() - mapSendAt) >= 0) {
    mapCode = mapPendingCode; mapRepeats = 3; mapPendingCode = -1;
  }
}
void mapSendFrame(uint8_t code) {
  uint8_t f[6] = { 0x00, 0x00, code, (uint8_t)~code, code, 0x06 };
#if MAP_PORT == 1
  Serial2.write(f, 6);
#else
  Serial.write(f, 6);
#endif
}
void mapTick() {
  mapCheckPending();
  if (mapRepeats > 0) { mapSendFrame((uint8_t)mapCode); mapRepeats = mapRepeats - 1; }
  else mapSendFrame(0xAB);                      // gói nghỉ
}
#if MAP_SWITCH && MAP_PORT == 0
void mapTask(void*) {
  vTaskDelay(pdMS_TO_TICKS(300));
  for (;;) { if (tblSt != TB_READING && fioSt == FIO_IDLE) mapTick(); vTaskDelay(pdMS_TO_TICKS(MAP_FRAME_MS)); }
}
#endif
void mapSwitchBegin(int startMap) {
#if MAP_SWITCH
#if MAP_PORT == 0
  Serial.end();
  Serial.begin(MAP_BAUD, MAP_CONFIG, -1, MAP_TX_PIN);
#endif
  static const uint8_t codes[] = MAP_CODES;
  mapPendingCode = (startMap >= 0 && startMap < (int)sizeof codes) ? codes[startMap] : 0;
  pollMapNo = mapPendingCode + 1;
  mapSendAt = millis() + MAP_QUIET_MS;
  pollPauseUntil = mapSendAt + MAP_POLL_PAUSE_MS;
#if MAP_PORT == 0
  xTaskCreatePinnedToCore(mapTask, "mapsw", 2048, nullptr, 2, nullptr, 0);
#endif
#endif
}
void ecuOnMapReply(uint8_t code) {
  ecuMapCode = code;
  rx.mapReplies++;
  lastRx = millis();
  static const uint8_t codes[] = MAP_CODES;
  int idx = -1;
  for (int i = 0; i < (int)sizeof codes; i++) if (codes[i] == code) { idx = i; break; }
  if (mapWaitIdx >= 0 && idx == mapWaitIdx) mapWaitIdx = -1;
  else if (MAP_SYNC_FROM_ECU && mapWaitIdx < 0 && mapRepeats == 0 && mapPendingCode < 0) {
    if (code < 9 && pollMapNo != code + 1) { pollMapNo = code + 1; mapCode = code; }
    if (idx >= 0 && idx != activeMap) { activeMap = idx; prefs.putInt("act", idx); }
  }
}
void mapConfirmCheck() {
  if (mapWaitIdx >= 0 && mapPendingCode < 0 && (int32_t)(millis() - mapWaitT) > MAP_POLL_PAUSE_MS + 1500) mapWaitIdx = -1;
}
void ecuSelectMap(int map) {
#if MAP_SWITCH
  static const uint8_t codes[] = MAP_CODES;
  mapSendAt = millis() + MAP_QUIET_MS;
  mapPendingCode = (map >= 0 && map < (int)sizeof codes) ? codes[map] : 0;
  pollMapNo = mapPendingCode + 1;
  mapWaitIdx = map; mapWaitT = mapSendAt;
  pollPauseUntil = mapSendAt + MAP_POLL_PAUSE_MS;
#endif
}

void readEcu() {
#if MAP_SWITCH && MAP_PORT == 0
  static bool txReleased = false;               // lúc đổi map: nhả IO22 để không đè lên dây map
  bool inSwitch = (int32_t)(millis() - pollPauseUntil) < 0;
  if (inSwitch && !txReleased) {
    Serial2.end(); Serial2.begin(ECU_BAUD, ECU_CONFIG, ECU_RX_PIN, -1);
    pinMode(ECU_TX_PIN, INPUT); txReleased = true;
  } else if (!inSwitch && txReleased) {
    Serial2.end(); Serial2.begin(ECU_BAUD, ECU_CONFIG, ECU_RX_PIN, ECU_TX_PIN); txReleased = false;
  }
#endif
  bool tblBusy = tblTick();
  bool fioBusy = fioTick();
  while (Serial2.available()) {
    uint8_t c = Serial2.read();
    rxRing[rxRingHead] = c; rxRingHead = (rxRingHead + 1) % RX_LOG;
    rx.total++; rxLastByteAt = millis();
    if (fioBusy) { fioFeed(c); lastRx = millis(); continue; }   // đang đọc/ghi bảng xăng
    if (tblBusy) {                              // đang đọc bảng: byte thuộc về bảng
      if (tblLen < TBL_MAX) tblBuf[tblLen++] = c;
      tblTotal++;
      tblLastByte = millis(); lastRx = millis();
      continue;
    }
    static uint8_t w[6];                        // gói trả lời map: AB <map> 08 09 <sum> 54
    memmove(w, w + 1, 5); w[5] = c;
    if (w[0] == 0xAB && w[5] == 0x54 && (uint8_t)(w[0] + w[1] + w[2] + w[3]) == w[4]) ecuOnMapReply(w[1]);
    ecuFeed(c);
  }
#if MAP_SWITCH && MAP_PORT == 1
  // lệnh hỏi và gói map đi XEN KẼ cách nhau ~52 ms (không dính nhau)
  static uint32_t tSlot = 0;
  static bool slotPoll = true;
  if (!tblBusy && !fioBusy && fioSt == FIO_IDLE && millis() - tSlot >= MAP_FRAME_MS / 2) {
    tSlot = millis();
    if (slotPoll) { if ((int32_t)(millis() - pollPauseUntil) >= 0) ecuSendPoll(); }
    else mapTick();
    slotPoll = !slotPoll;
  }
#else
  static uint32_t tp = 0;
  if (!tblBusy && fioSt == FIO_IDLE && millis() - tp >= ECU_POLL_MS && (int32_t)(millis() - pollPauseUntil) >= 0) { tp = millis(); ecuSendPoll(); }
#endif
}

// #####################################################################
// KM/H: GPS (NMEA RMC/GGA) hoặc bảng RPM
// #####################################################################
float kmhFromRpm(float rpm) {
  const int n = sizeof(SPD_RPM) / sizeof(SPD_RPM[0]);
  if (rpm <= SPD_RPM[0]) return SPD_KMH[0];
  for (int i = 1; i < n; i++)
    if (rpm <= SPD_RPM[i]) return SPD_KMH[i - 1] + (SPD_KMH[i] - SPD_KMH[i - 1]) * (rpm - SPD_RPM[i - 1]) / (SPD_RPM[i] - SPD_RPM[i - 1]);
  return SPD_KMH[n - 1];
}

struct GpsState {
  float kmh = 0; bool fix = false; uint8_t sats = 0;
  uint32_t lastRx = 0, lastFix = 0; float hz = 1; uint32_t baud = GPS_BAUD;
} gps;

#if USE_GPS
char gpsBuf[100];
uint8_t gpsLen = 0;
const uint32_t GPS_BAUDS[] = { 9600, 38400, 115200, 57600 };
static const char* nmeaField(const char* s, int n) {
  while (n-- > 0) { s = strchr(s, ','); if (!s) return ""; s++; }
  return s;
}
static bool nmeaChecksumOk(const char* s) {
  if (*s != '$') return false;
  const char* star = strchr(s, '*');
  if (!star || !star[1] || !star[2]) return false;
  uint8_t x = 0;
  for (const char* p = s + 1; p < star; p++) x ^= (uint8_t)*p;
  return x == (uint8_t)strtol(star + 1, nullptr, 16);
}
void gpsParse(const char* s) {
  if (!nmeaChecksumOk(s) || strlen(s) < 7) return;
  gps.lastRx = millis();
  const char* type = s + 3;
  if (!strncmp(type, "RMC", 3)) {
    static uint32_t tWin = 0; static int nWin = 0;
    nWin++;
    if (millis() - tWin >= 2000) { gps.hz = nWin * 1000.0f / (millis() - tWin); tWin = millis(); nWin = 0; }
    gps.fix = *nmeaField(s, 2) == 'A';
    if (gps.fix) {
      float k = atof(nmeaField(s, 7)) * 1.852f;
      gps.kmh = k < GPS_MIN_KMH ? 0 : k;
      gps.lastFix = millis();
    }
  } else if (!strncmp(type, "GGA", 3)) gps.sats = atoi(nmeaField(s, 7));
}
#if GPS_TX_PIN >= 0
void ubxSend(uint8_t cls, uint8_t id, const uint8_t* pl, uint16_t len) {
  uint8_t h[4] = { cls, id, (uint8_t)len, (uint8_t)(len >> 8) };
  uint8_t a = 0, b = 0;
  Serial1.write(0xB5); Serial1.write(0x62);
  for (int i = 0; i < 4; i++) { a += h[i]; b += a; Serial1.write(h[i]); }
  for (int i = 0; i < len; i++) { a += pl[i]; b += a; Serial1.write(pl[i]); }
  Serial1.write(a); Serial1.write(b); Serial1.flush();
}
void gpsConfigure() {             // u-blox: 38400 baud, 10 Hz, chế độ ô tô, chỉ RMC + GGA
  const uint32_t NB = 38400;
  const uint8_t prt[20] = { 1, 0, 0, 0, 0xD0, 0x08, 0, 0, (uint8_t)NB, (uint8_t)(NB >> 8), (uint8_t)(NB >> 16), 0,
                            0x07, 0, 0x03, 0, 0, 0, 0, 0 };
  for (uint32_t bd : GPS_BAUDS) { Serial1.updateBaudRate(bd); delay(20); ubxSend(0x06, 0x00, prt, sizeof prt); delay(60); }
  Serial1.updateBaudRate(NB); delay(100); gps.baud = NB;
  const uint8_t rate[6] = { 100, 0, 1, 0, 1, 0 };
  ubxSend(0x06, 0x08, rate, sizeof rate); delay(30);
  uint8_t nav5[36] = { 0x01, 0x00, 4 };
  ubxSend(0x06, 0x24, nav5, sizeof nav5); delay(30);
  const uint8_t off[] = { 0x01, 0x02, 0x03, 0x05 };
  for (uint8_t id : off) { uint8_t m[3] = { 0xF0, id, 0 }; ubxSend(0x06, 0x01, m, 3); delay(20); }
}
#endif
void gpsBegin() {
  Serial1.setRxBufferSize(1024);
  Serial1.begin(gps.baud, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
#if GPS_TX_PIN >= 0
  gpsConfigure();
#endif
}
void gpsPoll() {
  while (Serial1.available()) {
    char c = Serial1.read();
    if (c == '\r') continue;
    if (c == '$') gpsLen = 0;
    if (c == '\n') { gpsBuf[gpsLen] = 0; if (gpsLen) gpsParse(gpsBuf); gpsLen = 0; }
    else if (gpsLen < sizeof(gpsBuf) - 1) gpsBuf[gpsLen++] = c;
    else gpsLen = 0;
  }
  static uint32_t tTry = 0; static int bi = 0;           // không có câu hợp lệ -> thử baud khác
  if (millis() - gps.lastRx > 1500 && millis() - tTry > 1500) {
    tTry = millis();
    bi = (bi + 1) % (sizeof(GPS_BAUDS) / sizeof(GPS_BAUDS[0]));
    gps.baud = GPS_BAUDS[bi];
    Serial1.updateBaudRate(gps.baud);
  }
}
#endif

float speedTarget(float rpm, uint8_t& st) {
  st = 0;
#if USE_GPS && SPEED_SOURCE != 0
  uint32_t now = millis();
  bool data = gps.lastRx && now - gps.lastRx < 3000;
  bool ok = gps.fix && now - gps.lastFix < 2500;
  st = !data ? 1 : (ok ? 3 : 2);
  if (ok) return gps.kmh;
  if (SPEED_SOURCE == 1) return 0;
#endif
  return kmhFromRpm(rpm);
}

// #####################################################################
// MÀN HÌNH CHÀO, CẢM ỨNG
// #####################################################################
bool touched() { int32_t x, y; return tft.getTouch(&x, &y) || digitalRead(0) == LOW; }

void splash() {
  tft.fillScreen(ui::BG);
  tft.setTextDatum(lgfx::textdatum_t::middle_center);
  tft.setFont(&fonts::FreeSansBold24pt7b); tft.setTextSize(1);
  tft.setTextColor(ui::TXT);
  tft.drawString(DEVICE_NAME, 160, 104);
  int w = tft.textWidth(DEVICE_NAME);
  tft.fillRect(160 - w / 2, 132, w, 3, ui::CYAN);
  tft.setFont(&fonts::Font2);
  tft.setTextColor(ui::DIM);
  tft.drawString("RPM  KM/H  TPS  AFR  VOLT", 160, 156);
  tft.setFont(&fonts::Font0);
  tft.setTextColor(ui::MUTED);
  tft.drawString("v" FW_VERSION, 160, 222);
  tft.setTextColor(ui::DIM);
#if BLE_ENABLE && WIFI_ENABLE
  tft.drawString("Bluetooth \"" BLE_NAME "\"  +  WiFi " WIFI_SSID, 160, 196);
#elif BLE_ENABLE
  tft.drawString("Bluetooth: \"" BLE_NAME "\" - mo app RPM FI tren iPhone", 160, 196);
#elif WIFI_ENABLE
  tft.drawString("WiFi " WIFI_SSID " / " WIFI_PASS "  ->  192.168.4.1", 160, 196);
#endif
  for (int i = 1; i <= 20; i++) { tft.setBrightness(i * 255 / 20); delay(20); }
  uint32_t t = millis();
  while (millis() - t < 1200) { if (touched()) break; delay(10); }
  for (int i = 19; i >= 0; i--) { tft.setBrightness(i * 255 / 20); delay(12); }
  while (touched()) delay(5);
}

void runTouchCal() {
  tft.setBrightness(255);
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(lgfx::textdatum_t::middle_center);
  tft.setFont(&fonts::Font2); tft.setTextSize(1); tft.setTextColor(TFT_WHITE);
  tft.drawString("CAN CHINH CAM UNG", 160, 100);
  tft.drawString("Cham vao dau mui ten o 4 goc", 160, 125);
  delay(1200);
  uint16_t cal[8];
  tft.calibrateTouch(cal, TFT_WHITE, TFT_BLACK, 12);
  prefs.putBytes("tcal", cal, sizeof cal);
  tft.fillScreen(TFT_BLACK);
  tft.drawString("DA LUU", 160, 120);
  delay(600);
  while (touched()) delay(5);
}

void makeBands() {
  bandA.setColorDepth(16); bandB.setColorDepth(16);
  int bh = 40;
  while (bh >= 10 && !(bandA.createSprite(320, bh) && bandB.createSprite(320, bh))) {
    bandA.deleteSprite(); bandB.deleteSprite(); bh /= 2;
  }
}

void dashMapTap(int x, int y) {
#if MAP_SWITCH
  using namespace ui;
  if (y < MB_Y - 4 || y > MB_Y + MB_H + 4) return;
  int i = (x - M + MB_G / 2) / (MB_W + MB_G);
  if (i < 0 || i >= 4) return;
  activeMap = i; prefs.putInt("act", i); ecuSelectMap(i);
#endif
}

// chạm trên trang REMAP: <  DOC BANG  > ; chạm dòng thông tin = đổi BẢNG / HEX
int tblPages(bool fuel) {
  TblView v; tblLayout(fuel, v);
  int n = v.ofs >= 0 ? v.rows : (tblLen + 63) / 64;
  return n < 1 ? 1 : n;
}
void tblTap(int x, int y) {
  using namespace ui;
  bool fuel = true;                              // trang BẢNG ECU dùng ô [0]
  int& pg = tblPage[0];
  if (y >= 178 && y < MB_Y - 4 && tblSt == TB_DONE) {             // chạm dòng thông tin: BẢNG <-> HEX
    bool& h = tblHex[fuel ? 0 : 1];
    TblView t0; tblLayout(fuel, t0);
    if (t0.ofs < 0 && diffList > 0) {                               // HEX có byte khác: nhảy tới trang có byte khác kế tiếp
      int next = diffOfs[0] / 64;
      for (int k = 0; k < diffList; k++) if (diffOfs[k] / 64 > pg) { next = diffOfs[k] / 64; break; }
      pg = next; return;
    }
    bool was = h;
    TblView t; h = false; tblLayout(fuel, t);       // có biết vị trí bảng không?
    h = t.ofs >= 0 ? !was : false;                  // không biết thì luôn là HEX
    pg = 0; return;
  }
  if (y < MB_Y - 4) return;
  const int bw = 60;
  if (x < M + bw + 3) { if (tblSt == TB_DONE && pg > 0) pg--; }
  else if (x > 320 - M - bw - 3) { if (tblSt == TB_DONE && pg < tblPages(fuel) - 1) pg++; }
  else if (tblSt != TB_READING && fioSt == FIO_IDLE && millis() - lastDataRx < ECU_TIMEOUT && lastDataRx) tblStartRead();
}

// hàng TPS gần nhất với độ mở ga hiện tại (bảng: 100,90..2, IDLE)
int mapRowForTps(float tps) {
  if (tps < 1) return MAPF_ROWS - 1;
  int best = 0; float bd = 1e9;
  for (int r = 0; r < MAPF_ROWS - 1; r++) { float e = fabsf(MAPF_TPS[r] - tps); if (e < bd) { bd = e; best = r; } }
  return best;
}
int mapColForRpm(float rpm) {
  int best = 0; float bd = 1e9;
  for (int c = 0; c < MAPF_COLS; c++) { float e = fabsf(MAPF_RPM[c] - rpm); if (e < bd) { bd = e; best = c; } }
  return best;
}
bool liveOk();
// trang REMAP XĂNG / LỬA (cả bảng):
//   chạm 1 ô = chọn ô ; KÉO ngón tay = chọn nhiều ô (hình chữ nhật) ; NHẬP SỐ = bàn phím số
int mapSel[2] = {0, 0};          // cột của ô gốc vùng chọn: [0] xăng, [1] lửa
int mapR2[2] = {13, 13}, mapC2[2] = {0, 0};   // góc còn lại của vùng chọn
bool mapNum[2] = {false, false}; // kiểu xem: false = MÀU (cả bảng) ; true = SỐ (10 cột / trang)
void mapSelRange(int f, int& r0, int& r1, int& c0, int& c1) {
  r0 = min(mapRow[f], mapR2[f]); r1 = max(mapRow[f], mapR2[f]);
  c0 = min(mapSel[f], mapC2[f]); c1 = max(mapSel[f], mapC2[f]);
}
bool mapGridHit(int x, int y) {
  using namespace ui;
  bool num = mapNum[screen == SCR_FUEL ? 0 : 1];
  if (num) return x >= NB_X0 - 8 && y >= NB_Y - 4 && y < NB_Y + MAPF_ROWS * NB_CH + 1;
  return x >= HM_X0 - 8 && x < 320 && y >= HM_Y - 6 && y < HM_Y + MAPF_ROWS * HM_CH + 6;
}
// toạ độ chạm -> ô ; anchor = true: bắt đầu vùng mới ; false: kéo góc còn lại
void mapGridPick(int x, int y, bool anchor) {
  using namespace ui;
  int f = screen == SCR_FUEL ? 0 : 1, c, r;
  if (mapNum[f]) {
    int i = (x - NB_X0) * NB_NC / NB_W; i = i < 0 ? 0 : (i > NB_NC - 1 ? NB_NC - 1 : i);
    c = (mapSel[f] / NB_NC) * NB_NC + i; r = (y - NB_Y) / NB_CH; if (y < NB_Y) r = 0;
  } else {
    c = (x - HM_X0) * 30 / HM_W; r = (y - HM_Y) / HM_CH; if (y < HM_Y) r = 0;
  }
  c = c < 0 ? 0 : (c > MAPF_COLS - 1 ? MAPF_COLS - 1 : c);
  r = r > MAPF_ROWS - 1 ? MAPF_ROWS - 1 : r;
  if (anchor) { mapSel[f] = c; mapRow[f] = r; }
  mapC2[f] = c; mapR2[f] = r;
}
void mapPageNext() {                                              // kiểu SỐ: sang trang cột RPM kế tiếp
  int f = screen == SCR_FUEL ? 0 : 1, pg = (mapSel[f] / ui::NB_NC + 1) % 3;
  mapSel[f] = mapC2[f] = pg * ui::NB_NC + mapSel[f] % ui::NB_NC; mapR2[f] = mapRow[f];
}

// ---------- đặt giá trị 1 ô (có chặn giới hạn an toàn như khi sửa bằng tay) ----------
// val: xăng = ms ; lửa = độ.  Trả về giá trị thô sẽ ghi ; *clamped = true nếu bị chặn
int mapCellTarget(bool fuel, int r, int c, float val, bool* clamped) {
  bool cl = false; int nv;
  if (fuel) {
    int ref = ecuFuel0[r][c];
    int lo = max(250, (ref * (100 - EDIT_FUEL_PCT) + 99) / 100), hi = min(10000, ref * (100 + EDIT_FUEL_PCT) / 100);
    nv = (int)lroundf(val * 500.0f);
    if (nv < lo) { nv = lo; cl = true; } if (nv > hi) { nv = hi; cl = true; }
  } else {
    int ref = deg10FromIgnRaw(ecuIgn0[r][c], IGN_OFF);
    int lo = max(0, ref - EDIT_IGN_DOWN), hi = min(EDIT_IGN_MAX, ref + EDIT_IGN_UP);
    int d10 = (int)lroundf(val * 10.0f);
    if (d10 < lo) { d10 = lo; cl = true; } if (d10 > hi) { d10 = hi; cl = true; }
    nv = ignRawFromDeg10(d10, IGN_OFF);
    while (nv > 0 && deg10FromIgnRaw(nv, IGN_OFF) > hi) nv--;    // làm tròn không được vượt giới hạn
    while (deg10FromIgnRaw(nv, IGN_OFF) < lo && nv < 255) nv++;
    if (nv > 255) { nv = 255; cl = true; }
  }
  if (clamped) *clamped = cl;
  return nv;
}
float mapCellValue(bool fuel, int r, int c) { return fuel ? ecuFuel[r][c] * 0.002f : deg10FromIgnRaw(ecuIgn[r][c], IGN_OFF) / 10.0f; }

// ---------- bàn phím số ----------
bool kpOpen = false;
KpView kp;
static char kpMsg[40];
float kpNumber() { float x = kp.buf[0] ? atof(kp.buf) : 0; return kp.neg ? -x : x; }
float kpResult(float base) {
  float x = kpNumber();
  if (kp.mode == 0) return x;
  if (kp.mode == 1) return base * (1.0f + x / 100.0f);
  return base + x;
}
void kpRefresh() {                                                // tính "đang" và "xem trước"
  int f = kp.fuel ? 0 : 1, r0, r1, c0, c1; mapSelRange(f, r0, r1, c0, c1);
  float lo = 1e9, hi = -1e9, nlo = 1e9, nhi = -1e9; int ncl = 0;
  for (int r = r0; r <= r1; r++) for (int c = c0; c <= c1; c++) {
    float v = mapCellValue(kp.fuel, r, c); lo = min(lo, v); hi = max(hi, v);
    bool cl; int nv = mapCellTarget(kp.fuel, r, c, kpResult(v), &cl); ncl += cl;
    float nvv = kp.fuel ? nv * 0.002f : deg10FromIgnRaw(nv, IGN_OFF) / 10.0f; nlo = min(nlo, nvv); nhi = max(nhi, nvv);
  }
  const char* f1 = kp.fuel ? "%.2f" : "%.1f";
  char a1[10], a2[10];
  snprintf(a1, sizeof a1, f1, lo); snprintf(a2, sizeof a2, f1, hi);
  if (fabsf(hi - lo) < 0.001f) snprintf(kp.cur, sizeof kp.cur, "%s", a1); else snprintf(kp.cur, sizeof kp.cur, "%s~%s", a1, a2);
  if (!kp.buf[0]) { kp.pre[0] = 0; kp.preWarn = false; return; }
  snprintf(a1, sizeof a1, f1, nlo); snprintf(a2, sizeof a2, f1, nhi);
  if (fabsf(nhi - nlo) < 0.001f) snprintf(kp.pre, sizeof kp.pre, "-> %s", a1); else snprintf(kp.pre, sizeof kp.pre, "-> %s~%s", a1, a2);
  if (ncl) { size_t n = strlen(kp.pre); snprintf(kp.pre + n, sizeof kp.pre - n, " (%d o chan)", ncl); }
  kp.preWarn = ncl > 0;
}
void kpStart(bool fuel) {
  int f = fuel ? 0 : 1, r0, r1, c0, c1; mapSelRange(f, r0, r1, c0, c1);
  kp.fuel = fuel; kp.buf[0] = 0; kp.neg = false;
  int n = (r1 - r0 + 1) * (c1 - c0 + 1);
  char t0[6], t1[6];
  if (MAPF_TPS[r0]) snprintf(t0, sizeof t0, "%d%%", MAPF_TPS[r0]); else strcpy(t0, "IDLE");
  if (MAPF_TPS[r1]) snprintf(t1, sizeof t1, "%d%%", MAPF_TPS[r1]); else strcpy(t1, "IDLE");
  if (n == 1) snprintf(kp.title, sizeof kp.title, "%s: %s / %u rpm", fuel ? "XANG" : "LUA", t0, MAPF_RPM[c0]);
  else if (r0 == r1) snprintf(kp.title, sizeof kp.title, "%s %d o: %s / %u-%u rpm", fuel ? "XANG" : "LUA", n, t0, MAPF_RPM[c0], MAPF_RPM[c1]);
  else snprintf(kp.title, sizeof kp.title, "%s %d o: %s..%s / %u-%u", fuel ? "XANG" : "LUA", n, t0, t1, MAPF_RPM[c0], MAPF_RPM[c1]);
  kpOpen = true; kpRefresh();
}
void kpApply() {
  int f = kp.fuel ? 0 : 1, r0, r1, c0, c1, n = 0, ncl = 0; mapSelRange(f, r0, r1, c0, c1);
  for (int r = r0; r <= r1; r++) for (int c = c0; c <= c1; c++) {
    bool cl; int nv = mapCellTarget(kp.fuel, r, c, kpResult(mapCellValue(kp.fuel, r, c)), &cl); ncl += cl; n++;
    if (kp.fuel) { ecuFuel[r][c] = nv; dirtyFuel[r][c] = nv != ecuFuel0[r][c]; }
    else { ecuIgn[r][c] = nv; dirtyIgn[r][c] = nv != ecuIgn0[r][c]; }
  }
  editUnsaved = true;
  if (ncl) snprintf(kpMsg, sizeof kpMsg, "DA SUA %d o - %d o bi chan", n, ncl); else snprintf(kpMsg, sizeof kpMsg, "DA SUA %d o - bam LUU", n);
  fioFuel = kp.fuel; fioSay(kpMsg, ncl == 0);
}
void kpTap(int x, int y) {
  using namespace ui;
  if (y < KP_Y - 2) return;
  int col = (x - M) / (KP_W + KP_G), row = (y - KP_Y) / (KP_H + KP_G);
  if (col < 0 || col > 3 || row < 0 || row > 3) return;
  int i = row * 4 + col; size_t n = strlen(kp.buf);
  static const char D[16] = {'7', '8', '9', 0, '4', '5', '6', 0, '1', '2', '3', 0, 0, '0', '.', 0};
  if (D[i]) {
    if (D[i] == '.' && strchr(kp.buf, '.')) return;
    const char* dot = strchr(kp.buf, '.');
    if (dot && strlen(dot) > (kp.fuel && kp.mode != 1 ? 2 : 1)) return;   // xăng 2 số lẻ, lửa / % 1 số lẻ
    if (n >= 6) return;
    if (D[i] == '.' && n == 0) { strcpy(kp.buf, "0."); }
    else { kp.buf[n] = D[i]; kp.buf[n + 1] = 0; }
  } else if (i == 3) { if (n) kp.buf[n - 1] = 0; else kp.neg = false; }          // XOÁ
  else if (i == 7) { kp.mode = (kp.mode + 1) % 3; if (kp.mode == 0) kp.neg = false; }   // KIỂU = / % / +
  else if (i == 11) { kpOpen = false; return; }                                   // HUỶ
  else if (i == 12) { if (kp.mode) kp.neg = !kp.neg; }                             // dấu -
  else if (i == 15) { if (kp.buf[0]) kpApply(); kpOpen = false; return; }          // OK
  kpRefresh();
}

void mapTap(int x, int y) {
  using namespace ui;
  bool fuel = screen == SCR_FUEL;
  int f = fuel ? 0 : 1;
  bool canEdit = fuel ? locFuel.ofs >= 0 : locIgn.ofs >= 0;
  if (y < 24 && x >= VB_X - 8 && x < VB_X + VB_W + 8) { mapNum[f] = !mapNum[f]; if (mapNum[f]) { mapC2[f] = mapSel[f]; mapR2[f] = mapRow[f]; } return; }   // XEM SỐ / XEM MÀU
  if (y < MB_Y - 4) return;
  if (x < M + KB_LW + 3) {                                        // NHẬP SỐ
    if (fioSt != FIO_IDLE) return;
    if (canEdit) kpStart(fuel); else { fioFuel = fuel; fioSay("DOC BANG TU ECU TRUOC", false); }
    return;
  }
  if (mapNum[f] && x > 320 - M - KB_RW - 3) { mapPageNext(); return; }   // TRANG
  if (fioSt != FIO_IDLE) return;                                  // đang đọc / gửi
  else if (editUnsaved && canEdit) editSave();                    // nút giữa = LƯU vào ESP32
  else if (canEdit && countDirty(fuel)) { fioFuel = fuel; fioSay("GIU NUT 2 GIAY DE GUI", true); }
  else if (liveOk()) tableReadStart(fuel, curMapNo(), false);     // ĐỌC (LẠI) TỪ ECU
  else { fioFuel = fuel; fioSay("CHUA KET NOI ECU", false); }
}
float mapHoldFrac = 0;

/* vuốt ngang / BOOT bấm nhanh = đổi trang ; chạm nút MAP = đổi map ;
   giữ 1 giây = xoá MAX ; giữ BOOT 3 giây = cân chỉnh cảm ứng */
void handleInput() {
  static bool down = false, longDone = false, isBtn = false, onGrid = false;
  static uint32_t t0 = 0;
  static int32_t sx = 0, sy = 0, lx = 0, ly = 0;
  int32_t tx, ty;
  bool tp = tft.getTouch(&tx, &ty);
  bool bp = digitalRead(0) == LOW;
  bool pressed = tp || bp;
  uint32_t now = millis();
  if (pressed && !down) { down = true; longDone = false; t0 = now; isBtn = !tp; if (tp) { sx = lx = tx; sy = ly = ty; }
    onGrid = tp && !kpOpen && (screen == SCR_FUEL || screen == SCR_IGN) && mapGridHit(tx, ty);
    if (onGrid) mapGridPick(tx, ty, true); }                      // chạm lưới = chọn ô gốc
  if (tp && down && !isBtn) { lx = tx; ly = ty; if (onGrid) mapGridPick(tx, ty, false); }   // kéo ngón tay = chọn nhiều ô
  int dx = lx - sx, dy = ly - sy;
  bool still = abs(dx) < 15 && abs(dy) < 15;
  if (pressed && down && !longDone) {
    uint32_t held = now - t0;
    bool onMapRow = sy >= ui::MB_Y - 4;
    bool mapPg = (screen == SCR_FUEL || screen == SCR_IGN) && !kpOpen;
    bool midBtn = onMapRow && sx > ui::M + ui::KB_LW + 6 && (!mapPg || !mapNum[screen == SCR_FUEL ? 0 : 1] || sx < 320 - ui::M - ui::KB_RW - 6);
    bool leftBtn = onMapRow && sx < ui::M + ui::KB_LW + 3;
    bool fuelPg = screen == SCR_FUEL;
    bool sendOk = mapPg && fioSt == FIO_IDLE && !editUnsaved && countDirty(fuelPg) > 0 && (fuelPg ? locFuel.ofs : locIgn.ofs) >= 0;
    if (mapPg && !isBtn && still && midBtn && sendOk) {
      mapHoldFrac = held / 2000.0f;
      if (held > 2000) {                                          // GIỮ 2 giây nút giữa = GỬI bảng xăng xuống ECU
        mapHoldFrac = 0; longDone = true;
        fioFuel = fuelPg;
        if (!liveOk()) fioSay("CHUA KET NOI ECU", false);
        else if (tableSendStart(fuelPg)) fioSay(fuelPg ? "DANG GUI XANG..." : "DANG GUI LUA...", true);
      }
    }
    if (mapPg && !isBtn && still && leftBtn && held > 3000 && countDirty(screen == SCR_FUEL)) {
      editRevert(screen == SCR_FUEL); longDone = true;              // GIỮ 3 giây nút NHẬP SỐ = bỏ sửa
    }
    if (!isBtn && still && held > 1000 && !onMapRow && screen == SCR_DASH) { rpmPeak = 0; longDone = true; }
    if (isBtn && held > 3000) { longDone = true; runTouchCal(); down = false; return; }
  }
  if (!pressed) mapHoldFrac = 0;
  if (!pressed && down) {
    down = false;
    uint32_t dur = now - t0;
    if (onGrid) { onGrid = false; return; }                     // chạm/kéo trên lưới: không đổi trang
    if (kpOpen) {                                                 // bàn phím đang mở: chỉ nhận phím
      if (isBtn) kpOpen = false;                                  // BOOT = đóng bàn phím
      else if (abs(dx) < 20 && abs(dy) < 20 && dur < 800) kpTap(sx, sy);
      return;
    }
    if (longDone || dur < 30) return;
    if (isBtn) { screen = (screen + 1) % SCREENS; return; }
    if (abs(dx) >= SWIPE_MIN_PX && abs(dx) > 2 * abs(dy)) { screen = (screen + (dx < 0 ? 1 : SCREENS - 1)) % SCREENS; return; }
    if (screen == SCR_DASH && abs(dx) < 20 && abs(dy) < 20 && dur < 800) dashMapTap(sx, sy);
    if (screen == SCR_ECUTBL && abs(dx) < 20 && abs(dy) < 20 && dur < 800) tblTap(sx, sy);
    if ((screen == SCR_FUEL || screen == SCR_IGN) && abs(dx) < 20 && abs(dy) < 20 && dur < 800) mapTap(sx, sy);
  }
}

bool liveOk() { return lastDataRx && millis() - lastDataRx < ECU_TIMEOUT; }

// #####################################################################
// DỮ LIỆU GỬI ĐIỆN THOẠI (JSON) – dùng chung cho WiFi và Bluetooth
// #####################################################################
#if WIFI_ENABLE || BLE_ENABLE
static void jsonNum(String& o, const char* k, float v, int dec) {          // "k":v  (NAN -> null)
  o += '"'; o += k; o += "\":";
  if (isnan(v)) o += "null"; else o += String(v, dec);
  o += ',';
}
static void jsonHex(String& o, const uint8_t* b, int n) {
  static const char H[] = "0123456789ABCDEF";
  for (int i = 0; i < n; i++) { o += H[b[i] >> 4]; o += H[b[i] & 15]; }
}
static uint32_t tableHash(bool fuel) {                                     // đổi khi bảng / ô sửa thay đổi
  uint32_t h = fuel ? (locFuel.ofs >= 0) * 7 + tblMapNo[0] * 131 : (locIgn.ofs >= 0) * 7 + tblMapNo[1] * 131;
  for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++) {
    uint32_t v = fuel ? (ecuFuel[r][c] * 3u + ecuFuel0[r][c] + dirtyFuel[r][c]) : (ecuIgn[r][c] * 3u + ecuIgn0[r][c] + dirtyIgn[r][c]);
    h = h * 31 + v;
  }
  return h & 0x7FFFFFFF;
}
bool bleLinked();
int phoneCount();
// toàn bộ số đang có -> JSON (WiFi /api/live và Bluetooth dùng chung)
void buildLive(String& o) {
  o = ""; o.reserve(1600);
  o += "{\"fw\":\"" FW_VERSION "\",";
  o += "\"up\":"; o += millis(); o += ",\"heap\":"; o += ESP.getFreeHeap(); o += ",\"cli\":"; o += phoneCount(); o += ",\"ble\":"; o += bleLinked() ? 1 : 0; o += ',';
  o += "\"link\":"; o += show.link; o += ',';
  jsonNum(o, "rpm", show.rpm, 0); jsonNum(o, "kmh", show.kmh, 1); jsonNum(o, "tps", show.tps, 1);
  jsonNum(o, "afr", show.afr, 2); jsonNum(o, "v", show.vbat, 2); jsonNum(o, "peak", show.rpmPeak, 0);
  o += "\"gps\":["; o += show.gpsSt; o += ','; o += gps.sats; o += ','; o += String(gps.kmh, 1); o += ','; o += String(gps.hz, 1); o += "],";
  o += "\"map\":{\"sel\":"; o += show.selMap; o += ",\"run\":"; o += show.mapIdx; o += ",\"no\":"; o += show.curveNo;
  o += ",\"busy\":"; o += show.mapBusy ? 1 : 0; o += "},";
  o += "\"ecu\":{\"len\":"; o += raw.have ? raw.len : 0; o += ",\"good\":"; o += ecuGood; o += ",\"bad\":"; o += ecuBad;
  o += ",\"age\":"; o += lastRx ? millis() - lastRx : 0; o += ",\"b\":\""; if (raw.have) jsonHex(o, raw.b, raw.len); o += "\"},";
  {                                                                        // byte thô gần nhất
    uint8_t lg[RX_LOG]; int n = rx.total < RX_LOG ? rx.total : RX_LOG;
    for (int i = 0; i < n; i++) lg[i] = rxRing[(rxRingHead - n + i + RX_LOG) % RX_LOG];
    o += "\"rx\":{\"tot\":"; o += rx.total; o += ",\"polls\":"; o += rx.polls; o += ",\"mr\":"; o += rx.mapReplies;
    o += ",\"ago\":"; o += rxLastByteAt ? millis() - rxLastByteAt : 0; o += ",\"log\":\""; jsonHex(o, lg, n); o += "\"},";
  }
  const char* msg = "";  bool ok = true, mf = true;
  if ((int32_t)(millis() - fioMsgUntil) < 0) { msg = fioMsg; ok = fioMsgOk; mf = fioMsgFuel; }
  else if ((int32_t)(millis() - editMsgUntil) < 0) msg = editMsg;
  const char* bz = fioSt == FIO_IDLE ? "" : (fioSt == FIO_READ ? (fioVerify ? "DANG KIEM TRA..." : (fioFuel ? "DANG DOC XANG..." : "DANG DOC LUA..."))
                                                                : (fioFuel ? "DANG GUI XANG..." : "DANG GUI LUA..."));
  o += "\"t\":{\"f\":["; o += locFuel.ofs >= 0 ? 1 : 0; o += ','; o += tblMapNo[0]; o += ','; o += countDirty(true); o += ','; o += tableHash(true);
  o += "],\"i\":["; o += locIgn.ofs >= 0 ? 1 : 0; o += ','; o += tblMapNo[1]; o += ','; o += countDirty(false); o += ','; o += tableHash(false);
  o += "],\"uns\":"; o += editUnsaved ? 1 : 0; o += ",\"sav\":"; o += editsSaved ? 1 : 0;
  o += ",\"busy\":\""; o += bz; o += "\",\"msg\":\""; o += msg; o += "\",\"ok\":"; o += ok ? 1 : 0; o += ",\"mf\":"; o += mf ? 1 : 0; o += "},";
  o += "\"dump\":{\"st\":"; o += tblSt; o += ",\"len\":"; o += tblLen; o += ",\"tot\":"; o += tblTotal; o += ",\"sum\":"; o += tblSumOk ? 1 : 0;
  o += ",\"diff\":"; o += diffHasPrev ? diffN : -1; o += "},";
  o += "\"cfg\":{\"rpm\":"; o += RPM_IDX; o += ",\"tps\":"; o += TPS_IDX; o += ",\"volt\":"; o += VOLT_IDX;
  o += ",\"afr\":"; o += AFR_SOURCE == 1 ? AFR_IDX : -1; o += ",\"afrSrc\":"; o += AFR_SOURCE; o += "}}";
}
// bảng XĂNG / LỬA -> JSON
void buildTable(String& o, bool fuel) {
  bool ecu = fuel ? locFuel.ofs >= 0 : locIgn.ofs >= 0;
  o = ""; o.reserve(9000);
  o += "{\"src\":\""; o += ecu ? "ecu" : "file"; o += "\",\"map\":"; o += ecu ? tblMapNo[fuel ? 0 : 1] : 0;
  o += fuel ? ",\"unit\":\"ms\",\"k\":1000" : ",\"unit\":\"do\",\"k\":10";
  o += ",\"tps\":["; for (int r = 0; r < MAPF_ROWS; r++) { if (r) o += ','; o += MAPF_TPS[r]; }
  o += "],\"rpm\":["; for (int c = 0; c < MAPF_COLS; c++) { if (c) o += ','; o += MAPF_RPM[c]; }
  o += "],\"v\":[";                                                        // xăng: ms x 1000 ; lửa: độ x 10
  for (int r = 0; r < MAPF_ROWS; r++) {
    o += r ? ",[" : "[";
    for (int c = 0; c < MAPF_COLS; c++) {
      if (c) o += ',';
      if (fuel) o += ecu ? ecuFuel[r][c] * 2 : MAPF_FUEL[r][c] * 10;
      else o += ecu ? deg10FromIgnRaw(ecuIgn[r][c], IGN_OFF) : MAPF_IGN[r][c];
    }
    o += ']';
  }
  o += ']';
  if (ecu) {
    o += ",\"o\":[";
    for (int r = 0; r < MAPF_ROWS; r++) {
      o += r ? ",[" : "[";
      for (int c = 0; c < MAPF_COLS; c++) { if (c) o += ','; o += fuel ? ecuFuel0[r][c] * 2 : deg10FromIgnRaw(ecuIgn0[r][c], IGN_OFF); }
      o += ']';
    }
    o += "],\"d\":\"";
    for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++) o += (fuel ? dirtyFuel[r][c] : dirtyIgn[r][c]) ? '1' : '0';
    o += '"';
  }
  o += '}';
}
#endif

// #####################################################################
// WIFI + TRANG WEB CHO ĐIỆN THOẠI (iPhone / Android – mở bằng trình duyệt)
//   /            trang web (giao diện điện thoại)
//   /api/live    toàn bộ số đang có (JSON) – trang web hỏi 4 lần / giây
//   /api/table?t=f|i   bảng XĂNG / LỬA đang có (đọc từ ECU, đã sửa trên đồng hồ, số gốc ECU)
//   /api/map?n=0..3    đổi MAP (giống chạm nút MAP trên đồng hồ)
//   /api/read?t=f|i    đọc lại bảng từ ECU (chỉ khi không có ô sửa chưa gửi)
//   /api/dumpread      đọc bảng thô (lệnh AB) ;  /api/dump = tải dữ liệu thô (dump.bin)
// #####################################################################
#if WIFI_ENABLE
// trang web (web/index.html) đã nén gzip – 6635 byte (gốc 17331 byte). TỰ SINH, KHÔNG SỬA TAY
const uint8_t WEB_GZ[] PROGMEM = {
  0x1F,0x8B,0x08,0x00,0x00,0x00,0x00,0x00,0x02,0xFF,0xAD,0x5C,0x7B,0x6F,0xE3,0xD8,0x75,0xFF,0xDF,0x9F,0x82,0xA3,0x99,0x1D,
  0x92,0x23,0x4A,0xA6,0x24,0xDB,0xEB,0x95,0x44,0x19,0x33,0xF6,0xEC,0x8E,0x11,0xCF,0xEC,0x60,0xC7,0x93,0x6E,0xA0,0x18,0x31,
  0x45,0x52,0x12,0x23,0x8A,0x54,0x49,0x4A,0x96,0xA3,0x11,0x90,0x36,0x40,0x5B,0x20,0x0D,0xBA,0xDB,0x4D,0x51,0xF4,0x11,0x20,
  0x69,0x5A,0x14,0x48,0x93,0x26,0x40,0x02,0x04,0x1D,0x03,0x2D,0x50,0x0F,0xF6,0x7B,0x38,0x9F,0xA4,0xBF,0x73,0xEF,0x25,0x45,
  0xEA,0xE1,0x99,0xED,0x06,0xC8,0x8E,0x78,0x5F,0xE7,0x9C,0x7B,0xEE,0x79,0xDF,0xEB,0x34,0xEF,0x1C,0x7D,0x7C,0x78,0xFA,0xAD,
  0xE7,0x8F,0xA5,0x7E,0x3C,0xF4,0x5A,0x5B,0x4D,0xFA,0x91,0x3C,0xD3,0xEF,0x19,0x85,0x89,0x5B,0x68,0x35,0xFB,0x8E,0x69,0xB7,
  0x9A,0x43,0x27,0x36,0x25,0xAB,0x6F,0x86,0x91,0x13,0x1B,0x85,0x71,0xDC,0x2D,0xED,0x17,0x30,0x99,0x75,0xFB,0xE6,0xD0,0xA1,
  0xC9,0xCE,0xC5,0x28,0x08,0xE3,0x82,0x64,0x05,0x7E,0xEC,0xF8,0x98,0x76,0xE1,0xDA,0x71,0xDF,0xB0,0x9D,0x89,0x6B,0x39,0x25,
  0xD6,0xD0,0x5C,0xDF,0x8D,0x5D,0xD3,0x2B,0x45,0x96,0xE9,0x39,0x46,0x45,0x4B,0x56,0x95,0xBA,0x6E,0x6C,0x58,0xC1,0xC4,0x09,
  0x97,0xC0,0x9A,0xA3,0x91,0xE7,0x94,0x86,0x41,0xC7,0xC5,0xCF,0x85,0xD3,0x29,0xA1,0xA3,0x64,0x99,0x23,0xB3,0xE3,0x39,0x19,
  0x54,0x97,0x4E,0x54,0x68,0x65,0xD7,0xBD,0xDB,0x8A,0xB7,0xA3,0x8A,0x62,0x33,0x1E,0x47,0xA5,0x8E,0x19,0xE2,0xF3,0x32,0x07,
  0xA1,0xE3,0x99,0xD6,0xA0,0x14,0x87,0xA6,0x1F,0x79,0x63,0x0B,0x5D,0x79,0x0A,0xE2,0xBE,0x33,0x74,0x4A,0x56,0xE0,0x05,0x61,
  0x66,0xD1,0x5D,0xBD,0xA6,0xEF,0xE9,0x16,0xA1,0x8E,0xDD,0xD8,0x73,0x5A,0x9F,0x3C,0x7F,0x2A,0x7D,0x78,0xDC,0xDC,0xE6,0xAD,
  0xAD,0x26,0xC3,0xD2,0xDA,0xAA,0x87,0x41,0x10,0xCF,0x4A,0xA5,0x4E,0xAF,0x2E,0x96,0x34,0x4A,0xA5,0x91,0x8F,0x86,0x59,0xA9,
  0x56,0x75,0x34,0x1C,0xBB,0x7E,0xB7,0x62,0x56,0xCD,0x9D,0x2A,0x1A,0x71,0x88,0x46,0xA5,0xD2,0xA9,0xD2,0xB4,0x78,0x5A,0xBF,
  0xEB,0x98,0xDD,0xBD,0x6E,0x17,0x0D,0xDB,0x1D,0xD6,0xEF,0xEE,0x75,0xF6,0xF5,0x0F,0x68,0x68,0x38,0xAE,0xDF,0xAD,0xED,0xEC,
  0xEC,0xEC,0x52,0xC3,0xBA,0x04,0x38,0xDD,0xD9,0x65,0xF3,0x3C,0xB7,0x7E,0xB7,0x83,0x25,0xB5,0x0E,0x1A,0x3D,0x80,0xAB,0x56,
  0x1D,0xFD,0x7D,0x13,0x0D,0x13,0x00,0xBA,0xDD,0x8E,0x53,0xA1,0x46,0x10,0x52,0x63,0xDF,0xAC,0xD0,0x9A,0xD0,0xA6,0x46,0xAD,
  0xB6,0xBB,0x8B,0x46,0xC7,0x03,0x68,0x7B,0xBF,0xD3,0xED,0xCE,0xB7,0x1E,0xCC,0x3A,0xC1,0xB4,0x14,0xB9,0xDF,0x73,0xFD,0x5E,
  0xBD,0x13,0x84,0xB6,0x13,0x96,0xD0,0xD3,0x20,0xB6,0x0E,0xDC,0xB8,0x14,0x9B,0xA3,0x52,0xDF,0xED,0xF5,0x3D,0xFC,0x17,0x73,
  0x1E,0xD5,0x19,0x23,0x47,0x66,0x08,0x36,0xCD,0xB7,0x3A,0x81,0x7D,0x39,0x1B,0x9A,0x61,0xCF,0xF5,0xEB,0x7A,0xA3,0x03,0x46,
  0xF7,0xC2,0x60,0xEC,0xDB,0xF5,0x89,0x19,0x2A,0xC4,0x15,0xB5,0xC1,0x57,0xF1,0x76,0x3C,0x55,0x1B,0x5D,0xB0,0xB8,0x5E,0xD9,
  0x19,0x4D,0xA5,0x12,0x3F,0xC9,0xE8,0x32,0x8A,0x9D,0xA1,0xC6,0x7F,0x4A,0x63,0x57,0xFB,0x24,0xE8,0x04,0x71,0xA0,0x45,0xC0,
  0x53,0x8A,0x9C,0xD0,0xED,0x36,0x46,0xA6,0x6D,0x13,0x89,0x8E,0x3F,0x51,0x22,0xB3,0xEB,0x94,0x80,0xDE,0x2C,0xB9,0x3E,0xA4,
  0xBC,0x14,0x07,0x23,0x55,0xD2,0x25,0x08,0xAA,0xA5,0xEC,0x11,0xD8,0xA2,0xB4,0x6E,0x1A,0x40,0xC6,0xC1,0x50,0x55,0xE7,0x5B,
  0xA4,0x29,0x4E,0x38,0xB3,0xDD,0x68,0xE4,0x99,0x97,0xF5,0xAE,0xE7,0x4C,0x1B,0x26,0x76,0xE8,0x97,0x5C,0x10,0x10,0xD5,0x49,
  0x44,0x9C,0xB0,0xD1,0x33,0x47,0xF5,0xFD,0xD1,0x34,0xC5,0x5D,0xD1,0x01,0xBB,0x52,0x45,0x4F,0xCA,0x28,0x82,0x58,0xAF,0xA0,
  0x3B,0x0A,0x3C,0xD7,0x96,0xF8,0x1E,0x1D,0x5B,0x6D,0x8C,0x82,0x08,0xFA,0x13,0xF8,0xF5,0x28,0x76,0xAD,0xC1,0x65,0x03,0x34,
  0x6E,0x62,0xCF,0xF7,0x40,0x9F,0xED,0x4C,0xEB,0xBB,0x09,0x61,0x52,0x67,0x46,0x2C,0xA2,0x53,0x71,0xEA,0x15,0xA2,0xC0,0x73,
  0x62,0x10,0x54,0x02,0xD3,0x2D,0x46,0xC8,0x68,0x3A,0x4F,0xA6,0x4A,0xAE,0x98,0x4C,0xD2,0x58,0xF7,0x83,0x70,0x68,0x7A,0x39,
  0x8E,0x5B,0x97,0xD8,0x71,0x79,0xE4,0x7A,0x9E,0x38,0xA6,0x92,0xE7,0x74,0xE3,0xBA,0x39,0x8E,0x83,0x74,0x67,0x35,0xDA,0x98,
  0xBE,0xD8,0x58,0x68,0xDA,0xEE,0x38,0xAA,0x57,0xA9,0x2B,0x43,0x4A,0x35,0x69,0x5E,0x38,0x24,0x0E,0xF5,0x3D,0x5D,0x07,0xE8,
  0x60,0x30,0xCB,0xEC,0xEB,0xAE,0xBE,0x5F,0xFD,0x00,0x02,0x98,0x25,0xA1,0x17,0xAA,0xF3,0xF2,0x85,0x99,0x9B,0x56,0x75,0xAA,
  0x3B,0xFA,0x7E,0x6E,0x9A,0x39,0xC4,0xB4,0x8E,0x69,0xE7,0xE6,0xD5,0xF4,0x8A,0xBE,0x04,0x2E,0xB4,0xB1,0x23,0xDF,0x9C,0xCC,
  0x52,0x26,0x77,0xDD,0xA9,0x63,0x37,0xD8,0xBE,0xF4,0x46,0xC8,0x68,0x03,0xB3,0xF9,0xE9,0xE8,0x8D,0xDC,0x39,0xE7,0x48,0xDD,
  0xD3,0x3B,0x95,0x9D,0x64,0xD3,0x74,0x44,0x6B,0x8F,0x92,0x33,0x29,0x39,0xED,0x5B,0x44,0x2B,0x3D,0xCA,0x0F,0x18,0x7D,0x52,
  0x67,0x8C,0x6E,0x7F,0x46,0x78,0xEB,0x95,0x2C,0x66,0x3F,0xF0,0x1D,0x81,0x16,0xF4,0x65,0xF7,0x06,0x23,0xA0,0xE6,0x05,0x4E,
  0x97,0x16,0x7C,0xBF,0xE5,0x18,0x16,0xF8,0xCA,0x40,0xB9,0x24,0x00,0x0D,0xA6,0xE4,0x7D,0xD3,0x0E,0x2E,0xEA,0x8C,0x62,0x40,
  0xAD,0x32,0xD8,0x19,0x19,0x89,0x1C,0x8B,0x98,0x99,0xAA,0x05,0x23,0x32,0x25,0x05,0xD3,0xE7,0x62,0x46,0x39,0x33,0xA9,0xE3,
  0x05,0xD6,0x00,0x42,0x60,0x99,0x61,0xEE,0xDC,0x38,0xDC,0x91,0xAF,0x26,0xDB,0x5C,0xC7,0xD9,0xBC,0xB4,0xB1,0x7D,0xAD,0xEA,
  0x9A,0x10,0xDA,0x44,0xD7,0xD0,0x0F,0x74,0x9E,0x99,0xD3,0x91,0x65,0x8E,0xBC,0xAF,0xEB,0xCB,0x3A,0x53,0xDE,0xC5,0xC2,0x72,
  0x34,0xEE,0xCC,0x56,0xD8,0x9D,0x07,0x04,0xE8,0x1D,0xB7,0x97,0x81,0x4E,0x26,0x25,0x07,0x7D,0x9F,0xA0,0xBB,0xBE,0x53,0xEA,
  0xF3,0x76,0x85,0x8F,0x02,0xA2,0x6B,0xE2,0xD7,0x1F,0x0F,0x61,0xB2,0xAC,0x7A,0x6C,0x76,0xC6,0x1E,0xBC,0x11,0xDA,0x51,0x23,
  0x76,0xA6,0x71,0x89,0xD9,0x98,0x3A,0x93,0x4F,0x60,0xE9,0x85,0xAE,0x5D,0x4D,0x19,0x49,0xAD,0x06,0xFD,0x53,0x82,0x09,0x42,
  0x4F,0xCC,0x3C,0xD2,0x78,0xE8,0x83,0x31,0xDD,0x50,0xC2,0x7F,0xCC,0x1E,0xB1,0xFD,0xB3,0xA5,0xB5,0x77,0x59,0x1A,0x3A,0x23,
  0xC7,0x8C,0x95,0x9A,0x86,0xF5,0x6A,0x62,0xD0,0x80,0x7B,0xE8,0xDA,0x99,0x1D,0xD6,0xD6,0xED,0x70,0x99,0xE2,0xB7,0x6F,0x92,
  0x38,0x67,0x86,0x33,0xC1,0x95,0xBD,0x15,0x73,0x52,0x1B,0x4D,0x57,0x2D,0x60,0x0C,0xBA,0xC4,0x11,0x93,0x02,0xD2,0x2A,0x0A,
  0x2E,0xBA,0x1E,0x44,0xB5,0xEF,0xDA,0xB6,0xE3,0x93,0x4D,0x08,0x5B,0x6E,0x5E,0xE4,0x1A,0x09,0xEF,0x75,0xFD,0xBD,0x55,0x34,
  0xA0,0x24,0x36,0xAD,0x7E,0xDE,0xC2,0xD3,0xEE,0x49,0x50,0xB2,0x96,0x9E,0x06,0x4A,0x8E,0x6F,0x27,0xE0,0x76,0x76,0xD6,0x4B,
  0x1C,0x03,0x47,0xA6,0x76,0x45,0x95,0x17,0xBB,0x58,0x92,0x66,0x2E,0x49,0xB1,0xFF,0x95,0xB5,0x62,0xD9,0x5D,0x2E,0xC1,0xD5,
  0xB3,0x5A,0x42,0xEB,0xF7,0xD7,0x08,0x7F,0x46,0xA4,0x77,0x12,0x42,0xCA,0xD6,0xE5,0x4C,0xC0,0x5A,0x36,0x0F,0x2B,0xE6,0x22,
  0x67,0x24,0x6B,0x7A,0xCD,0x9A,0x33,0x08,0xBD,0x70,0x1D,0x04,0x98,0xF7,0x65,0x73,0xDF,0x58,0xF5,0x08,0x1C,0x82,0x39,0x5C,
  0x07,0x01,0x96,0x7F,0xD9,0x13,0x34,0x56,0x9D,0x05,0xDF,0x46,0x1D,0x87,0x4A,0x11,0xA2,0x3D,0x0B,0x48,0xB5,0xE3,0xCB,0x7A,
  0x79,0x87,0x24,0xDA,0x1C,0x45,0x5F,0x41,0x23,0x76,0x96,0x35,0x22,0x0C,0x2E,0x56,0xC5,0x65,0x7F,0xB4,0x36,0x30,0x60,0x52,
  0x73,0x11,0x62,0x02,0xFD,0x43,0xC2,0x76,0x31,0x4B,0x85,0x96,0x39,0xD6,0x77,0x37,0x7A,0x3A,0x13,0xB8,0x69,0x62,0x4B,0xF6,
  0xAA,0x93,0xFE,0x7C,0x2B,0xA6,0x0D,0x96,0xB3,0xAC,0xF2,0xB0,0x3D,0xA7,0x1E,0x39,0x08,0xBB,0xB0,0x9B,0x04,0x48,0x26,0x20,
  0x10,0x51,0x15,0x61,0x1C,0xBB,0x88,0x8D,0xFD,0x80,0x06,0x1D,0xED,0xA9,0xE3,0x7B,0x81,0x96,0xB6,0x53,0xD8,0x52,0xDC,0x9F,
  0x2D,0x07,0x29,0x6B,0x7C,0xE3,0x7A,0x63,0xB9,0x70,0x3C,0xA9,0x28,0x52,0xDC,0x45,0x0A,0x9E,0xB8,0xC0,0x6A,0x16,0x13,0x62,
  0x15,0xC2,0xC7,0x82,0xA0,0x79,0xDA,0x4D,0xA1,0x23,0x75,0x0B,0xBF,0x9D,0xAC,0xAC,0xCC,0x97,0x17,0xC2,0xBF,0x87,0x11,0xA2,
  0xCF,0xBE,0xEB,0xD9,0xCB,0xB3,0x6B,0x19,0x3C,0xF6,0x6C,0x08,0xBD,0x65,0xF9,0x4B,0x7D,0x87,0x18,0x2B,0x98,0x5A,0x25,0xAD,
  0x5E,0xB1,0x67,0x09,0xE5,0xBA,0x44,0xC3,0x7C,0xA3,0x08,0x92,0xBB,0x7C,0xA6,0xF0,0x96,0xF0,0xBE,0xE4,0x88,0xF0,0x1F,0x02,
  0x70,0xC4,0x2B,0x4B,0x01,0x12,0x89,0xCE,0x02,0x7D,0xD9,0x9E,0xAD,0x71,0xB4,0xBA,0x70,0xB6,0x8B,0x20,0x27,0xB3,0xC2,0x9B,
  0xDC,0xB6,0x84,0xC8,0xC9,0xCE,0x8E,0x66,0xC1,0x38,0x26,0xD7,0x43,0x98,0x73,0x92,0x45,0x5A,0x2B,0xC6,0x4A,0x41,0xB7,0x0B,
  0x30,0xF5,0x12,0x37,0x41,0xFD,0xE9,0x57,0x50,0x8B,0xFD,0x85,0x5A,0xEC,0x88,0xD5,0x92,0xED,0x4E,0xBE,0xA6,0x67,0xDF,0xCB,
  0x98,0x2C,0x0A,0x35,0x77,0x52,0x71,0xAD,0xBD,0x45,0x5C,0xD7,0xF9,0x4D,0x4E,0x92,0x14,0x21,0xD0,0xF5,0x96,0x9C,0x42,0x66,
  0x36,0x89,0x49,0xE3,0x16,0x57,0xFF,0x41,0x66,0x7B,0x65,0xB8,0x8A,0x0D,0x56,0xE9,0x5D,0x42,0x56,0x01,0x64,0xB0,0xC1,0xBA,
  0x02,0xCD,0x60,0xF2,0x2E,0x67,0x40,0x96,0x23,0x75,0xF4,0x3B,0x49,0xFC,0x93,0x31,0xE5,0xE4,0xD9,0x00,0x4B,0x02,0x6B,0xFC,
  0xBA,0x1F,0xF7,0xB9,0x46,0x28,0x81,0x6D,0xAB,0x2B,0x51,0xCD,0x7C,0x6B,0x14,0x3A,0xB3,0x8B,0x3E,0x0C,0x17,0x33,0x13,0x4E,
  0x1D,0x6D,0x66,0xB4,0x1A,0x17,0x20,0xB3,0xD4,0x41,0xF4,0x3A,0xA8,0xB3,0x7F,0xC1,0x31,0x4F,0x9C,0x47,0xF5,0x6D,0xE7,0x91,
  0x66,0x7A,0x4B,0x5E,0x6A,0xBE,0x75,0x17,0x62,0xB7,0x14,0x3B,0xE6,0xC3,0x73,0xD2,0xFE,0x5D,0x9D,0x65,0x33,0x5D,0x8E,0x4A,
  0x84,0xEA,0xEC,0x33,0xB5,0x1B,0xB9,0x2C,0x29,0x09,0xFF,0x37,0x88,0x5A,0xB8,0xE4,0x2E,0x43,0xFB,0x76,0x77,0xA9,0xE7,0xED,
  0x40,0x62,0xCE,0xF3,0xCE,0x93,0x9C,0x49,0xD4,0x63,0xA6,0x24,0x09,0x32,0xF6,0x57,0xCE,0x61,0x35,0x00,0x6F,0x6E,0xF3,0x82,
  0x40,0x73,0x9B,0x17,0x62,0xC8,0xBA,0x51,0x95,0x86,0xE5,0x69,0x68,0xB2,0xFA,0x41,0xD3,0x6D,0x51,0x09,0xC1,0xC5,0xAC,0x4E,
  0xAB,0x49,0xE7,0x28,0x59,0x9E,0x19,0x45,0x46,0x01,0x91,0x69,0x41,0x72,0x6D,0xA3,0xD0,0x87,0x27,0x43,0x7D,0x62,0x9B,0x06,
  0xF3,0x53,0x28,0x87,0x93,0x90,0x1F,0xF1,0x79,0x50,0xF5,0x41,0xA1,0x55,0x2E,0x97,0x93,0xA9,0xDB,0x02,0xD5,0x56,0x93,0xD4,
  0x83,0xA6,0xE0,0x44,0x0A,0xAD,0xA7,0x37,0xAF,0xFF,0xF5,0x54,0xFA,0xC6,0xCD,0xEB,0xFF,0x3E,0x95,0x9E,0xDD,0x5C,0x7D,0x76,
  0x2C,0x7D,0xF3,0xE6,0xEA,0x1F,0x8F,0xA5,0x37,0x9F,0xDD,0x5C,0xFD,0xED,0xB3,0x8F,0xA4,0x27,0xF8,0x91,0xFE,0xF0,0xFD,0x2F,
  0xA4,0x81,0x7B,0x73,0xF5,0x03,0x98,0x99,0xD0,0x94,0xFE,0xC4,0xFD,0xD0,0x45,0xDF,0x3F,0x83,0xE4,0xEF,0x7C,0x78,0xFC,0x87,
  0xEF,0xFF,0xA4,0xB9,0x0D,0x98,0xAD,0x2D,0x14,0x3D,0x78,0x0A,0xC0,0xC0,0x47,0x25,0xDB,0x8C,0xFA,0x85,0x84,0xBC,0xC0,0x47,
  0xAD,0x44,0x62,0xC8,0x45,0x0F,0x05,0x4D,0x9C,0x58,0xF6,0xD5,0x12,0x50,0x72,0x73,0x58,0x14,0x4C,0x0B,0x73,0xBD,0x94,0x4E,
  0x60,0x7E,0xA6,0x07,0xFE,0xB9,0x90,0x67,0x07,0x72,0x80,0x82,0xC4,0x78,0x8E,0xF9,0x79,0x95,0x2B,0x10,0xB3,0xD7,0xB1,0x30,
  0xE5,0x32,0xAC,0xDD,0x60,0xC1,0x65,0x46,0x57,0x16,0x1B,0x32,0x00,0x3E,0x2F,0x1C,0x0D,0x0B,0x2D,0x5D,0x4C,0x10,0xE4,0xFF,
  0xD1,0x28,0xF5,0x5C,0x50,0xFA,0x8D,0xA7,0xDB,0x4F,0x6E,0x25,0xB5,0x37,0x8A,0xD2,0xD5,0xCB,0x19,0xFC,0xBB,0x6C,0x61,0x30,
  0xEC,0xAF,0x6C,0x61,0xD3,0x49,0xD4,0x36,0x9D,0xC4,0xBB,0x6C,0x27,0x08,0xB1,0x9D,0xD3,0xE7,0x2F,0x04,0x49,0xD2,0xCA,0x76,
  0x5A,0xEF,0x25,0xD4,0x66,0x10,0x20,0x15,0x11,0x32,0x82,0x7D,0xA6,0x74,0x66,0x37,0x62,0xA2,0xD4,0xD8,0x74,0xD9,0x9C,0x4E,
  0x9C,0x61,0xC6,0x8A,0x53,0x62,0x04,0x70,0xED,0x7A,0xDB,0x79,0xBD,0xB3,0x20,0x3D,0xFC,0xF0,0x93,0x8D,0xFB,0x61,0x24,0x99,
  0x5D,0xC4,0x26,0x8B,0x73,0x58,0xB7,0x33,0x4C,0x29,0xB4,0x4A,0xA5,0x72,0xE9,0x2D,0x9B,0x63,0xF3,0xFE,0x78,0xF4,0xF7,0x88,
  0x1D,0xDF,0xFC,0xF8,0xE4,0x74,0xF3,0x81,0x7C,0xF3,0x36,0xB2,0x27,0x81,0x17,0xBF,0x13,0xDD,0x6C,0xE2,0xC6,0x53,0xE9,0xAD,
  0x3F,0x95,0x75,0x22,0xB8,0xAA,0x4C,0xD9,0xBD,0xE5,0xF3,0x32,0xD8,0xE4,0x42,0x8B,0x8C,0xD8,0x8F,0x8F,0xA5,0xA7,0x0F,0x9F,
  0xAF,0x92,0x48,0x19,0x01,0xDF,0x08,0xFB,0x5A,0xA3,0x22,0xE9,0x19,0x62,0x82,0xEB,0x77,0x83,0x65,0x4C,0x22,0x21,0x2D,0xE4,
  0x29,0x07,0xCB,0xB8,0x11,0x5C,0xB5,0x87,0x5D,0x26,0x07,0xC9,0xE8,0xD2,0xA0,0x9B,0x1B,0x5C,0x1E,0x75,0xAC,0x71,0xE1,0xAD,
  0xDC,0x58,0x6F,0x5A,0x5A,0x1F,0x5D,0x7F,0x71,0x2C,0x1D,0xDD,0x5C,0xFD,0xA7,0x74,0x72,0x7C,0x73,0xF5,0x17,0x2F,0xA5,0xC7,
  0x87,0x2F,0x6F,0x35,0x29,0x40,0xB6,0x6E,0xBF,0x1B,0xCD,0xCA,0x9A,0xA3,0xEA,0x4F,0x85,0xBB,0x9A,0xAE,0xB7,0xEB,0x8C,0xF8,
  0x35,0xFC,0x24,0x1F,0xBC,0x7A,0xC4,0xAD,0x47,0xDF,0x3A,0x7D,0x2C,0x3D,0x7B,0x72,0xF3,0xFA,0x97,0xCF,0xA4,0xD3,0x27,0xD7,
  0x3F,0x96,0x50,0xC9,0x95,0x3A,0x97,0xB1,0x23,0xF5,0x6E,0x5E,0xFF,0xBB,0x2F,0xF9,0xFD,0x9B,0xD7,0xFF,0x16,0xAB,0xB7,0x9C,
  0x61,0x38,0x5D,0xB3,0x25,0x3A,0x3E,0x49,0x4F,0x0F,0x10,0x21,0x90,0x98,0xEB,0x05,0x3D,0xEA,0x45,0xC7,0x3B,0x1C,0x2B,0x03,
  0xFC,0x35,0x44,0x95,0xC9,0x10,0xED,0x0A,0xEE,0xF6,0xF4,0xF8,0xD9,0xEA,0x26,0x06,0x13,0x61,0xAA,0x27,0x85,0x5B,0x58,0xFE,
  0x95,0x51,0x3E,0xBA,0x79,0xFD,0x2F,0x84,0x92,0xF8,0x09,0x91,0x90,0x14,0xEF,0xE6,0xEA,0x2F,0xFD,0xBE,0xF4,0xF0,0xD1,0x6D,
  0x8C,0xB4,0xC7,0x43,0xAE,0x0D,0xEB,0x0D,0x10,0xC9,0xE0,0x9A,0x73,0x65,0xEA,0xD8,0xE4,0x15,0xC8,0xD4,0x48,0xC4,0xBE,0x64,
  0x0E,0x0B,0x52,0xE0,0x5B,0x1E,0x12,0x4C,0x18,0x42,0x2B,0x56,0xE4,0x6D,0x28,0xDB,0x36,0x21,0x41,0xEC,0x69,0xCB,0x2A,0x57,
  0xE2,0xBF,0x3E,0x94,0x32,0xD4,0x22,0x3A,0x62,0x80,0x5A,0x4D,0x33,0x0B,0xCB,0xBA,0x2C,0x48,0xFD,0xD0,0xE9,0x1A,0x85,0x14,
  0x46,0x41,0x42,0xDE,0x84,0x10,0xD5,0x14,0x84,0xA3,0x76,0xE7,0xA7,0xE4,0xB1,0x50,0xCF,0x76,0xAC,0x00,0x39,0x33,0xC5,0xA1,
  0x14,0x95,0xE2,0x20,0x80,0xE7,0x58,0x4A,0x26,0x37,0xB7,0xCD,0x35,0x64,0x67,0x68,0x8E,0xFA,0xC1,0xC5,0x11,0x26,0x2B,0xA0,
  0xF4,0xD3,0xC7,0x4F,0xA5,0x27,0x8F,0x3F,0x5D,0x90,0x97,0x32,0x28,0x91,0x2C,0x02,0xDB,0x77,0xA6,0x1B,0x38,0x94,0xCD,0xF4,
  0x77,0xF4,0x49,0xBF,0x91,0xAB,0x1A,0x2C,0x09,0xE4,0xD7,0x14,0x37,0xB6,0xCB,0x8C,0x51,0x58,0x3D,0x71,0x66,0x4D,0x88,0x78,
  0x33,0xB7,0xF3,0x0C,0x87,0x3D,0x77,0xE2,0x64,0x39,0x4C,0xED,0xF2,0x77,0xA3,0xE0,0x6D,0x2C,0x4E,0xE7,0x11,0x77,0x6F,0xC5,
  0xC0,0x92,0xDB,0x83,0xD8,0xE8,0x66,0xD1,0x4C,0x71,0xA9,0xF9,0x2E,0x68,0xD2,0x79,0xEF,0x8C,0xC6,0xCD,0xED,0x66,0x6C,0xBE,
  0xD3,0x66,0xC4,0xB4,0x04,0xC9,0x6D,0xC2,0x62,0x45,0x13,0x45,0xEE,0x92,0x50,0x33,0xDA,0xD0,0x5C,0xC8,0xCA,0x5B,0xD7,0xB9,
  0xB4,0x8E,0xB0,0xE5,0x96,0x6D,0x74,0x3D,0x54,0xF1,0x27,0x91,0xC3,0xEF,0x42,0xF3,0x6C,0x33,0x36,0x4B,0x00,0xBF,0x12,0x99,
  0x1F,0x3D,0x7C,0xF1,0x64,0x85,0x96,0x64,0x36,0xFC,0xD6,0xA7,0x6F,0xFE,0xFC,0xD9,0x47,0x1B,0x27,0xC0,0x77,0x9D,0xDC,0x5C,
  0xFD,0xF2,0xE1,0xC6,0x09,0xCC,0x7D,0x31,0xB7,0xB3,0x09,0x02,0xB3,0x28,0x59,0x23,0x98,0x6E,0x10,0x1B,0x60,0x36,0xD7,0x0A,
  0xDD,0x51,0xDC,0xDA,0xC2,0x0D,0x6C,0x14,0x4B,0xF7,0x0C,0xEC,0xAD,0x65,0x07,0x16,0x0A,0xCD,0x7E,0x5C,0xEE,0x39,0xF1,0x63,
  0xCF,0xA1,0xCF,0x47,0x97,0xC7,0xB6,0xE2,0x22,0xD1,0x43,0x81,0x5F,0x3A,0x31,0xFC,0xB1,0xE7,0x69,0x38,0x5E,0x43,0xA6,0x2D,
  0xCB,0xDA,0xA9,0x31,0xEB,0xD6,0x59,0xA7,0xCB,0x7E,0xE6,0xDA,0xE9,0x13,0xEA,0x2A,0x55,0xD0,0x51,0xAA,0xCC,0xB5,0xC8,0xF1,
  0x56,0xA6,0x40,0xEB,0x26,0x8F,0x38,0x28,0xAB,0xFF,0x30,0x36,0xDA,0x67,0x5A,0x67,0x1C,0x5D,0x1A,0x5D,0xD3,0x8B,0x1C,0xAD,
  0x6B,0xBA,0x9E,0xA1,0x37,0x04,0x61,0x94,0x13,0x3D,0x7D,0xF8,0xA9,0x51,0xA9,0xA2,0x20,0xA4,0x7D,0xEB,0xF1,0x89,0xB1,0x47,
  0x1F,0x9F,0x3C,0x3E,0x32,0x50,0x36,0xC7,0xB4,0xED,0x6D,0x89,0xD2,0x9D,0xAD,0x6E,0x10,0x2A,0x44,0xA3,0x8B,0xB5,0x6E,0xB3,
  0xB6,0xDF,0x70,0x8B,0x45,0xCA,0xD3,0x09,0x88,0x63,0xA4,0x3B,0xB3,0x60,0x06,0x63,0x47,0x6C,0x8E,0x09,0x41,0xC3,0x29,0x33,
  0x81,0x2C,0x73,0x4B,0x61,0x28,0x95,0x6A,0x71,0x7F,0xFF,0xC1,0x53,0x33,0xEE,0x97,0x47,0xC1,0x85,0xE2,0x6E,0xD7,0xDE,0xD7,
  0x2A,0xE5,0xDA,0xAE,0xAA,0x16,0xE5,0xF7,0xE4,0xC6,0x3D,0x45,0x26,0x84,0xB2,0x5A,0xC6,0x75,0x2A,0x8A,0xD9,0x87,0xAC,0x2A,
  0xE0,0x20,0x27,0xCF,0x93,0xB0,0x93,0xA5,0xA0,0xB3,0x91,0x02,0x7E,0x2E,0x20,0xA3,0x53,0x66,0xF2,0xF3,0x8C,0x2E,0xC9,0x65,
  0xC8,0xAB,0x8C,0x1E,0x52,0x91,0x43,0x71,0x45,0x2E,0x23,0xEC,0x92,0xE4,0xA2,0xE2,0x16,0x2B,0x34,0x39,0x11,0x66,0x45,0x35,
  0x5A,0x0B,0x43,0x8F,0xD0,0xEA,0xC0,0x37,0xE4,0xA2,0xAB,0x12,0x9D,0x14,0x89,0x2D,0xD1,0xD9,0x01,0x9D,0x29,0x29,0x7F,0x3A,
  0x76,0xC2,0xCB,0x17,0x8E,0x07,0x29,0x0F,0xC2,0x87,0x9E,0xA7,0xC8,0x8B,0x7B,0x2D,0xAC,0xC3,0x7E,0x1E,0x63,0xA7,0x4A,0xC7,
  0x68,0xE5,0xF1,0xCD,0x48,0x02,0x3A,0x65,0x12,0x36,0x94,0xBE,0xCA,0x51,0xE3,0xAB,0x42,0x9C,0x1A,0xAD,0x29,0xDF,0xEE,0x89,
  0x1B,0xC5,0xE5,0x38,0xE8,0xF5,0x3C,0x47,0x91,0x31,0x47,0x9B,0x1A,0x46,0x47,0x55,0x6F,0x83,0x28,0x94,0x32,0x03,0x2E,0x32,
  0x5A,0xD1,0x06,0x70,0x51,0x19,0x82,0x6D,0xC8,0x51,0x49,0x2E,0x82,0x68,0x00,0x76,0xBB,0x0A,0x51,0x6F,0xC0,0x6E,0xBC,0x7A,
  0xC5,0xBF,0x20,0x04,0x64,0xA2,0x4E,0x69,0x40,0x8B,0xC3,0x31,0xCE,0x52,0x6D,0x6C,0x75,0xC7,0x3E,0x8F,0x4A,0x3C,0x27,0x1C,
  0x29,0xA6,0x86,0x21,0x75,0x16,0x3A,0xF1,0x38,0x84,0x9B,0xA5,0x02,0xB8,0xA2,0x4C,0xB4,0x01,0xB8,0xC1,0x24,0x85,0x85,0xE0,
  0xCA,0xA4,0xA8,0x74,0xDA,0x83,0xB3,0xD2,0x44,0x7D,0x10,0xD3,0xD5,0x77,0x0A,0xA3,0x4F,0xE5,0x3E,0xAC,0x8F,0x0D,0x36,0x1B,
  0x8E,0x49,0xD1,0x35,0xFE,0xE9,0xFA,0x4A,0x05,0xA0,0xA9,0xB4,0x42,0x92,0xF2,0xC2,0x68,0xB7,0x75,0xAD,0x5D,0x43,0xC9,0x7C,
  0x4F,0xD7,0xF6,0xF4,0xB3,0x33,0xAD,0x0D,0xE1,0xD3,0xDA,0x50,0x00,0xAD,0x5A,0xD1,0xB5,0x1D,0xDE,0xB5,0x47,0x5D,0x3B,0xBA,
  0x56,0xD9,0xD5,0xB5,0x1A,0xEB,0xAA,0xA0,0xA3,0xBA,0xAB,0xBD,0xCF,0xA7,0x9C,0x35,0x12,0x71,0x1C,0x40,0x1C,0x07,0xCD,0x5A,
  0x63,0x00,0x71,0xA4,0xDD,0x37,0x8D,0x17,0xED,0x41,0xB1,0x72,0xD6,0xD6,0xCF,0x54,0xB1,0x1F,0xB6,0x45,0xF4,0x9E,0xB5,0x2B,
  0x67,0x9A,0x18,0xC5,0x97,0x12,0x97,0x58,0x27,0x26,0x6E,0x2B,0xE9,0xA2,0xB4,0x4F,0x6D,0x88,0xE5,0x2F,0xDA,0x35,0x9A,0x9F,
  0xD9,0x6F,0xD8,0xEB,0x28,0x96,0x66,0x27,0x0C,0x3B,0xA7,0xF6,0xBD,0x99,0xC5,0xD8,0x36,0xC9,0xB3,0xEC,0x81,0x52,0x29,0xD9,
  0xAA,0xAA,0x96,0xBF,0x1B,0x80,0x15,0xB2,0x26,0x83,0xFB,0xE7,0x59,0x50,0xA3,0xE1,0x61,0xE0,0x29,0x61,0xCA,0xFC,0xB0,0x09,
  0x33,0x70,0x20,0x8B,0x27,0x1A,0x72,0x3D,0x6C,0xC2,0x1A,0xA0,0xCD,0xDF,0x62,0xC8,0x75,0x59,0xBC,0xBD,0x90,0xE7,0x5B,0x66,
  0x74,0xE9,0x5B,0x52,0x0A,0x8A,0xF4,0x64,0x8C,0x43,0x08,0x2F,0x67,0xE6,0x85,0xE9,0xC6,0x52,0xD7,0x89,0x21,0x3E,0x63,0xB5,
  0x01,0x31,0x3E,0x75,0x87,0x0E,0x6A,0xBA,0xCA,0x08,0xE5,0x7F,0xE2,0xAA,0x3A,0xB7,0x4C,0x1A,0x75,0xD4,0xD9,0x7C,0x05,0x12,
  0x4D,0x52,0xD4,0x19,0xD8,0x49,0x96,0x4B,0xB0,0xB1,0xC1,0xAC,0x18,0x09,0x50,0x83,0x50,0xF0,0xF3,0x0C,0x8D,0x2C,0x2A,0x39,
  0x75,0xF4,0xB2,0x36,0xB3,0x20,0xBB,0x4E,0x5D,0xF6,0x03,0x3C,0x27,0x08,0x42,0x47,0x86,0xD4,0x9D,0x88,0xD9,0x21,0xF3,0x81,
  0x0A,0x4A,0xA8,0xDC,0x1A,0x42,0x99,0x51,0x5E,0x82,0xC8,0x73,0x53,0x25,0x0A,0x7F,0x86,0x4C,0x3E,0x53,0x6E,0xD8,0xA1,0x79,
  0xA1,0x64,0xE8,0x05,0x59,0xC5,0x22,0xAD,0x6C,0x55,0xD5,0x4D,0x2B,0x59,0x09,0x57,0x9E,0x2F,0x0C,0x2F,0x5D,0x49,0xC7,0xC7,
  0x54,0xA2,0x9B,0x98,0x1E,0xE7,0x42,0x15,0x5C,0x68,0xF0,0xAD,0x66,0xF4,0x81,0x63,0x13,0xDB,0xB3,0x8D,0x93,0xC6,0x96,0xC4,
  0xBF,0xBD,0x01,0x64,0x57,0xE6,0x15,0x30,0x38,0x27,0x1C,0x25,0xCA,0x67,0x32,0x24,0x53,0xA6,0x70,0xF8,0xE3,0x6F,0xA0,0x23,
  0x18,0xB0,0xF6,0xD1,0xE3,0xA7,0x1F,0xA3,0x75,0x61,0xB2,0xD6,0xE1,0x93,0x2F,0x7F,0xFD,0x50,0x3A,0xBC,0xFE,0x22,0x1B,0x40,
  0x89,0xE1,0xB3,0x36,0xAA,0xF6,0xA8,0xBD,0x9D,0x11,0x0B,0xE8,0x03,0x3B,0xC9,0x5A,0x45,0x6F,0x00,0x49,0xCC,0x8C,0x65,0x6C,
  0x28,0x2B,0xE0,0xC9,0x45,0xCC,0xA8,0x9C,0x81,0x46,0xCC,0xA1,0x62,0xDF,0xD2,0x7A,0x9B,0x44,0xB2,0xEC,0x07,0x07,0x0A,0x23,
  0xF2,0x59,0x50,0x96,0x8B,0x49,0x9F,0x5A,0x97,0xE5,0xC5,0xE6,0x5C,0xA1,0xBB,0x96,0xE3,0x7A,0x8A,0x5D,0x86,0x58,0x6E,0x2B,
  0xC2,0x3B,0x6D,0xD7,0xF6,0xD5,0x92,0x5E,0xD6,0x75,0x58,0xE6,0x36,0x6A,0x84,0x0B,0x17,0xC1,0x4A,0xC6,0x78,0xBA,0x73,0x96,
  0xDA,0x2A,0xC5,0xD1,0x5C,0x32,0xA1,0x89,0x74,0xB8,0x0F,0x16,0x40,0x52,0x57,0xB4,0xC8,0xEA,0x0D,0xB7,0x09,0xCC,0x07,0x1C,
  0x61,0xCB,0xD8,0xDF,0xD5,0xF5,0x83,0x54,0xC0,0xEB,0xA9,0x6E,0xA8,0x75,0x25,0x6C,0x19,0x5C,0x0F,0xAA,0x96,0x6E,0x55,0xF6,
  0x48,0x0F,0xF8,0xCB,0x27,0x99,0x99,0x33,0xDA,0x3F,0xA6,0x2F,0x6D,0x3F,0xA3,0x88,0x7C,0x4B,0x15,0x5D,0x7D,0x50,0x61,0xF2,
  0xC6,0x27,0x73,0x7A,0x58,0x9D,0xC3,0xC8,0xD1,0x90,0x96,0x80,0x65,0xE2,0x12,0xE6,0x53,0x8D,0x6F,0x09,0x3A,0x5C,0xD6,0xA7,
  0x38,0x81,0x1C,0x12,0x9A,0x26,0xC8,0x41,0xA9,0x6C,0x33,0x39,0x19,0x3B,0x69,0x97,0x31,0x33,0x35,0x90,0x3D,0xD0,0x81,0x22,
  0x1D,0xA1,0xEC,0x31,0xF7,0x96,0x05,0xD0,0x96,0xC1,0x4D,0x88,0xCE,0x47,0xCF,0x5F,0x48,0x43,0xCA,0x61,0xF9,0x77,0xB9,0xCC,
  0x7F,0xE5,0x62,0x0F,0xC2,0x70,0xD6,0xEE,0x41,0x68,0x84,0x4C,0xC4,0x2B,0x30,0x72,0xE4,0x62,0x98,0xB9,0xD2,0x0E,0x9F,0xC7,
  0xD9,0x21,0x1E,0xF0,0xD1,0x20,0x0B,0x09,0xB6,0x24,0x68,0x9C,0x5D,0x46,0x41,0xC9,0x60,0x61,0x8D,0x3A,0xC3,0x0A,0xB4,0x96,
  0xD9,0x41,0xC5,0x1D,0xC6,0x2B,0x56,0xC5,0x5A,0x1E,0x65,0x23,0x1D,0xBE,0x2C,0x8B,0x47,0x9F,0x3B,0x50,0xCF,0xF5,0x20,0x19,
  0x52,0x38,0xBC,0x0F,0xA9,0xE6,0xAF,0x54,0x12,0x1E,0x45,0x62,0xA4,0x59,0xA9,0x1E,0xC8,0x1F,0x1D,0x5F,0x7F,0xFF,0xA5,0x5C,
  0x67,0x1D,0xAD,0xCA,0x6E,0x79,0xF7,0x40,0x7E,0xF6,0xD1,0x93,0xEB,0xBF,0xFA,0x18,0x27,0x07,0xA5,0xDC,0x44,0x4F,0x14,0x0B,
  0x60,0x56,0x06,0x96,0x78,0x47,0xE5,0xA9,0x02,0x5E,0xB3,0x52,0x23,0x78,0x69,0xE9,0x29,0xE9,0x36,0x38,0x9E,0xB4,0xF0,0x0A,
  0x54,0x0B,0x81,0x69,0xA4,0x5B,0xC9,0x4A,0x97,0xB5,0xB2,0xFD,0x8C,0x16,0x58,0x1B,0x78,0xA3,0x70,0xB6,0x97,0xB8,0xD8,0xB2,
  0x00,0x6D,0x2E,0x4E,0x63,0x92,0x39,0x0B,0x2A,0x99,0x6D,0x3C,0x8C,0x8E,0x18,0x5D,0xCF,0xF3,0x35,0x4B,0x01,0x3B,0xCB,0xF2,
  0xC5,0xA4,0xBC,0xB2,0x4C,0x9A,0x95,0x4A,0x79,0x3F,0xA7,0x29,0xE8,0xA4,0x13,0x48,0x19,0x89,0x0B,0xAD,0x44,0x7D,0xD6,0x51,
  0x41,0xBB,0x9B,0xB0,0xBD,0x55,0xD3,0xBD,0x09,0xFB,0x22,0x42,0xBB,0x35,0xF6,0xA5,0xC3,0xED,0xCB,0x4A,0x38,0x89,0xC8,0xD1,
  0x10,0xE6,0x0E,0x41,0xF9,0xC1,0xA2,0x15,0x8E,0xFD,0xFB,0xF7,0xEF,0xF0,0x6F,0x72,0x07,0x07,0xB2,0xD4,0x0B,0x41,0x16,0x8A,
  0x09,0x32,0x99,0xC0,0xD4,0x7C,0x88,0xBA,0xDD,0x5A,0x0B,0xCA,0x17,0xBE,0xF9,0x0C,0x79,0x98,0xF4,0xE6,0xF3,0x9B,0xAB,0xBF,
  0x73,0x25,0xEA,0x86,0xE2,0xD5,0x95,0xD4,0xC6,0x32,0x13,0xFB,0xE6,0x73,0x9A,0x63,0xA1,0xC2,0xF4,0xB3,0x4B,0x9A,0x93,0xB7,
  0xB9,0x84,0x0F,0xD8,0x10,0xD5,0xD3,0x5C,0xE4,0xF6,0x89,0xFD,0x45,0x04,0x5D,0x46,0xDA,0x53,0xEE,0x60,0x22,0xB9,0xB9,0xED,
  0x72,0x79,0xBB,0xA7,0xBE,0x7A,0xD5,0x3E,0x13,0x62,0xEA,0x07,0x17,0xC6,0x11,0x22,0x6B,0x00,0xB9,0x20,0x7F,0x45,0x52,0xC0,
  0x32,0x0D,0xB5,0xB3,0x60,0xCE,0x94,0x33,0x27,0x19,0x6A,0xBB,0x67,0x77,0x0C,0x63,0xAA,0x52,0x1A,0x82,0x6F,0x03,0x4B,0xB1,
  0x59,0x9E,0x9F,0x74,0x52,0xD3,0x1F,0x06,0x48,0x57,0x5D,0xA3,0xC5,0x38,0x66,0x75,0x7B,0x64,0x06,0x5F,0xBD,0x4A,0x5B,0xB0,
  0x02,0x99,0x16,0x1D,0x63,0xA6,0x09,0xE1,0xE4,0xA4,0xF0,0x50,0x13,0x3B,0x90,0x99,0x44,0xF6,0xA7,0x60,0xA3,0xEB,0xFB,0x4E,
  0xF8,0xE4,0xF4,0xE9,0x89,0xD1,0xE1,0x01,0x25,0x27,0xEF,0x3C,0x5B,0x36,0xB8,0x37,0x03,0x51,0x25,0x45,0x50,0xF8,0xEA,0x95,
  0xAE,0x36,0xF7,0xC8,0xFE,0xC2,0xBD,0xD4,0x89,0x30,0xC5,0x55,0x0F,0xE4,0x01,0x49,0xD1,0x9C,0x8A,0x95,0x74,0x4D,0xDB,0xBA,
  0x37,0x73,0xE7,0x48,0x5E,0xC5,0xF7,0x74,0xCE,0xF3,0xD9,0xF3,0x24,0xC4,0x92,0xC1,0x36,0x99,0xE1,0x10,0x99,0x38,0xBB,0x20,
  0xE5,0xF7,0xA2,0xF5,0xCA,0x76,0xA9,0x52,0x68,0x1D,0xF6,0xBF,0xFC,0x0D,0xD2,0xFB,0xEB,0xDF,0x4A,0xBD,0xEB,0xDF,0xBA,0x92,
  0x7D,0x73,0xF5,0x6B,0x78,0x40,0xD4,0xB3,0xC6,0x1C,0x16,0xD9,0x3C,0x12,0x09,0x51,0xDA,0x5C,0x12,0x89,0xF3,0x7B,0x33,0x7E,
  0x58,0x1E,0xDE,0x13,0xF1,0xBA,0xE2,0xFF,0xFE,0x1E,0x07,0x7F,0xFD,0x1A,0x27,0x9F,0x8C,0xF5,0x82,0xC0,0x9E,0x53,0x3F,0xCA,
  0x64,0x7F,0xEF,0xA6,0xDD,0x08,0x19,0x58,0x6F,0xD2,0x36,0x7B,0xCE,0x5C,0x1A,0x46,0xE7,0x02,0x21,0xAF,0x3B,0x2E,0xE3,0x7B,
  0x06,0x69,0xFA,0x95,0xCF,0xD6,0x84,0x53,0xE8,0x66,0xBC,0xC0,0x2A,0x8A,0x70,0xFD,0x9B,0xAB,0xBF,0x71,0x93,0x09,0x14,0xD2,
  0x44,0x0C,0x4B,0x1C,0xDE,0xBC,0xFE,0x39,0xCD,0xF9,0x09,0x93,0xD7,0x64,0xC2,0x30,0x64,0xA3,0x0C,0x86,0x35,0xBE,0xB9,0xFA,
  0x3C,0x5D,0x6A,0xF6,0x02,0x22,0x07,0x0B,0xBF,0xFC,0xCD,0xCD,0xD5,0x3F,0x59,0xE7,0xCC,0x55,0x52,0x81,0x73,0x89,0x26,0x85,
  0x4D,0x47,0xFF,0x8A,0xBC,0x26,0xC7,0x20,0x41,0xB3,0x98,0xA4,0x77,0x40,0x83,0xDF,0xDB,0x92,0x28,0x60,0xE7,0x12,0x17,0x4B,
  0x41,0x57,0x6A,0x23,0x45,0xD1,0x90,0x9C,0x9C,0xB1,0x80,0x0E,0xDE,0xA6,0x1D,0x9F,0x21,0xD0,0x86,0xC0,0x9E,0x3E,0xC1,0xE7,
  0xFD,0xFB,0x5C,0xA6,0x20,0x6D,0xA7,0x68,0xAA,0x49,0x0E,0xA3,0xCE,0x33,0xF2,0x96,0x4B,0x72,0x28,0x70,0x63,0x49,0x8E,0x9A,
  0x15,0x49,0xCE,0x4F,0xFA,0x97,0xB4,0x66,0x25,0xD2,0x15,0x50,0x35,0x10,0x67,0xF1,0xD0,0xF2,0x0E,0xFB,0xBC,0x7F,0xFF,0x04,
  0xFF,0x4B,0x88,0x32,0x04,0x51,0x49,0x24,0x7C,0x7B,0xFC,0x9B,0xD4,0x87,0x90,0x93,0xAD,0x8D,0x82,0x69,0x3F,0xCB,0x81,0x30,
  0x10,0x9F,0xA8,0x0C,0x87,0x91,0x62,0x6D,0x88,0x1D,0x89,0xA4,0x2D,0x1B,0xAF,0x2F,0xE8,0x47,0xAC,0x7D,0xE8,0x20,0x84,0x8D,
  0x39,0xF1,0x27,0xAF,0x5E,0x9D,0x24,0x4A,0xDC,0xAC,0x50,0x83,0x3E,0x6A,0xBA,0xFE,0xEA,0xD5,0x9D,0xD3,0xC5,0x0E,0x24,0xF2,
  0x1D,0xC2,0xB2,0xC4,0x23,0x83,0x46,0x48,0xD1,0x59,0x19,0x24,0x34,0xE2,0x11,0x89,0x76,0x0F,0x6F,0x02,0x2A,0x8C,0x30,0x1A,
  0x6A,0x19,0x15,0x75,0x46,0xC3,0x1D,0xDB,0xA8,0x38,0x1F,0x2C,0xA5,0x5F,0xD9,0x15,0x83,0x6C,0x65,0x82,0x45,0x1B,0x66,0x27,
  0x52,0xE2,0x11,0x65,0x8E,0x27,0x3C,0xE2,0x00,0x50,0xA7,0xD9,0x41,0xFE,0x04,0x60,0x4E,0x23,0x34,0x06,0xF3,0xF9,0x9C,0x80,
  0x59,0x86,0xAE,0x09,0xF8,0x8C,0x24,0xD0,0xBE,0x30,0x6E,0x3C,0x1D,0x5D,0x85,0x3C,0x29,0xB1,0x4D,0x2E,0x43,0xB5,0x08,0x6A,
  0x92,0xC3,0xB5,0x43,0xCD,0xCA,0x26,0x70,0xDD,0x21,0xF2,0x55,0x6D,0x92,0xD0,0x79,0xC4,0x38,0x90,0xE4,0x7B,0x47,0xE5,0x81,
  0x61,0xE0,0x2D,0xA0,0x7E,0xA0,0x4C,0xB6,0xE9,0x57,0x4D,0xFD,0x61,0x0D,0x91,0xE8,0x64,0x1B,0x13,0xD4,0x8C,0x8B,0x9C,0xE7,
  0x93,0x07,0x26,0x4E,0xCC,0x35,0x8B,0x68,0xC5,0xB1,0x0C,0x68,0x11,0xCB,0xD1,0x55,0x4D,0xA0,0xA2,0xB3,0x3A,0x52,0x67,0x18,
  0xCB,0x98,0x49,0x79,0xB5,0x48,0xCB,0x5D,0x4E,0x0C,0x15,0x72,0x85,0x22,0xB1,0x4B,0x7A,0x6E,0xA4,0x38,0xBD,0xF3,0xC4,0x90,
  0x23,0x2C,0x3A,0x39,0x00,0x87,0x79,0x39,0x8A,0xFD,0x39,0x42,0xCC,0x94,0xE4,0x40,0x66,0x05,0x39,0x58,0x51,0x56,0x77,0x93,
  0x35,0x18,0xC3,0x74,0x28,0xBD,0xED,0x4C,0x83,0x18,0x72,0xDB,0x5C,0x85,0x68,0x1B,0x10,0x1C,0xA2,0x32,0x57,0xA8,0xA0,0x04,
  0x00,0x32,0x2E,0xAB,0xEA,0x0C,0x76,0x8B,0x63,0x87,0x35,0x36,0x8E,0x10,0x3A,0x74,0xF1,0x0C,0x45,0x51,0x35,0x2F,0x30,0xD2,
  0x02,0x00,0x48,0xC6,0xA8,0xAA,0xF5,0xDD,0x45,0x7D,0x40,0xF4,0x91,0xDD,0xA3,0x93,0xEF,0x1B,0xE7,0x5F,0xFF,0x22,0xFC,0x1E,
  0x3D,0x5C,0x99,0xA7,0x57,0x15,0xF0,0x2D,0xE0,0xC1,0x5C,0x42,0x6A,0x7E,0x54,0x1E,0xE3,0x4F,0x50,0xE6,0xEA,0xC6,0x8B,0xAC,
  0x8D,0x77,0x57,0xB4,0x36,0x0A,0x2D,0xE1,0xDC,0x10,0x03,0xC0,0xFB,0xFF,0xC8,0xC2,0x89,0x5C,0xFD,0x07,0xF3,0xE1,0xB0,0xA3,
  0xA9,0x97,0x3F,0x22,0x37,0x57,0x97,0xBB,0xF8,0x4B,0x12,0xE9,0xF9,0xA1,0x04,0xAF,0x46,0x6E,0x46,0xAC,0xC0,0x64,0x55,0x9E,
  0x6F,0xBC,0x61,0xC7,0x2B,0x11,0x71,0x7D,0x18,0xF5,0x4A,0xF7,0x66,0xF1,0xFC,0xAB,0xDD,0x98,0xEC,0x6D,0xB8,0x31,0xA1,0x5B,
  0x0E,0x76,0x49,0x65,0x73,0xA0,0xEB,0xAE,0x4F,0xE8,0xEA,0x04,0xE6,0x8A,0xC6,0x33,0x37,0x28,0x27,0x37,0xAF,0x7F,0x7A,0x2C,
  0x9D,0xDE,0x5C,0xFD,0x42,0xCA,0x95,0x62,0xD7,0xDE,0x01,0xDA,0x71,0x4A,0xF3,0x9A,0xAB,0xBE,0xFC,0x3B,0x0E,0x3A,0x47,0x26,
  0x3E,0xE9,0xD6,0xA9,0x83,0xBF,0x73,0x89,0x43,0xFA,0xE4,0xF7,0xFE,0xF8,0x25,0xE6,0x93,0x0D,0xA0,0xE8,0x21,0xA4,0xC8,0x81,
  0xF5,0x85,0x73,0x36,0x98,0x71,0xF8,0xD4,0x81,0x95,0xDB,0x09,0x14,0xF6,0x5C,0x86,0xF9,0x54,0x26,0x91,0x89,0x05,0x01,0xEF,
  0xB4,0x90,0x6C,0x48,0xBF,0x08,0x71,0x13,0xB8,0x08,0x07,0x8C,0x52,0x3B,0x3C,0x3B,0x48,0x3E,0x28,0x16,0xAD,0xCB,0xC7,0x47,
  0x27,0x8F,0x65,0x81,0xAA,0x88,0xA5,0x49,0x51,0xCC,0x5A,0x58,0x21,0x3B,0x86,0xC8,0xDB,0xF7,0xEF,0xE3,0x9F,0x76,0xF8,0xA0,
  0xA6,0x17,0x2D,0xB8,0x0A,0xB9,0x92,0x68,0x26,0x70,0xD8,0xBC,0x66,0x1D,0x52,0xA4,0x13,0x82,0xFD,0xAC,0x65,0x51,0xCB,0x9A,
  0x17,0x16,0x41,0x90,0x1D,0x1F,0xC8,0x36,0x8F,0x72,0xD6,0x5C,0x7D,0x63,0x29,0x0A,0x4C,0xAC,0xC8,0xD6,0x77,0x5B,0x1E,0xB2,
  0xF9,0x49,0xC9,0x0B,0x50,0xB4,0xEA,0xBB,0xF4,0x5B,0xD7,0x55,0x8D,0x0A,0xB8,0x73,0x92,0xD6,0xC4,0xB2,0x11,0xE1,0x76,0xEB,
  0x7C,0xBE,0x60,0x52,0x51,0x66,0x5C,0x92,0x59,0xBC,0x2B,0x31,0x16,0x6C,0x73,0x4E,0x35,0xB9,0xCB,0x5A,0x23,0x95,0xB7,0x5E,
  0xBC,0xB2,0x93,0xB7,0xE0,0x7C,0x92,0xB3,0x5F,0x79,0x11,0x70,0x48,0x61,0xF0,0x50,0x9A,0x5C,0xFF,0x34,0x40,0xBE,0x7A,0xF5,
  0x0F,0xB1,0x74,0xFD,0x3B,0xA6,0x0F,0x3F,0x90,0xA6,0xCE,0x10,0x51,0xB2,0x2B,0xC5,0xEE,0xCD,0xEB,0xFF,0x89,0x73,0x62,0xC3,
  0x0E,0x2E,0x6F,0x19,0xFB,0x8D,0x75,0x36,0x88,0x88,0x47,0x5C,0x92,0x88,0xB4,0x93,0x9E,0x4B,0x0C,0x07,0x80,0x57,0xD6,0x21,
  0x0A,0xFD,0xC8,0x13,0x82,0xC8,0x89,0x20,0xEB,0x31,0xEE,0x07,0x99,0xDD,0x8D,0xED,0xC4,0x8F,0x23,0x53,0x20,0x8F,0xDB,0x2E,
  0xD2,0x73,0x4B,0x51,0xEE,0x0D,0xB5,0x6C,0xCB,0x4A,0xBD,0xB0,0x0A,0xB7,0x2B,0xAD,0x50,0xC1,0x4A,0xB6,0xF4,0x98,0x52,0x63,
  0xEF,0x2F,0x33,0x55,0x5B,0x50,0xE3,0x64,0xAA,0xB6,0xA1,0x33,0xC4,0xFD,0x1C,0xDC,0x00,0x82,0x1E,0x9A,0xA7,0x2E,0x4A,0x2F,
  0x96,0x91,0xF1,0xE2,0x44,0xA1,0x67,0xA9,0xAB,0xDB,0x3D,0x8F,0xED,0xF6,0x42,0x96,0x3C,0x0B,0x39,0xFE,0xBC,0x70,0xD6,0x5E,
  0x08,0x14,0xBA,0x2A,0xD4,0x75,0xAE,0x1E,0x64,0xF0,0xE2,0xB5,0x9A,0xC2,0x10,0x72,0x8B,0xCE,0x77,0x2C,0x5C,0x13,0xF3,0x8A,
  0x06,0xEF,0x6A,0xBC,0x0D,0x63,0x98,0xC7,0x66,0xAD,0xC7,0x14,0x31,0x44,0x62,0x67,0x13,0x72,0x08,0xD0,0xA7,0xB6,0x75,0xA6,
  0x05,0xF8,0x0E,0xA0,0x61,0x01,0x6F,0x73,0x1F,0xB5,0x51,0x7F,0x78,0x34,0xCC,0x64,0x8B,0xBC,0x66,0x46,0x12,0xCE,0xFF,0xBF,
  0x4E,0x21,0xA3,0xE7,0x32,0xEC,0x8B,0x44,0xE6,0x7A,0x55,0xDD,0xA5,0x6D,0x49,0x18,0x1D,0x10,0x39,0xA7,0xEA,0xEC,0x3A,0x97,
  0xC1,0x5E,0xB5,0x6C,0x70,0x19,0x8D,0x04,0x2D,0xE9,0x74,0x36,0x0F,0x4E,0xDF,0x01,0xC9,0x79,0x45,0x95,0x78,0x5A,0x93,0x53,
  0x9C,0xD4,0x63,0x25,0x79,0x4E,0x5E,0x41,0x8A,0x4A,0x70,0x87,0xA5,0xFF,0x07,0xE7,0xCB,0xB7,0xEE,0xAD,0x17,0x88,0xE7,0x11,
  0xBF,0x07,0x08,0x1B,0x60,0xB7,0xEB,0x52,0x82,0x29,0x00,0xA6,0x14,0x2C,0xA7,0x4E,0xA4,0x2D,0x3F,0x97,0xA2,0x9B,0xAB,0x5F,
  0x99,0x58,0x74,0xFD,0x0B,0x9F,0xA9,0xE7,0x17,0x58,0x8C,0x94,0xE2,0x0B,0x4D,0xE2,0x2E,0xAC,0x87,0x71,0x97,0x99,0x27,0x41,
  0x00,0xCB,0x9B,0xB9,0x40,0xC5,0x69,0x9C,0x83,0x9A,0x0A,0x09,0x12,0x0E,0x0E,0xEE,0x80,0x1D,0x5B,0xAE,0xE0,0x02,0x81,0x3D,
  0x50,0xA2,0x76,0xF5,0xEC,0x80,0xFE,0x29,0xCA,0xDC,0x16,0xA4,0xD8,0xB3,0x98,0x8A,0x00,0x0B,0x42,0x23,0x90,0x28,0x9C,0xE8,
  0xC9,0x97,0xBF,0x7E,0xC9,0x8A,0x09,0x48,0xD9,0x07,0xFD,0xEB,0xDF,0x51,0x8E,0x8D,0xF4,0x0D,0x20,0xD8,0x6A,0x59,0x14,0x33,
  0x59,0x0E,0x65,0x73,0xE4,0xC9,0xD3,0x7E,0xE3,0xCE,0x1D,0x40,0xA3,0x0C,0x9E,0xC2,0x61,0x2A,0xA4,0xDE,0x31,0x10,0x19,0x13,
  0x11,0x2D,0x5D,0xC4,0xC0,0x43,0x8A,0xD0,0xC8,0xF3,0xB2,0x18,0x0D,0x31,0x8B,0x63,0x10,0x09,0xC3,0x2E,0x02,0x41,0xD5,0x30,
  0x14,0x1E,0x2C,0xE1,0x8F,0x4B,0x96,0x6A,0x48,0x02,0xAC,0x42,0x2B,0x0E,0x68,0x41,0xD4,0xAB,0xF3,0x04,0x54,0xC6,0xDC,0x6C,
  0xC1,0x44,0xCC,0xCD,0x89,0x04,0xFA,0x82,0x41,0xAE,0xBC,0x94,0xA9,0xA6,0x64,0xA3,0x7C,0x9E,0xBE,0x2C,0x6A,0xD2,0x1A,0x8A,
  0x27,0xC3,0x68,0xE1,0x87,0x22,0x1E,0x57,0xE1,0xF2,0x1F,0x6A,0x3B,0x8C,0x78,0xD0,0x9A,0x38,0xA1,0x7B,0xB3,0xCC,0x60,0xB4,
  0x5D,0x43,0x7E,0xAD,0xCE,0xFB,0xD2,0x52,0xF7,0x9E,0xAE,0xBE,0xB7,0xA7,0xCF,0x87,0xE8,0x8F,0xE8,0x23,0x3A,0x9F,0x67,0x2A,
  0x04,0x17,0x11,0xD5,0xBE,0x9F,0xF7,0xD9,0xF3,0x19,0x58,0xF2,0x3F,0x1B,0xC2,0x8C,0xF1,0xBF,0x61,0x95,0x26,0x54,0xDE,0xE8,
  0x5E,0xB0,0x52,0x37,0x2F,0x7B,0xBC,0xF9,0x9C,0xB2,0xC7,0x9F,0x5B,0xB2,0xD6,0x47,0x62,0x37,0x1E,0xA9,0x34,0xF6,0xC9,0xC3,
  0xA7,0x94,0x8F,0x5E,0x7D,0xEE,0xF7,0x64,0xD4,0x3C,0xE1,0xCD,0x46,0x90,0x01,0xCA,0x41,0x59,0x95,0xFC,0xCD,0x67,0x94,0x7F,
  0xFB,0x78,0xA0,0x1F,0x00,0x86,0x2B,0x0D,0xC8,0x2D,0x48,0x3E,0x25,0xA7,0x34,0x1D,0x16,0x5E,0x54,0xDA,0x65,0xFC,0xB0,0xDA,
  0x67,0x7E,0x8A,0xCC,0x0B,0x2F,0x3E,0x4F,0x95,0x33,0x19,0x3D,0x86,0x44,0x3D,0x9E,0x04,0x66,0x29,0x23,0x4E,0x04,0x9C,0x86,
  0xB2,0x6B,0xD2,0xBA,0xFC,0x99,0x06,0xA1,0x42,0xD5,0x1F,0x21,0x1E,0x6A,0x3A,0x57,0x3F,0xF2,0x25,0x5E,0xBA,0xE1,0x05,0x1E,
  0x00,0x15,0xD7,0x96,0x69,0xE5,0x09,0xD7,0x97,0xD8,0xD6,0x36,0x0F,0x08,0xD3,0xDA,0x10,0x04,0xA2,0x24,0x33,0x36,0x3C,0x62,
  0x41,0xBC,0x34,0x7D,0xF3,0x03,0xCE,0x87,0xB8,0xDC,0x25,0xC5,0x90,0x99,0x26,0x88,0x50,0x31,0x53,0x36,0xA2,0xE1,0x0A,0x94,
  0x45,0x93,0x92,0x56,0xA2,0x3A,0x5C,0xEE,0xEB,0x72,0x36,0xC8,0x94,0x33,0x18,0x3C,0x36,0xCE,0x30,0xB8,0xB7,0x63,0x70,0x73,
  0x18,0xDC,0xB7,0x61,0x60,0x0C,0x61,0x48,0x84,0xE6,0x32,0xC0,0xDE,0x97,0xBF,0x19,0x4B,0x8F,0x5F,0x3C,0xAF,0x55,0x39,0xCE,
  0xC8,0x9C,0x1C,0x10,0xC7,0xE5,0x44,0x5F,0x19,0x6D,0x54,0xA4,0xC6,0x8F,0xD0,0x60,0xFB,0xFA,0xBF,0x88,0x09,0x59,0x85,0xCE,
  0x1F,0xDC,0xE2,0x70,0x26,0xE8,0x41,0xAC,0xE0,0xF7,0xC5,0x39,0x12,0x35,0x3F,0x44,0xE1,0x03,0xFD,0x3F,0x64,0xA7,0x85,0x62,
  0x39,0x55,0xBD,0x8B,0xCC,0xA8,0xD1,0x4E,0xA8,0x83,0xF6,0xB5,0x58,0x9A,0x1D,0xA9,0x9D,0x65,0x12,0x38,0x4C,0x7A,0xF2,0xBD,
  0x74,0x67,0xAC,0x2A,0x02,0x01,0x1B,0x4B,0xFD,0xEB,0x5F,0x32,0x84,0x24,0xE8,0xB4,0x50,0xE4,0xD5,0x1C,0x07,0xF7,0x21,0x69,
  0x8D,0x8C,0x77,0xD2,0x03,0xC9,0xB4,0x97,0x6A,0x65,0xBC,0x1B,0xEF,0x3E,0xD3,0x5E,0x94,0xCC,0xD0,0xA9,0xF8,0xBD,0x31,0xD9,
  0xD9,0x6C,0xF7,0x8B,0xD0,0x2A,0xCA,0xAA,0x9C,0x94,0xEE,0x07,0x93,0x5C,0x0D,0x8D,0x94,0x70,0x11,0x08,0x33,0x6F,0x00,0xA7,
  0x4C,0x51,0x40,0xD6,0x43,0xB1,0xBE,0x4A,0xDA,0x97,0x89,0x91,0x53,0x6D,0x1E,0xA3,0x76,0x47,0x2F,0x8B,0x98,0xA1,0x16,0xCF,
  0xB3,0x56,0xEE,0x19,0x0E,0xB3,0x67,0xAE,0x65,0x2A,0x9F,0x3F,0xB2,0x90,0xB9,0x49,0x8A,0x5C,0x1C,0x53,0x21,0x4A,0x68,0xB0,
  0xCA,0xA6,0x2C,0xC4,0x2B,0x3F,0x4A,0x1C,0x40,0x11,0xC4,0x1A,0x44,0xE3,0x21,0xE9,0xCA,0x18,0x7F,0x39,0x39,0x3C,0xA0,0xE2,
  0x7C,0x1D,0x09,0x95,0x4A,0x1D,0xB6,0xDB,0xED,0xB6,0x0C,0x9D,0xBB,0x24,0x88,0xC3,0xCF,0x2C,0xC8,0x2F,0xD9,0x9A,0xA4,0x10,
  0xC5,0x40,0xD2,0xAC,0xC4,0x66,0x90,0x99,0xD5,0x58,0xC5,0x55,0x48,0x4F,0x46,0xB3,0x21,0x10,0xC0,0x11,0x9F,0xAD,0x54,0x7B,
  0x16,0xCF,0xAF,0x66,0x8B,0x12,0x4E,0xC7,0xF0,0x9D,0x0B,0xE9,0xA5,0xEB,0xC7,0xFB,0x0F,0xC3,0xD0,0xBC,0x54,0x58,0x69,0x46,
  0x59,0xAD,0xEB,0x10,0xB3,0x10,0xB8,0x95,0x4D,0x9A,0xF5,0x68,0xDC,0xED,0x3A,0xA1,0xA2,0xF2,0xA7,0x23,0x11,0xDD,0x6F,0xE4,
  0x1F,0x48,0x74,0x44,0x45,0x04,0xEF,0x24,0x8C,0xCA,0x1E,0x52,0xFD,0xA2,0xE1,0x82,0x29,0x2F,0xE2,0x10,0x7F,0x3D,0xA0,0xA8,
  0x65,0xFC,0x1D,0xC1,0x0B,0x84,0xA8,0xB1,0xB2,0xAB,0xC9,0x3A,0x45,0xE7,0x75,0xEC,0x91,0xCA,0xDF,0x9D,0x72,0x84,0x70,0x16,
  0x95,0x4F,0x0D,0x6F,0x21,0xF6,0xD4,0x33,0x76,0xE8,0xEC,0x49,0x41,0xBA,0x1A,0xDD,0x8B,0xF5,0x55,0xB6,0x1E,0x83,0x2F,0xF1,
  0x10,0x22,0x3C,0x44,0xD8,0xAA,0xA8,0x99,0x22,0x5C,0x51,0xFE,0xB6,0x2F,0xCF,0xC5,0x59,0xA3,0xE2,0xBC,0x7C,0x0F,0x02,0xD3,
  0xA4,0x08,0xBB,0x0C,0xA7,0x73,0xCB,0xA5,0x30,0x3D,0x2B,0x12,0x55,0x26,0x56,0x49,0xE2,0x0C,0x4A,0x0A,0x68,0xAC,0x46,0xD5,
  0xC8,0x95,0x53,0x78,0x8D,0x43,0x84,0xDA,0x82,0x4B,0xD0,0x9A,0x6F,0x7F,0x1B,0xFA,0xA4,0x51,0xF8,0x45,0xA9,0x5D,0x7A,0x2D,
  0xCE,0xE8,0x6C,0xAC,0xCD,0xD7,0xC0,0x3A,0xE5,0xB6,0x24,0x0D,0x6B,0x01,0x2F,0x49,0xD1,0x70,0x01,0x9F,0xC4,0x56,0xEA,0x12,
  0xF8,0x85,0x12,0x98,0x1B,0x5F,0xAC,0x20,0x96,0x68,0x98,0x65,0xF6,0xDC,0xEB,0xE5,0x27,0x27,0x62,0xF4,0xE3,0xCE,0x77,0x11,
  0x13,0xA3,0xAD,0x90,0xAC,0x3C,0xF2,0x82,0x8E,0xD2,0x8E,0xCE,0xB4,0x59,0x7C,0x39,0x42,0x71,0x8F,0xF8,0xB9,0x0D,0xF6,0x20,
  0xB5,0xA2,0xB5,0xE9,0xA3,0x30,0x25,0xA9,0xB1,0xD0,0xFB,0x2D,0x10,0x8B,0xE7,0x58,0x44,0xC8,0x77,0xE8,0x9E,0x96,0x17,0x0B,
  0x8A,0x32,0xBD,0xCF,0x92,0xB1,0x88,0xA5,0x30,0xB8,0xE5,0xA6,0x67,0x59,0xFC,0xED,0x12,0x52,0x6E,0x9E,0x9C,0xF1,0xFF,0x8B,
  0x8E,0xFF,0x03,0xAF,0x20,0x21,0x8A,0xB3,0x43,0x00,0x00,
};

WebServer web(80);
static void webSendJson(String& o) {
  web.sendHeader("Cache-Control", "no-store");
  web.sendHeader("Access-Control-Allow-Origin", "*");
  web.send(200, "application/json", o);
}
static void webLive() { String o; buildLive(o); webSendJson(o); }
static void webTable() { String o; buildTable(o, web.arg("t") != "i"); webSendJson(o); }
static void webOk(const char* m) { web.sendHeader("Cache-Control", "no-store"); web.send(200, "text/plain", m); }
void webBegin() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(WIFI_SSID, WIFI_PASS, WIFI_CHANNEL);
  WiFi.setSleep(false);
  web.on("/", []() { web.sendHeader("Content-Encoding", "gzip"); web.send_P(200, "text/html; charset=utf-8", (const char*)WEB_GZ, sizeof WEB_GZ); });
  web.on("/api/live", webLive);
  web.on("/api/table", webTable);
  web.on("/api/map", []() {
    int n = web.arg("n").toInt();
#if MAP_SWITCH
    if (n >= 0 && n < 4) { activeMap = n; prefs.putInt("act", n); ecuSelectMap(n); }
#endif
    webOk("ok");
  });
  web.on("/api/read", []() {
    bool fuel = web.arg("t") != "i";
    if (fioSt == FIO_IDLE && tblSt != TB_READING && liveOk() && countDirty(fuel) == 0) { tableReadStart(fuel, curMapNo(), false); webOk("ok"); }
    else webOk("busy");
  });
  web.on("/api/dumpread", []() {
    if (tblSt != TB_READING && fioSt == FIO_IDLE && liveOk()) { tblStartRead(); webOk("ok"); } else webOk("busy");
  });
  web.on("/api/dump", []() {
    web.sendHeader("Content-Disposition", "attachment; filename=dump.bin");
    web.send_P(200, "application/octet-stream", (const char*)tblBuf, tblLen);
  });
  web.onNotFound([]() { web.sendHeader("Location", "/"); web.send(302, "text/plain", ""); });
  web.begin();
  DBG("[WIFI] %s  pass %s  ->  http://%s\n", WIFI_SSID, WIFI_PASS, WiFi.softAPIP().toString().c_str());
}
void webPoll() { web.handleClient(); }
#else
void webBegin() {}
void webPoll() {}
#endif

// #####################################################################
// BLUETOOTH (BLE) CHO ỨNG DỤNG iPhone "RPM FI"
//   Dịch vụ  A1C50001-7D3B-4E1A-9F2C-52504D46490A
//   TX  ...0002 (đồng hồ -> iPhone, NOTIFY): mỗi gói = 6 byte đầu + dữ liệu
//         [loại] [số thứ tự tin] [phần thứ i: 2 byte] [tổng số phần: 2 byte] + dữ liệu
//         loại 1 = LIVE (JSON như /api/live, 4 lần / giây) ; 2 = bảng XĂNG (JSON) ; 3 = bảng LỬA (JSON)
//         loại 4 = dữ liệu thô dump.bin
//   RX  ...0003 (iPhone -> đồng hồ, WRITE): [lệnh] [tham số]
//         1 n = đổi MAP n (0..3) ; 2 t = đọc lại bảng từ ECU (0 xăng, 1 lửa) ; 3 t = gửi bảng t cho iPhone
//         4 = đọc bảng thô (lệnh AB) ; 5 = gửi dump.bin cho iPhone
// #####################################################################
#if BLE_ENABLE
#define BLE_SVC_UUID "a1c50001-7d3b-4e1a-9f2c-52504d46490a"
#define BLE_TX_UUID  "a1c50002-7d3b-4e1a-9f2c-52504d46490a"
#define BLE_RX_UUID  "a1c50003-7d3b-4e1a-9f2c-52504d46490a"
BLEServer* bleSrv = nullptr;
BLECharacteristic* bleTx = nullptr;
volatile bool bleConn = false, bleFresh = false, bleAdvAgain = false;
volatile uint16_t bleConnId = 0;
volatile uint32_t bleDiscAt = 0;
volatile uint8_t bleCmdQ[8][2];
volatile int bleCmdHead = 0, bleCmdTail = 0;       // lệnh từ iPhone (luồng Bluetooth) -> loop()

enum { BM_LIVE = 1, BM_FUEL = 2, BM_IGN = 3, BM_DUMP = 4, BM_N = 5 };
struct BleMsg { std::string d; int idx = 0, cnt = 0, cs = 20; uint8_t seq = 0; bool on = false; };
BleMsg bleMsg[BM_N];

class BleSrvCb : public BLEServerCallbacks {
  void onConnect(BLEServer* s, esp_ble_gatts_cb_param_t* p) override { bleConnId = p->connect.conn_id; bleFresh = true; bleConn = true; }
  void onDisconnect(BLEServer* s) override { bleConn = false; bleDiscAt = millis(); bleAdvAgain = true; }
};
class BleRxCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    auto v = c->getValue();
    if (v.length() < 1) return;
    int h = bleCmdHead, nx = (h + 1) % 8;
    if (nx == bleCmdTail) return;                                      // hàng đợi đầy
    bleCmdQ[h][0] = (uint8_t)v[0]; bleCmdQ[h][1] = v.length() > 1 ? (uint8_t)v[1] : 0;
    bleCmdHead = nx;
  }
};
bool bleLinked() { return bleConn; }
static int bleChunk() {                                                // số byte dữ liệu mỗi gói theo MTU đã thoả thuận
  int mtu = bleSrv ? bleSrv->getPeerMTU(bleConnId) : 23;
  if (mtu < 23) mtu = 23;
  int c = mtu - 3 - 6;
  return c > 240 ? 240 : c;
}
static void bleQueue(int type, const uint8_t* p, size_t n) {
  BleMsg& m = bleMsg[type];
  m.d.assign((const char*)p, n);
  m.cs = bleChunk(); m.idx = 0;
  m.cnt = n ? (int)((n + m.cs - 1) / m.cs) : 1;
  m.seq++; m.on = true;
}
static void bleQueueStr(int type, const String& o) { bleQueue(type, (const uint8_t*)o.c_str(), o.length()); }
static void bleDo(uint8_t cmd, uint8_t arg) {
  switch (cmd) {
    case 1:                                                              // đổi MAP
#if MAP_SWITCH
      if (arg < 4) { activeMap = arg; prefs.putInt("act", arg); ecuSelectMap(arg); }
#endif
      break;
    case 2: {                                                            // đọc lại bảng từ ECU
      bool fuel = arg == 0;
      if (fioSt == FIO_IDLE && tblSt != TB_READING && liveOk() && countDirty(fuel) == 0) tableReadStart(fuel, curMapNo(), false);
      break;
    }
    case 3: { String o; buildTable(o, arg == 0); bleQueueStr(arg == 0 ? BM_FUEL : BM_IGN, o); break; }
    case 4: if (tblSt != TB_READING && fioSt == FIO_IDLE && liveOk()) tblStartRead(); break;
    case 5: bleQueue(BM_DUMP, tblBuf, tblLen); break;
  }
}
void bleBegin() {
  BLEDevice::init(BLE_NAME);
  BLEDevice::setMTU(247);
  bleSrv = BLEDevice::createServer();
  bleSrv->setCallbacks(new BleSrvCb());
  BLEService* svc = bleSrv->createService(BLE_SVC_UUID);
  bleTx = svc->createCharacteristic(BLE_TX_UUID, BLECharacteristic::PROPERTY_NOTIFY | BLECharacteristic::PROPERTY_READ);
  bleTx->addDescriptor(new BLE2902());
  BLECharacteristic* rxc = svc->createCharacteristic(BLE_RX_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rxc->setCallbacks(new BleRxCb());
  svc->start();
  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(BLE_SVC_UUID);
  adv->setScanResponse(true);
  adv->setMinPreferred(0x06);
  adv->setMinPreferred(0x12);
  BLEDevice::startAdvertising();
  DBG("[BLE] %s san sang\n", BLE_NAME);
}
void bleTick() {
  if (bleAdvAgain && millis() - bleDiscAt > 300) { bleAdvAgain = false; BLEDevice::startAdvertising(); }
  if (bleFresh) { bleFresh = false; for (auto& m : bleMsg) { m.on = false; m.d.clear(); } }
  while (bleCmdTail != bleCmdHead) {                                   // lệnh từ iPhone
    int t = bleCmdTail;
    uint8_t c = bleCmdQ[t][0], a = bleCmdQ[t][1];
    bleCmdTail = (t + 1) % 8;
    bleDo(c, a);
  }
  if (!bleConn || !bleTx) return;
  static uint32_t tLive = 0, tSend = 0;
  static int rr = 0;
  if (!bleMsg[BM_LIVE].on && millis() - tLive >= 250) { tLive = millis(); String o; buildLive(o); bleQueueStr(BM_LIVE, o); }
  if (millis() - tSend < BLE_CHUNK_MS) return;
  for (int k = 0; k < BM_N; k++) {                                     // lần lượt từng loại tin, mỗi lần 1 gói
    int t = (rr + k) % BM_N;
    BleMsg& m = bleMsg[t];
    if (!m.on) continue;
    static uint8_t pk[6 + 240];
    size_t off = (size_t)m.idx * m.cs, n = m.d.size() > off ? m.d.size() - off : 0;
    if (n > (size_t)m.cs) n = m.cs;
    pk[0] = t; pk[1] = m.seq; pk[2] = m.idx & 255; pk[3] = m.idx >> 8; pk[4] = m.cnt & 255; pk[5] = m.cnt >> 8;
    if (n) memcpy(pk + 6, m.d.data() + off, n);
    bleTx->setValue(pk, 6 + n);
    bleTx->notify();
    if (++m.idx >= m.cnt) { m.on = false; m.d.clear(); m.d.shrink_to_fit(); }
    rr = t + 1; tSend = millis();
    break;
  }
}
#else
bool bleLinked() { return false; }
void bleBegin() {}
void bleTick() {}
#endif
int phoneCount() {
#if WIFI_ENABLE
  return WiFi.softAPgetStationNum() + (bleLinked() ? 1 : 0);
#else
  return bleLinked() ? 1 : 0;
#endif
}

// #####################################################################
// SETUP / LOOP
// #####################################################################
void setup() {
  Serial.begin(115200);
  Serial2.setRxBufferSize(1024);
  Serial2.begin(ECU_BAUD, ECU_CONFIG, ECU_RX_PIN, ECU_TX_PIN);
#if USE_GPS
  gpsBegin();
#endif
#if AFR_SOURCE == 2
  analogSetPinAttenuation(AFR_ADC_PIN, ADC_11db);
#endif
  pinMode(0, INPUT_PULLUP);

  prefs.begin("rpmfi", false);
#if TBL_SAVE_FS
  fsOk = LittleFS.begin(true);              // lần đầu tự định dạng vùng nhớ
  tblPrevLoad();
#endif
  activeMap = prefs.getInt("act", 0);
  if (activeMap < 0 || activeMap > 3) activeMap = 0;
  mapSwitchBegin(activeMap);
  webBegin();                               // WiFi cho điện thoại (khi WIFI_ENABLE 1)
  bleBegin();                               // Bluetooth cho app iPhone (khi BLE_ENABLE 1)

  tft.init();
  tft.setRotation(ROTATION);
  uint16_t cal[8];
  bool haveCal = prefs.isKey("tcal") && prefs.getBytes("tcal", cal, sizeof cal) == sizeof cal;
  if (haveCal) tft.setTouchCalibrate(cal);
  tft.setBrightness(SHOW_SPLASH ? 0 : 255);
  makeBands();
#if SHOW_SPLASH
  splash();
#endif
  if (!haveCal) runTouchCal();
  DBG(DEVICE_NAME " v" FW_VERSION ": band %d px, free heap %u\n", bandA.height(), ESP.getFreeHeap());
  show = d;
  sweepStart = millis();
}

void loop() {
#if SIMULATE
  {
    float t = millis() / 1000.0f;
    float k = 0.5f * (1 - cosf(t * 0.7f));
    d.rpm = 1400 + (RPM_LIMIT - 2400) * k * k;
    d.tps = 100 * k;
    d.vbat = 13.8f + 0.2f * sinf(t * 0.9f);
    d.afr = 14.7f - 2.6f * k + 0.3f * sinf(t * 3.1f);
    lastRx = millis();
    // gói 53 byte giống ECU thật, đưa qua đúng bộ giải mã
    static uint32_t ts = 0;
    if (millis() - ts > 100) {
      ts = millis();
      const int L = ECU_FRAME_LEN ? ECU_FRAME_LEN : 53;
      uint8_t f[ECU_FRAME] = {0};
      f[0] = 0xA1;
      auto put = [&](int idx, bool w16, uint32_t val) {
        if (idx < 1 || idx + (w16 ? 1 : 0) > L - 3) return;
        if (w16) { f[idx] = val >> 8; f[idx + 1] = val; } else f[idx] = val > 255 ? 255 : val;
      };
      put(RPM_IDX, RPM_16BIT, (uint32_t)d.rpm);
      put(TPS_IDX, TPS_16BIT, TPS_RAW_MIN + (uint32_t)(k * (TPS_RAW_MAX - TPS_RAW_MIN)));
      put(VOLT_IDX, VOLT_16BIT, (uint32_t)((d.vbat - VOLT_OFFSET) / VOLT_SCALE));
#if AFR_SOURCE == 1
      put(AFR_IDX, AFR_16BIT, (uint32_t)((d.afr - AFR_OFFSET) / AFR_SCALE));
#endif
      for (int i = 0; i <= L - 3; i++) f[L - 2] += f[i];
      f[L - 1] = 0x5E;
      for (int i = 0; i < L; i++) ecuFeed(f[i]);
    }
  }
#else
  readEcu();
  mapConfirmCheck();
  {                                         // tự đọc bảng XĂNG rồi LỬA khi ECU kết nối 3 giây / khi đổi map
    static uint32_t tAlive = 0, tTry = 0; static int tries = 0, lastMap = 0;
    if (!liveOk()) tAlive = millis();
    int m = curMapNo();
    if (m != lastMap) { lastMap = m; tries = 0; }
    bool needF = (locFuel.ofs < 0 || tblMapNo[0] != m) && countDirty(true) == 0;
    bool needI = (locIgn.ofs < 0 || tblMapNo[1] != m) && countDirty(false) == 0;
    bool mapBusy = mapWaitIdx >= 0 || mapPendingCode >= 0 || mapRepeats > 0;
    if ((needF || needI) && liveOk() && !mapBusy && millis() - tAlive > 3000 && fioSt == FIO_IDLE && tblSt != TB_READING &&
        tries < 6 && (tTry == 0 || millis() - tTry > 3000)) {
      tTry = millis(); tries++;
      tableReadStart(needF, m, false);
    }
  }
#endif
#if AFR_SOURCE == 2
  readAfrAnalog();
#endif
#if USE_GPS
  gpsPoll();
#endif
  handleInput();
  webPoll();
  bleTick();

  static uint32_t tf = 0;
  if (millis() - tf < 33) return;            // ~30 khung hình/giây
  tf = millis();

  bool alive = millis() - lastRx < ECU_TIMEOUT || (int32_t)(millis() - pollPauseUntil) < 0;
  bool dataOk = (millis() - lastDataRx < ECU_TIMEOUT && lastDataRx) || (tblSt == TB_READING && lastDataRx);
  {                                           // vừa có dữ liệu ECU -> hiện "DA KET NOI ECU" 1,5 giây
    static bool prevOk = false; static uint32_t toastUntil = 0;
    if (dataOk && !prevOk) toastUntil = millis() + TOAST_MS;
    prevOk = dataOk;
    show.toast = (int32_t)(millis() - toastUntil) < 0;
  }
  show.link = SIMULATE ? 2 : (dataOk ? 1 : (alive ? 3 : 0));
  if (!dataOk && !SIMULATE) { d.rpm = 0; d.tps = 0; }

  show.rpm += (d.rpm - show.rpm) * 0.45f;
  float kmhTarget = speedTarget(show.rpm, show.gpsSt);
  float kSpd = (show.gpsSt == 3 && gps.hz < 4) ? 0.08f : 0.3f;
  show.kmh += (kmhTarget - show.kmh) * kSpd;
  show.sats = gps.sats;
  show.tps += (d.tps - show.tps) * 0.5f;
  show.vbat = (dataOk || SIMULATE) ? d.vbat : NAN;
  if (isnan(d.afr) || (AFR_SOURCE == 1 && !dataOk && !SIMULATE)) show.afr = NAN;
  else show.afr = isnan(show.afr) ? d.afr : show.afr + (d.afr - show.afr) * 0.35f;

  if (sweepActive) {
    uint32_t el = millis() - sweepStart;
    float p;
    if (el < SWEEP_UP_MS) { float t = (float)el / SWEEP_UP_MS; p = 1 - (1 - t) * (1 - t) * (1 - t); }
    else if (el < SWEEP_UP_MS + SWEEP_HOLD_MS) p = 1;
    else if (el < SWEEP_UP_MS + SWEEP_HOLD_MS + SWEEP_DOWN_MS) {
      float t = (float)(el - SWEEP_UP_MS - SWEEP_HOLD_MS) / SWEEP_DOWN_MS; p = 1 - t * t * (3 - 2 * t);
    } else { p = 0; sweepActive = false; }
    show.rpm = p * ui::RPM_MAX;
    show.kmh = p * SPD_KMH[sizeof(SPD_KMH) / sizeof(SPD_KMH[0]) - 1];
    show.tps = p * 100;
  } else if (dataOk && d.rpm > rpmPeak) rpmPeak = d.rpm;
  show.rpmPeak = rpmPeak;

  // map đang chạy
  static const uint8_t codes[] = MAP_CODES;
  int curve = (ecuMapCode >= 0 && ecuMapCode < 9) ? ecuMapCode : (int)pollMapNo - 1;
  show.curveNo = (curve >= 0 && curve < 9) ? curve + 1 : 0;
  show.mapIdx = (curve < 0 || codes[activeMap] == curve) ? activeMap : -1;
  show.selMap = activeMap;
  show.mapBusy = mapWaitIdx >= 0 || mapPendingCode >= 0 || mapRepeats > 0;

  bool flashOn = (millis() / 90) & 1;
  tft.startWrite();
  if (screen == SCR_DASH) {
    ui::renderFrame(tft, bands, [&](ui::Painter<LGFX_Sprite>& p) { p.dashScreen(show, flashOn); p.toastOverlay(show); });
  } else if (screen == SCR_FUEL || screen == SCR_IGN) {
    static MapView mv;
    mv.fuel = screen == SCR_FUEL;
    mv.row = mapRow[mv.fuel ? 0 : 1];
    mv.liveRow = mv.liveCol = -1;
    mv.sel = mapSel[mv.fuel ? 0 : 1];
    mv.numView = mapNum[mv.fuel ? 0 : 1];
    mv.r2 = mapR2[mv.fuel ? 0 : 1]; mv.c2 = mapC2[mv.fuel ? 0 : 1];
    if (mv.fuel) {
      mv.ecu = locFuel.ofs >= 0; mv.ofs = locFuel.ofs; mv.match = locFuel.match;
      if (mv.ecu) for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++) dispFuel[r][c] = ms100FromFuelRaw(ecuFuel[r][c]);
      if (mv.ecu) for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++) origFuel[r][c] = ms100FromFuelRaw(ecuFuel0[r][c]);
      mv.T = mv.ecu ? dispFuel : MAPF_FUEL; mv.dirty = mv.ecu ? dirtyFuel : nullptr; mv.orig = mv.ecu ? origFuel : nullptr;
    } else {
      mv.ecu = locIgn.ofs >= 0; mv.ofs = locIgn.ofs; mv.match = locIgn.match;
      if (mv.ecu) for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++) dispIgn[r][c] = deg10FromIgnRaw(ecuIgn[r][c], locIgn.off);
      if (mv.ecu) for (int r = 0; r < MAPF_ROWS; r++) for (int c = 0; c < MAPF_COLS; c++) origIgn[r][c] = deg10FromIgnRaw(ecuIgn0[r][c], locIgn.off);
      mv.T = mv.ecu ? dispIgn : MAPF_IGN; mv.dirty = mv.ecu ? dirtyIgn : nullptr; mv.orig = mv.ecu ? origIgn : nullptr;
    }
    mv.saved = editsSaved && !editUnsaved; mv.fromSave = showingSave;
    mv.msg = ""; mv.msgOk = true;
    if ((int32_t)(millis() - fioMsgUntil) < 0 && mv.fuel == fioMsgFuel) { mv.msg = fioMsg; mv.msgOk = fioMsgOk; }
    else if ((int32_t)(millis() - editMsgUntil) < 0) mv.msg = editMsg;
    mv.busy = fioSt != FIO_IDLE;
    mv.busyTxt = fioSt == FIO_READ ? (fioVerify ? "DANG KIEM TRA..." : (fioFuel ? "DANG DOC XANG..." : "DANG DOC LUA..."))
                                   : (fioFuel ? "DANG GUI XANG..." : "DANG GUI LUA...");
    mv.canSend = mv.fuel ? (FUEL_SEND_ENABLE && locFuel.ofs >= 0) : (IGN_SEND_ENABLE && locIgn.ofs >= 0);
    mv.mapNo = tblMapNo[mv.fuel ? 0 : 1];
    mv.holdFrac = mapHoldFrac;
    mv.nDirty = mv.ecu ? countDirty(mv.fuel) : 0;
    if (dataOk && RPM_IDX >= 1 && d.rpm > 300) { mv.liveRow = mapRowForTps(d.tps); mv.liveCol = mapColForRpm(d.rpm); }
    if (kpOpen) ui::renderFrame(tft, bands, [&](ui::Painter<LGFX_Sprite>& p) { p.keypad(kp); });
    else ui::renderFrame(tft, bands, [&](ui::Painter<LGFX_Sprite>& p) { p.mapScreen(show, mv); p.toastOverlay(show); });
  } else if (screen == SCR_ECUTBL) {
    static TblView tv;
    tv.fuel = true;
    tv.st = tblSt; tv.buf = tblBuf; tv.len = tblLen; tv.sumOk = tblSumOk; tv.rxNow = tblTotal; tv.total = tblTotal;
    tv.hasPrev = diffHasPrev; tv.diffN = diffN; tv.diffOfs = diffOfs; tv.diffOld = diffOld; tv.diffList = diffList;
    tblLayout(tv.fuel, tv);
    tv.pages = tblPages(tv.fuel);
    tv.page = tblPage[0];
    if (tv.page >= tv.pages) tv.page = tv.pages - 1;
    tv.curRow = (ecuMapCode >= 0) ? ecuMapCode : (int)pollMapNo - 1;
    tv.linkOk = dataOk || tblSt == TB_READING;
    tv.msg = (int32_t)(millis() - tblMsgUntil) < 0 ? tblMsg : "";
    ui::renderFrame(tft, bands, [&](ui::Painter<LGFX_Sprite>& p) { p.tableScreen(show, tv); p.toastOverlay(show); });
  } else if (screen == SCR_RX) {
    rx.n = rx.total < RX_LOG ? rx.total : RX_LOG;
    for (int i = 0; i < rx.n; i++) rx.log[i] = rxRing[(rxRingHead - rx.n + i + RX_LOG) % RX_LOG];
    rx.lastByteAgo = millis() - rxLastByteAt; rx.good = ecuGood; rx.bad = ecuBad;
    ui::renderFrame(tft, bands, [&](ui::Painter<LGFX_Sprite>& p) { p.rxScreen(show, rx); p.toastOverlay(show); });
  } else {
    uint32_t now = millis();
    raw.age = now - lastRx; raw.good = ecuGood; raw.bad = ecuBad;
    for (int i = 0; i < ECU_FRAME; i++) raw.changed[i] = raw.have && now - byteChangeAt[i] < 600;
    ui::renderFrame(tft, bands, [&](ui::Painter<LGFX_Sprite>& p) { p.dataScreen(show, raw); p.toastOverlay(show); });
  }
  tft.endWrite();

  static int bright = SHOW_SPLASH ? 0 : 255;  // sáng dần sau màn chào
  if (bright < 255) { bright = bright + 24 > 255 ? 255 : bright + 24; tft.setBrightness(bright); }
}
