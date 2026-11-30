import Foundation
import Combine
import CoreBluetooth

/// Kết nối Bluetooth (BLE) với đồng hồ RPM FI.
///  Dịch vụ  A1C50001-7D3B-4E1A-9F2C-52504D46490A
///  TX ...0002 (đồng hồ -> iPhone, notify): [loại][số tin][phần i: 2 byte][tổng phần: 2 byte] + dữ liệu
///       loại 1 = LIVE (JSON) ; 2 = bảng XĂNG (JSON) ; 3 = bảng LỬA (JSON) ; 4 = dump.bin
///  RX ...0003 (iPhone -> đồng hồ, write): [lệnh][tham số]
///       1 n = đổi MAP ; 2 t = đọc lại bảng từ ECU ; 3 t = gửi bảng ; 4 = đọc bảng thô ; 5 = gửi dump.bin
final class BLEManager: NSObject, ObservableObject, CBCentralManagerDelegate, CBPeripheralDelegate {
    static let svcUUID = CBUUID(string: "A1C50001-7D3B-4E1A-9F2C-52504D46490A")
    static let txUUID = CBUUID(string: "A1C50002-7D3B-4E1A-9F2C-52504D46490A")
    static let rxUUID = CBUUID(string: "A1C50003-7D3B-4E1A-9F2C-52504D46490A")

    @Published var status = "Đang bật Bluetooth..."
    @Published var connected = false
    @Published var deviceName = ""
    @Published var rssi: Int = 0
    @Published var live: Live?
    @Published var lastLive = Date.distantPast
    @Published var fuel: Table?
    @Published var ign: Table?
    @Published var dump: Data?
    @Published var ecuChangedAt: [Date] = Array(repeating: .distantPast, count: 64)

    private var central: CBCentralManager!
    private var periph: CBPeripheral?
    private var rxChar: CBCharacteristic?
    private var parts: [Int: Partial] = [:]
    private var tableHash = [Int](repeating: -1, count: 2)     // mã bảng đã nhận
    private var askedHash = [Int](repeating: -1, count: 2)     // mã bảng đã hỏi
    private var prevEcu: [UInt8] = []
    var wantTable = [false, false]                              // đang mở trang XĂNG / LỬA

    private struct Partial { var seq: UInt8; var cnt: Int; var got: [Int: Data] }

    override init() {
        super.init()
        central = CBCentralManager(delegate: self, queue: nil)
    }

    // MARK: - tìm và kết nối
    func scan() {
        guard central.state == .poweredOn else { return }
        status = "Đang tìm đồng hồ RPM FI..."
        central.scanForPeripherals(withServices: [Self.svcUUID], options: nil)
    }

    func reconnect() {
        if let p = periph { central.cancelPeripheralConnection(p) }
        reset()
        scan()
    }

    private func reset() {
        connected = false
        rxChar = nil
        parts = [:]
        tableHash = [-1, -1]
        askedHash = [-1, -1]
    }

    func centralManagerDidUpdateState(_ c: CBCentralManager) {
        switch c.state {
        case .poweredOn: scan()
        case .poweredOff: status = "Bluetooth đang TẮT – hãy bật Bluetooth trên iPhone"
        case .unauthorized: status = "Chưa cho phép Bluetooth – vào Cài đặt > RPM FI > bật Bluetooth"
        case .unsupported: status = "Máy này không hỗ trợ Bluetooth LE"
        default: status = "Bluetooth chưa sẵn sàng"
        }
        if c.state != .poweredOn { reset() }
    }

    func centralManager(_ c: CBCentralManager, didDiscover p: CBPeripheral,
                        advertisementData: [String: Any], rssi RSSI: NSNumber) {
        c.stopScan()
        periph = p
        p.delegate = self
        rssi = RSSI.intValue
        status = "Đang kết nối \(p.name ?? "RPM FI")..."
        c.connect(p, options: nil)
    }

    func centralManager(_ c: CBCentralManager, didConnect p: CBPeripheral) {
        deviceName = p.name ?? "RPM FI"
        status = "Đã kết nối – đang nhận dữ liệu..."
        p.discoverServices([Self.svcUUID])
    }

    func centralManager(_ c: CBCentralManager, didFailToConnect p: CBPeripheral, error: Error?) {
        reset()
        status = "Không kết nối được – đang thử lại..."
        scan()
    }

    func centralManager(_ c: CBCentralManager, didDisconnectPeripheral p: CBPeripheral, error: Error?) {
        reset()
        status = "Mất kết nối – đang tìm lại đồng hồ..."
        scan()
    }

    func peripheral(_ p: CBPeripheral, didDiscoverServices error: Error?) {
        guard let s = p.services?.first(where: { $0.uuid == Self.svcUUID }) else { return }
        p.discoverCharacteristics([Self.txUUID, Self.rxUUID], for: s)
    }

    func peripheral(_ p: CBPeripheral, didDiscoverCharacteristicsFor s: CBService, error: Error?) {
        for ch in s.characteristics ?? [] {
            if ch.uuid == Self.txUUID { p.setNotifyValue(true, for: ch) }
            if ch.uuid == Self.rxUUID { rxChar = ch }
        }
        connected = true
        status = "Đã kết nối \(deviceName)"
        p.readRSSI()
    }

    func peripheral(_ p: CBPeripheral, didReadRSSI RSSI: NSNumber, error: Error?) {
        rssi = RSSI.intValue
        DispatchQueue.main.asyncAfter(deadline: .now() + 3) { [weak self] in
            if self?.connected == true { p.readRSSI() }
        }
    }

    // MARK: - nhận dữ liệu (ghép các phần)
    func peripheral(_ p: CBPeripheral, didUpdateValueFor ch: CBCharacteristic, error: Error?) {
        guard let d = ch.value, d.count >= 6 else { return }
        let b = [UInt8](d)
        let type = Int(b[0]), seq = b[1]
        let idx = Int(b[2]) | (Int(b[3]) << 8), cnt = Int(b[4]) | (Int(b[5]) << 8)
        guard cnt > 0, idx < cnt else { return }
        var m = parts[type] ?? Partial(seq: seq, cnt: cnt, got: [:])
        if m.seq != seq || m.cnt != cnt { m = Partial(seq: seq, cnt: cnt, got: [:]) }
        m.got[idx] = Data(b[6...])
        if m.got.count == cnt {
            var all = Data()
            for i in 0..<cnt { all.append(m.got[i] ?? Data()) }
            parts[type] = nil
            handle(type, all)
        } else {
            parts[type] = m
        }
    }

    private func handle(_ type: Int, _ data: Data) {
        switch type {
        case 1:
            guard let l = try? JSONDecoder().decode(Live.self, from: data) else { return }
            markEcuChanges(l.ecu.b)
            live = l
            lastLive = Date()
            checkTables(l)
        case 2, 3:
            guard let t = try? JSONDecoder().decode(Table.self, from: data) else { return }
            let f = type - 2
            if f == 0 { fuel = t } else { ign = t }
            tableHash[f] = askedHash[f]
        case 4:
            dump = data
        default: break
        }
    }

    private func markEcuChanges(_ hex: String) {
        var bytes: [UInt8] = []
        var i = hex.startIndex
        while i < hex.endIndex, let j = hex.index(i, offsetBy: 2, limitedBy: hex.endIndex) {
            if let v = UInt8(hex[i..<j], radix: 16) { bytes.append(v) }
            i = j
        }
        if !prevEcu.isEmpty {
            let now = Date()
            for k in 0..<min(bytes.count, 64) where k >= prevEcu.count || prevEcu[k] != bytes[k] { ecuChangedAt[k] = now }
        }
        prevEcu = bytes
    }

    /// bảng trên đồng hồ đổi (đọc ECU / sửa ô) -> hỏi lại bảng mới
    private func checkTables(_ l: Live) {
        for f in 0..<2 {
            let st = f == 0 ? l.t.f : l.t.i
            guard st.count >= 4 else { continue }
            let h = st[3]
            let loaded = f == 0 ? fuel != nil : ign != nil
            if (wantTable[f] || loaded) && h != tableHash[f] && h != askedHash[f] {
                askedHash[f] = h
                send([3, UInt8(f)])
            }
        }
    }

    // MARK: - lệnh gửi đồng hồ
    private func send(_ bytes: [UInt8]) {
        guard let p = periph, let rx = rxChar else { return }
        let type: CBCharacteristicWriteType = rx.properties.contains(.write) ? .withResponse : .withoutResponse
        p.writeValue(Data(bytes), for: rx, type: type)
    }

    func selectMap(_ n: Int) { send([1, UInt8(n)]) }
    func readTableFromEcu(_ f: Int) { send([2, UInt8(f)]) }
    func requestTable(_ f: Int) {
        wantTable[f] = true
        askedHash[f] = live.map { (f == 0 ? $0.t.f : $0.t.i).last ?? -1 } ?? -1
        send([3, UInt8(f)])
    }
    func readDumpFromEcu() { send([4, 0]) }
    func fetchDump() { dump = nil; send([5, 0]) }

    /// không nhận được dữ liệu quá 2 giây
    var stale: Bool { connected && Date().timeIntervalSince(lastLive) > 2 }
}
