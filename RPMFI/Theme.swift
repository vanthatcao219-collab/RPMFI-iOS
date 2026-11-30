import SwiftUI

// Màu giống màn hình đồng hồ trên xe
extension Color {
    init(hex: UInt32) {
        self.init(red: Double((hex >> 16) & 255) / 255, green: Double((hex >> 8) & 255) / 255, blue: Double(hex & 255) / 255)
    }
    static let rBg = Color(hex: 0x03060C), rPanel = Color(hex: 0x0A1220), rEdge = Color(hex: 0x1A2A42), rTrack = Color(hex: 0x111B2C)
    static let rNav = Color(hex: 0x060B14)
    static let rTxt = Color(hex: 0xEAF6FF), rDim = Color(hex: 0x6B809C), rMuted = Color(hex: 0x34445C)
    static let rCyan = Color(hex: 0x00E5FF), rLime = Color(hex: 0xB6FF3B), rGreen = Color(hex: 0x22E07A), rAmber = Color(hex: 0xFFBE1A)
    static let rOrange = Color(hex: 0xFF8A1F), rRed = Color(hex: 0xFF3355), rBlue = Color(hex: 0x3D8BFF)
    static let rCyanDk = Color(hex: 0x06303C), rGreenDk = Color(hex: 0x08291A), rAmberDk = Color(hex: 0x2E2408)
    static let rRedBg = Color(hex: 0x30101A), rRedDk = Color(hex: 0x2C0C16)
}

enum Theme {
    /// màu bảng: xanh lá (ít) -> vàng -> cam -> đỏ (nhiều)
    static func heat(_ t0: Double, darken: Double = 0.35) -> Color {
        let t = max(0, min(1, t0))
        let a: UInt32, b: UInt32, u: Double
        if t < 0.35 { a = 0x22A03C; b = 0xC8D228; u = t / 0.35 }
        else if t < 0.65 { a = 0xC8D228; b = 0xF0961E; u = (t - 0.35) / 0.30 }
        else { a = 0xF0961E; b = 0xE14628; u = (t - 0.65) / 0.35 }
        func ch(_ s: UInt32) -> Double {
            let x = Double((a >> s) & 255), y = Double((b >> s) & 255)
            return (x + (y - x) * u) * (1 - darken) / 255
        }
        return Color(red: ch(16), green: ch(8), blue: ch(0))
    }
    static func rpmColor(_ r: Double) -> Color { r < 6000 ? .rCyan : (r < 8000 ? .rAmber : .rRed) }
}

struct CardStyle: ViewModifier {
    func body(content: Content) -> some View {
        content
            .padding(12)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(RoundedRectangle(cornerRadius: 12).fill(Color.rPanel))
            .overlay(RoundedRectangle(cornerRadius: 12).stroke(Color.rEdge, lineWidth: 1))
    }
}
extension View { func card() -> some View { modifier(CardStyle()) } }

struct RButton: View {
    let title: String
    var color: Color = .rTxt
    var fill: Color = .rPanel
    var enabled: Bool = true
    let action: () -> Void
    var body: some View {
        Button(action: action) {
            Text(title)
                .font(.system(size: 14, weight: .bold))
                .foregroundColor(color)
                .frame(maxWidth: .infinity)
                .padding(.vertical, 12)
                .padding(.horizontal, 8)
                .background(RoundedRectangle(cornerRadius: 10).fill(fill))
                .overlay(RoundedRectangle(cornerRadius: 10).stroke(color == .rTxt ? Color.rEdge : color, lineWidth: 1))
        }
        .buttonStyle(.plain)
        .disabled(!enabled)
        .opacity(enabled ? 1 : 0.4)
    }
}

struct Label12: View {
    let text: String
    var color: Color = .rTxt
    init(_ text: String, _ color: Color = .rTxt) { self.text = text; self.color = color }
    var body: some View { Text(text).font(.system(size: 12, weight: .bold)).foregroundColor(color) }
}

/// Chia sẻ / lưu file (Tệp, AirDrop, Zalo...)
struct ShareSheet: UIViewControllerRepresentable {
    let items: [Any]
    func makeUIViewController(context: Context) -> UIActivityViewController {
        UIActivityViewController(activityItems: items, applicationActivities: nil)
    }
    func updateUIViewController(_ vc: UIActivityViewController, context: Context) {}
}

struct ShareFile: Identifiable { let id = UUID(); let url: URL }

func writeTemp(_ name: String, _ data: Data) -> ShareFile? {
    let url = FileManager.default.temporaryDirectory.appendingPathComponent(name)
    do { try data.write(to: url); return ShareFile(url: url) } catch { return nil }
}
