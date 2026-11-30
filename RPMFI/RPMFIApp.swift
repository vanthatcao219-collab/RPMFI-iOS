import SwiftUI

@main
struct RPMFIApp: App {
    @StateObject private var ble = BLEManager()
    var body: some Scene {
        WindowGroup {
            ContentView()
                .environmentObject(ble)
                .preferredColorScheme(.dark)
                .onAppear { UIApplication.shared.isIdleTimerDisabled = true }   // màn hình không tự tắt khi chạy xe
        }
    }
}
