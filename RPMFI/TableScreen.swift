import SwiftUI

/// Trang XĂNG (f = 0) / LỬA (f = 1): cả bảng 14 x 30, chạm ô để xem chi tiết
struct TableScreen: View {
    @EnvironmentObject var ble: BLEManager
    let f: Int
    @State private var selR = -1
    @State private var selC = -1
    @State private var share: ShareFile?

    private var table: Table? { f == 0 ? ble.fuel : ble.ign }
    private var accent: Color { f == 0 ? .rOrange : .rAmber }

    var body: some View {
        VStack(spacing: 10) {
            topCard
            if let t = table {
                TableGrid(t: t, selR: selR, selC: selC, live: liveCell(t)) { r, c in selR = r; selC = c }
                    .equatable()
                    .background(RoundedRectangle(cornerRadius: 10).stroke(Color.rEdge, lineWidth: 1))
                cellCard(t)
            } else {
                VStack(spacing: 8) {
                    ProgressView()
                    Text(ble.connected ? "Đang tải bảng từ đồng hồ..." : "Chưa kết nối đồng hồ").font(.system(size: 13)).foregroundColor(.rDim)
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity)
            }
        }
        .padding(12)
        .onAppear { ble.requestTable(f) }
        .onDisappear { ble.wantTable[f] = false }
        .sheet(item: $share) { s in ShareSheet(items: [s.url]) }
    }

    private var topCard: some View {
        let st = ble.live?.t
        let row = f == 0 ? st?.f : st?.i
        let nDirty = (row?.count ?? 0) > 2 ? row![2] : 0
        let busy = st?.busy ?? ""
        let mine = ((st?.mf ?? 1) == 1) == (f == 0)
        let msg = !busy.isEmpty ? busy : (mine ? (st?.msg ?? "") : "")
        let msgColor: Color = !busy.isEmpty ? .rAmber : ((st?.ok ?? 1) == 1 ? .rGreen : .rRed)
        let canRead = busy.isEmpty && ble.live?.link == 1 && nDirty == 0 && ble.connected
        return VStack(alignment: .leading, spacing: 8) {
            HStack {
                Label12(f == 0 ? "BẢNG XĂNG (ms)" : "BẢNG LỬA (độ)", accent)
                Spacer()
                if let t = table {
                    Text(t.src == "ecu" ? "đọc từ ECU · map No.\(t.map)" : "file PC (chưa đọc ECU)").font(.system(size: 12)).foregroundColor(.rDim)
                }
            }
            if !msg.isEmpty { Text(msg).font(.system(size: 13, weight: .bold)).foregroundColor(msgColor) }
            HStack(spacing: 8) {
                RButton(title: "ĐỌC LẠI TỪ ECU", color: .rCyan, fill: .rCyanDk, enabled: canRead) { ble.readTableFromEcu(f) }
                RButton(title: "CSV", enabled: table != nil) {
                    if let t = table, let d = t.csv().data(using: .utf8) {
                        share = writeTemp((f == 0 ? "xang" : "lua") + "_map\(t.map).csv", d)
                    }
                }
                .frame(width: 80)
            }
            if (row?.first ?? 0) == 1 {
                Text(nDirty > 0 ? "\(nDirty) ô đã sửa trên đồng hồ, chưa gửi" + ((st?.uns ?? 0) == 1 ? " (chưa LƯU)" : "") : "không có ô sửa")
                    .font(.system(size: 12)).foregroundColor(nDirty > 0 ? .rAmber : .rDim)
            }
        }
        .card()
    }

    private func cellCard(_ t: Table) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            if selR >= 0, selR < t.v.count, selC >= 0, selC < t.rpm.count {
                let v = t.v[selR][selC], dt = t.isDirty(selR, selC)
                Text("\(t.tpsLabel(selR)) / \(t.rpm[selC]) rpm").font(.system(size: 13, weight: .bold)).foregroundColor(accent)
                HStack(alignment: .firstTextBaseline, spacing: 4) {
                    Text(t.fmt(v)).font(.system(size: 30, weight: .heavy, design: .rounded)).foregroundColor(dt ? .rAmber : .rCyan)
                    Text(t.unit).font(.system(size: 13)).foregroundColor(.rDim)
                }
                if let o = t.o {
                    Text("Số trong ECU: \(t.fmt(o[selR][selC])) \(t.unit)" + (dt ? " · đã sửa trên đồng hồ, chưa gửi" : ""))
                        .font(.system(size: 12)).foregroundColor(.rDim)
                }
            } else {
                Text("Chạm vào một ô để xem chi tiết").font(.system(size: 13)).foregroundColor(.rDim)
            }
        }
        .card()
    }

    /// ô xe đang chạy (khi đồng hồ đã biết byte RPM)
    private func liveCell(_ t: Table) -> [Int] {
        guard let l = ble.live, l.cfg.rpm >= 1, l.rpm >= 300 else { return [-1, -1] }
        var r = t.tps.count - 1
        if l.tps >= 1 {
            var bd = 1e9
            for k in 0..<(t.tps.count - 1) { let e = abs(Double(t.tps[k]) - l.tps); if e < bd { bd = e; r = k } }
        }
        var c = 0, bd = 1e9
        for k in 0..<t.rpm.count { let e = abs(Double(t.rpm[k]) - l.rpm); if e < bd { bd = e; c = k } }
        return [r, c]
    }
}

/// Lưới bảng: chỉ vẽ lại khi bảng / ô chọn / ô xe chạy đổi
struct TableGrid: View, Equatable {
    let t: Table
    let selR: Int
    let selC: Int
    let live: [Int]
    let onTap: (Int, Int) -> Void

    static func == (a: TableGrid, b: TableGrid) -> Bool {
        a.t == b.t && a.selR == b.selR && a.selC == b.selC && a.live == b.live
    }

    private let cw: CGFloat = 56, ch: CGFloat = 30, hw: CGFloat = 46

    var body: some View {
        let all = t.v.flatMap { $0 }
        let lo = all.min() ?? 0, hi = all.max() ?? 1
        ScrollView([.horizontal, .vertical]) {
            VStack(alignment: .leading, spacing: 1) {
                HStack(spacing: 1) {
                    Text("TPS").frame(width: hw, height: 24).foregroundColor(.rDim)
                    ForEach(0..<t.rpm.count, id: \.self) { c in
                        Text("\(t.rpm[c])").frame(width: cw, height: 24).foregroundColor(c == selC ? .rCyan : .rDim)
                    }
                }
                .font(.system(size: 11, weight: .bold))
                .background(Color.rNav)
                ForEach(0..<t.v.count, id: \.self) { r in
                    HStack(spacing: 1) {
                        Text(t.tpsLabel(r)).font(.system(size: 11, weight: .bold))
                            .frame(width: hw, height: ch).foregroundColor(r == selR ? .rCyan : .rDim).background(Color.rNav)
                        ForEach(0..<t.v[r].count, id: \.self) { c in cell(r, c, lo, hi) }
                    }
                }
            }
        }
    }

    private func cell(_ r: Int, _ c: Int, _ lo: Int, _ hi: Int) -> some View {
        let v = t.v[r][c]
        let frac = hi > lo ? Double(v - lo) / Double(hi - lo) : 0
        let border: Color? = (r == selR && c == selC) ? .rCyan : ((r == live[0] && c == live[1]) ? .white : (t.isDirty(r, c) ? .rAmber : nil))
        return Text(t.fmt(v))
            .font(.system(size: 12, design: .monospaced))
            .foregroundColor(.white)
            .padding(.trailing, 5)
            .frame(width: cw, height: ch, alignment: .trailing)
            .background(RoundedRectangle(cornerRadius: 4).fill(Theme.heat(frac)))
            .overlay(RoundedRectangle(cornerRadius: 4).stroke(border ?? .clear, lineWidth: 2))
            .contentShape(Rectangle())
            .onTapGesture { onTap(r, c) }
    }
}
