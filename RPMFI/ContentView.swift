import SwiftUI

struct ContentView: View {
    @EnvironmentObject var ble: BLEManager
    @State private var tab = 0

    init() {
        let a = UITabBarAppearance()
        a.configureWithOpaqueBackground()
        a.backgroundColor = UIColor(red: 6 / 255, green: 11 / 255, blue: 20 / 255, alpha: 1)
        UITabBar.appearance().standardAppearance = a
        UITabBar.appearance().scrollEdgeAppearance = a
    }

    var body: some View {
        VStack(spacing: 0) {
            HeaderView()
            TabView(selection: $tab) {
                DashView().tabItem { Image(systemName: "speedometer"); Text("DASH") }.tag(0)
                TableScreen(f: 0).tabItem { Image(systemName: "drop.fill"); Text("XĂNG") }.tag(1)
                TableScreen(f: 1).tabItem { Image(systemName: "bolt.fill"); Text("LỬA") }.tag(2)
                EcuView().tabItem { Image(systemName: "cpu"); Text("ECU") }.tag(3)
                InfoView().tabItem { Image(systemName: "info.circle"); Text("THÔNG TIN") }.tag(4)
            }
            .accentColor(.rCyan)
        }
        .background(Color.rBg.ignoresSafeArea())
    }
}

/// Dòng trên cùng: tên, map đang chạy, trạng thái ECU + Bluetooth
struct HeaderView: View {
    @EnvironmentObject var ble: BLEManager
    var body: some View {
        VStack(spacing: 0) {
            HStack(spacing: 8) {
                (Text("RPM ").foregroundColor(.rTxt) + Text("FI").foregroundColor(.rCyan))
                    .font(.system(size: 20, weight: .heavy))
                if let l = ble.live, l.map.no > 0 { Text("ECU No.\(l.map.no)").font(.system(size: 12)).foregroundColor(.rDim) }
                Spacer()
                pill
            }
            .padding(.horizontal, 14).padding(.vertical, 10)
            Rectangle().fill(Color.rEdge).frame(height: 1)
            if !ble.connected || ble.stale {
                Button(action: { ble.reconnect() }) {
                    VStack(spacing: 4) {
                        Text(ble.connected ? "KHÔNG NHẬN ĐƯỢC DỮ LIỆU" : "CHƯA KẾT NỐI ĐỒNG HỒ").font(.system(size: 13, weight: .bold))
                        Text(ble.status + " · chạm để tìm lại").font(.system(size: 12))
                    }
                    .foregroundColor(.rRed).frame(maxWidth: .infinity).padding(10)
                    .background(RoundedRectangle(cornerRadius: 10).fill(Color.rRedBg))
                    .overlay(RoundedRectangle(cornerRadius: 10).stroke(Color.rRed, lineWidth: 1))
                }
                .buttonStyle(.plain)
                .padding(.horizontal, 12).padding(.top, 8)
            }
        }
    }

    private var pill: some View {
        let (txt, fg, bg): (String, Color, Color) = {
            guard ble.connected, let l = ble.live, !ble.stale else { return ("MẤT ĐỒNG HỒ", .rRed, .rRedBg) }
            switch l.link {
            case 1: return ("ECU OK", .rGreen, .rGreenDk)
            case 2: return ("DEMO", .rAmber, .rAmberDk)
            case 3: return ("CHƯA CÓ DỮ LIỆU", .rAmber, .rAmberDk)
            default: return ("MẤT ECU", .rRed, .rRedBg)
            }
        }()
        return HStack(spacing: 5) {
            Image(systemName: ble.connected ? "dot.radiowaves.left.and.right" : "antenna.radiowaves.left.and.right.slash")
                .font(.system(size: 10, weight: .bold))
            Text(txt).font(.system(size: 12, weight: .bold))
        }
        .foregroundColor(fg)
        .padding(.horizontal, 10).padding(.vertical, 4)
        .background(Capsule().fill(bg))
    }
}
