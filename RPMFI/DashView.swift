import SwiftUI

struct DashView: View {
    @EnvironmentObject var ble: BLEManager

    var body: some View {
        let l = ble.live
        let rpm = l?.rpm ?? 0
        ScrollView {
            VStack(spacing: 10) {
                TachView(rpm: rpm).frame(height: 52)
                HStack(spacing: 10) {
                    VStack(alignment: .leading, spacing: 4) {
                        HStack(spacing: 8) {
                            Label12("RPM", .rCyan)
                            Text("MAX \(Int(l?.peak ?? 0))").font(.system(size: 11)).foregroundColor(.rDim)
                        }
                        Text("\(Int(rpm / 10) * 10)")
                            .font(.system(size: 54, weight: .heavy, design: .rounded)).monospacedDigit()
                            .foregroundColor(rpm >= 8500 ? .rRed : .rTxt)
                            .lineLimit(1).minimumScaleFactor(0.5)
                            .frame(maxWidth: .infinity, alignment: .trailing)
                    }.card()
                    VStack(alignment: .leading, spacing: 4) {
                        HStack {
                            Label12("KM/H", .rLime)
                            Spacer()
                            gpsText(l)
                        }
                        Text("\(Int(max(0, l?.kmh ?? 0).rounded()))")
                            .font(.system(size: 54, weight: .heavy, design: .rounded)).monospacedDigit()
                            .foregroundColor(.rTxt)
                            .lineLimit(1).minimumScaleFactor(0.5)
                            .frame(maxWidth: .infinity, alignment: .trailing)
                    }.card()
                }
                HStack(spacing: 8) {
                    let tps = l?.tps ?? 0
                    Tile(label: "TPS", labelColor: .rOrange, note: "%", noteColor: .rDim,
                         value: "\(Int(tps.rounded()))", valueColor: .rTxt, frac: tps / 100, barColor: .rOrange)
                    afrTile(l?.afr)
                    voltTile(l?.v)
                }
                VStack(alignment: .leading, spacing: 10) {
                    Label12("ĐỔI MAP")
                    HStack(spacing: 6) {
                        ForEach(0..<4, id: \.self) { i in mapButton(i, l) }
                    }
                    if let m = l?.map {
                        Text(m.busy != 0 ? "Đang đổi map..." : (m.no > 0 ? "ECU đang chạy map No.\(m.no)" : ""))
                            .font(.system(size: 12)).foregroundColor(.rDim)
                    }
                }.card()
            }
            .padding(12)
        }
    }

    private func gpsText(_ l: Live?) -> some View {
        let st = Int(l?.gps.first ?? 0), sats = Int(l.map { $0.gps.count > 1 ? $0.gps[1] : 0 } ?? 0)
        let txt = st == 0 ? "theo RPM" : st == 1 ? "GPS mất" : st == 2 ? "GPS.." : "GPS \(sats)"
        let col: Color = st == 3 ? .rGreen : st == 1 ? .rRed : st == 2 ? .rAmber : .rDim
        return Text(txt).font(.system(size: 11)).foregroundColor(col)
    }

    private func afrTile(_ a: Double?) -> some View {
        guard let a = a else {
            return Tile(label: "AFR", labelColor: .rCyan, note: "", noteColor: .rDim, value: "--.-", valueColor: .rMuted, frac: 0, barColor: .rCyan)
        }
        let c: Color = a < 12 ? .rBlue : a < 13.5 ? .rGreen : a <= 15.5 ? .rLime : .rRed
        let st = a < 12 ? "GIÀU" : a > 15.5 ? "NGHÈO" : "OK"
        return Tile(label: "AFR", labelColor: .rCyan, note: st, noteColor: c, value: String(format: "%.1f", a), valueColor: c,
                    frac: (a - 10) / 10, barColor: c)
    }

    private func voltTile(_ v: Double?) -> some View {
        guard let v = v else {
            return Tile(label: "VOLT", labelColor: .rGreen, note: "V", noteColor: .rDim, value: "--.-", valueColor: .rMuted, frac: 0, barColor: .rGreen)
        }
        let low = v < 11.8
        return Tile(label: "VOLT", labelColor: low ? .rRed : .rGreen, note: "V", noteColor: .rDim, value: String(format: "%.1f", v),
                    valueColor: low ? .rRed : (v > 15.2 ? .rAmber : .rTxt), frac: (v - 10) / 5, barColor: low ? .rRed : .rGreen)
    }

    private func mapButton(_ i: Int, _ l: Live?) -> some View {
        var fg = Color.rTxt, bg = Color.rPanel
        if let m = l?.map, m.sel == i {
            let ok = m.run == i && m.busy == 0
            fg = ok ? .rGreen : .rAmber
            bg = ok ? .rGreenDk : .rAmberDk
        }
        return RButton(title: "MAP \(i + 1)", color: fg, fill: bg, enabled: ble.connected) { ble.selectMap(i) }
    }
}

struct Tile: View {
    let label: String, labelColor: Color, note: String, noteColor: Color
    let value: String, valueColor: Color, frac: Double, barColor: Color
    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 6) {
                Label12(label, labelColor)
                Text(note).font(.system(size: 11)).foregroundColor(noteColor)
            }
            Text(value)
                .font(.system(size: 30, weight: .heavy, design: .rounded)).monospacedDigit()
                .foregroundColor(valueColor)
                .lineLimit(1).minimumScaleFactor(0.5)
                .frame(maxWidth: .infinity, alignment: .trailing)
            GeometryReader { g in
                ZStack(alignment: .leading) {
                    Capsule().fill(Color.rTrack)
                    Capsule().fill(barColor).frame(width: CGFloat(max(0, min(1, frac))) * g.size.width)
                }
            }
            .frame(height: 6)
        }
        .card()
    }
}

/// Thanh vòng tua 38 vạch (giống đồng hồ trên xe)
struct TachView: View {
    let rpm: Double
    var body: some View {
        Canvas { ctx, size in
            let n = 38, gap: CGFloat = 2
            let bw = (size.width - gap * CGFloat(n - 1)) / CGFloat(n)
            let lit = Int(ceil(rpm / (12000.0 / Double(n)) - 0.001))
            for i in 0..<n {
                let t = Double(i) / Double(n - 1)
                let h = size.height * CGFloat(0.12 + 0.88 * pow(t, 1.35))
                let rv = Double(i) * 12000 / Double(n)
                let col: Color = i < lit ? (rpm >= 8500 ? .rRed : Theme.rpmColor(rv)) : (rv >= 8000 ? .rRedDk : .rTrack)
                let r = CGRect(x: CGFloat(i) * (bw + gap), y: size.height - h, width: bw, height: h)
                ctx.fill(Path(roundedRect: r, cornerRadius: 2), with: .color(col))
            }
        }
    }
}
