import SwiftUI

/// Gói dữ liệu ECU (53 byte) + byte thô nhận gần nhất
struct EcuView: View {
    @EnvironmentObject var ble: BLEManager
    private let cols = Array(repeating: GridItem(.flexible(), spacing: 4), count: 8)

    var body: some View {
        let l = ble.live
        let bytes = hexBytes(l?.ecu.b ?? "")
        let roles = l.map { [$0.cfg.rpm, $0.cfg.tps, $0.cfg.volt, $0.cfg.afr] } ?? []
        let now = Date()
        ScrollView {
            VStack(spacing: 10) {
                VStack(alignment: .leading, spacing: 6) {
                    Label12("GÓI DỮ LIỆU ECU")
                    if let e = l?.ecu {
                        Text("\(e.len) byte · đúng \(e.good) · lỗi \(e.bad) · gói cuối \(e.age) ms trước").font(.system(size: 12)).foregroundColor(.rDim)
                    }
                }.card()
                if bytes.isEmpty {
                    Text("Chưa có gói dữ liệu").foregroundColor(.rDim).card()
                } else {
                    LazyVGrid(columns: cols, spacing: 4) {
                        ForEach(0..<bytes.count, id: \.self) { i in
                            let ch = i < ble.ecuChangedAt.count && now.timeIntervalSince(ble.ecuChangedAt[i]) < 0.6
                            let role = roles.contains(i)
                            VStack(alignment: .leading, spacing: 0) {
                                Text("\(i)").font(.system(size: 9)).foregroundColor(.rDim)
                                Text(String(format: "%02X", bytes[i]))
                                    .font(.system(size: 15, design: .monospaced))
                                    .foregroundColor(ch ? .rAmber : .rTxt)
                                    .frame(maxWidth: .infinity, alignment: .trailing)
                            }
                            .padding(4)
                            .background(RoundedRectangle(cornerRadius: 6).fill(ch ? Color.rAmberDk : Color.rPanel))
                            .overlay(RoundedRectangle(cornerRadius: 6).stroke(ch ? Color.rAmber : (role ? Color.rCyan : Color.rEdge), lineWidth: 1))
                        }
                    }
                }
                VStack(alignment: .leading, spacing: 6) {
                    Label12("BYTE NHẬN THÔ (64 byte gần nhất)")
                    if let r = l?.rx {
                        Text("Nhận \(r.tot) byte · lệnh hỏi \(r.polls) · trả lời map \(r.mr) · byte cuối \(r.ago) ms trước")
                            .font(.system(size: 12)).foregroundColor(.rDim)
                        Text(formatLog(r.log)).font(.system(size: 12, design: .monospaced)).foregroundColor(.rTxt)
                    }
                }.card()
            }
            .padding(12)
        }
    }

    private func hexBytes(_ s: String) -> [UInt8] {
        var out: [UInt8] = []
        var i = s.startIndex
        while i < s.endIndex, let j = s.index(i, offsetBy: 2, limitedBy: s.endIndex) {
            if let v = UInt8(s[i..<j], radix: 16) { out.append(v) }
            i = j
        }
        return out
    }

    private func formatLog(_ s: String) -> String {
        let b = hexBytes(s)
        var lines: [String] = []
        var k = 0
        while k < b.count {
            lines.append(b[k..<min(k + 16, b.count)].map { String(format: "%02X", $0) }.joined(separator: " "))
            k += 16
        }
        return lines.joined(separator: "\n")
    }
}
