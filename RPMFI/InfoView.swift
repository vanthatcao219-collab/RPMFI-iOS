import SwiftUI
import Combine

struct InfoView: View {
    @EnvironmentObject var ble: BLEManager
    @State private var share: ShareFile?
    @State private var waitDump = false

    var body: some View {
        ScrollView {
            VStack(spacing: 10) {
                VStack(alignment: .leading, spacing: 8) {
                    Label12("KẾT NỐI BLUETOOTH")
                    Text(ble.status).font(.system(size: 13)).foregroundColor(ble.connected ? .rGreen : .rDim)
                    if ble.connected {
                        Text("Đồng hồ: \(ble.deviceName) · sóng \(ble.rssi) dBm").font(.system(size: 12)).foregroundColor(.rDim)
                    }
                    RButton(title: "TÌM LẠI ĐỒNG HỒ", color: .rCyan, fill: .rCyanDk) { ble.reconnect() }
                }.card()

                if let l = ble.live {
                    VStack(alignment: .leading, spacing: 6) {
                        Label12("THÔNG TIN")
                        let rs = rows(l)
                        ForEach(0..<rs.count, id: \.self) { i in
                            let r = rs[i]
                            HStack(alignment: .top) {
                                Text(r.0).foregroundColor(.rDim)
                                Spacer(minLength: 8)
                                Text(r.1).foregroundColor(.rTxt).multilineTextAlignment(.trailing)
                            }
                            .font(.system(size: 13))
                        }
                    }.card()

                    VStack(alignment: .leading, spacing: 8) {
                        Label12("BẢNG THÔ ECU (lệnh AB)")
                        Text(dumpText(l.dump)).font(.system(size: 12)).foregroundColor(.rDim)
                        HStack(spacing: 8) {
                            RButton(title: "ĐỌC BẢNG THÔ", color: .rAmber, fill: .rAmberDk, enabled: l.link == 1) { ble.readDumpFromEcu() }
                            RButton(title: waitDump ? "ĐANG TẢI..." : "LƯU dump.bin", color: .rCyan, fill: .rCyanDk, enabled: l.dump.len > 0 && !waitDump) {
                                waitDump = true
                                ble.fetchDump()
                            }
                        }
                    }.card()

                    VStack(alignment: .leading, spacing: 8) {
                        Label12("XUẤT DỮ LIỆU")
                        HStack(spacing: 8) {
                            RButton(title: "xăng .csv", enabled: ble.fuel != nil) {
                                if let t = ble.fuel, let d = t.csv().data(using: .utf8) { share = writeTemp("xang_map\(t.map).csv", d) }
                            }
                            RButton(title: "lửa .csv", enabled: ble.ign != nil) {
                                if let t = ble.ign, let d = t.csv().data(using: .utf8) { share = writeTemp("lua_map\(t.map).csv", d) }
                            }
                        }
                        Text("Mở trang XĂNG / LỬA một lần để tải bảng về trước khi xuất.").font(.system(size: 11)).foregroundColor(.rDim)
                    }.card()
                }
            }
            .padding(12)
        }
        .sheet(item: $share) { s in ShareSheet(items: [s.url]) }
        .onReceive(ble.$dump) { d in
            guard waitDump, let d = d else { return }
            waitDump = false
            share = writeTemp("dump.bin", d)
        }
    }

    private func rows(_ l: Live) -> [(String, String)] {
        let up = l.up / 1000
        let ecuSt = ["mất kết nối", "đang nhận dữ liệu", "DEMO", "có trả lời map, chưa có dữ liệu"]
        let gpsSt = ["không dùng", "không có dữ liệu", "chưa có vệ tinh", "có định vị"]
        let g = l.gps + [0, 0, 0, 0]
        func tbl(_ a: [Int]) -> String { a.count >= 3 && a[0] == 1 ? "đã đọc map No.\(a[1]), \(a[2]) ô sửa" : "chưa đọc" }
        return [
            ("Phần mềm đồng hồ", "RPM FI v\(l.fw)"),
            ("Đã chạy", "\(up / 3600)h \(up / 60 % 60)m \(up % 60)s"),
            ("RAM trống", "\(l.heap) byte"),
            ("ECU", ecuSt[max(0, min(3, l.link))]),
            ("Map chọn / ECU chạy", "MAP \(l.map.sel + 1) / No.\(l.map.no > 0 ? String(l.map.no) : "-")"),
            ("Bảng xăng", tbl(l.t.f)),
            ("Bảng lửa", tbl(l.t.i)),
            ("Bản sửa lưu trong ESP32", l.t.sav == 1 ? "có" : "không"),
            ("GPS", "\(gpsSt[max(0, min(3, Int(g[0])))]) · \(Int(g[1])) vệ tinh · \(String(format: "%.1f", g[3])) Hz"),
            ("Byte cấu hình", "RPM \(l.cfg.rpm) · TPS \(l.cfg.tps) · VOLT \(l.cfg.volt) · AFR \(l.cfg.afr)"),
        ]
    }

    private func dumpText(_ u: DumpInfo) -> String {
        switch u.st {
        case 1: return "Đang đọc... (\(u.tot) byte)"
        case 2: return "Đã đọc \(u.tot) byte · checksum \(u.sum == 1 ? "OK" : "?")" + (u.diff >= 0 ? " · khác lần trước \(u.diff) byte" : "")
        case 3: return "ECU không trả lời"
        default: return "Chưa đọc"
        }
    }
}
