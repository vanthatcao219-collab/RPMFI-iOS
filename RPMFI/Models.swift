import Foundation

// Dữ liệu đồng hồ gửi qua Bluetooth (JSON, giống hệt /api/live và /api/table của bản WiFi)

struct Live: Decodable {
    let fw: String
    let up: Int
    let heap: Int
    let cli: Int
    let ble: Int?
    let link: Int              // 0 mất ECU, 1 ECU OK, 2 DEMO, 3 có trả lời map nhưng chưa có dữ liệu
    let rpm: Double
    let kmh: Double
    let tps: Double
    let afr: Double?
    let v: Double?
    let peak: Double
    let gps: [Double]          // [trạng thái, số vệ tinh, km/h GPS, Hz]
    let map: MapInfo
    let ecu: EcuInfo
    let rx: RxInfo
    let t: TblStatus
    let dump: DumpInfo
    let cfg: Cfg
}

struct MapInfo: Decodable { let sel: Int; let run: Int; let no: Int; let busy: Int }
struct EcuInfo: Decodable { let len: Int; let good: Int; let bad: Int; let age: Int; let b: String }
struct RxInfo: Decodable { let tot: Int; let polls: Int; let mr: Int; let ago: Int; let log: String }
struct TblStatus: Decodable {
    let f: [Int]               // [đã đọc, map No., số ô sửa, mã thay đổi]
    let i: [Int]
    let uns: Int
    let sav: Int
    let busy: String
    let msg: String
    let ok: Int
    let mf: Int?
}
struct DumpInfo: Decodable { let st: Int; let len: Int; let tot: Int; let sum: Int; let diff: Int }
struct Cfg: Decodable { let rpm: Int; let tps: Int; let volt: Int; let afr: Int; let afrSrc: Int }

struct Table: Decodable, Equatable {
    let src: String            // "ecu" = đọc từ ECU ; "file" = bảng file PC
    let map: Int
    let unit: String
    let k: Int                 // xăng: 1000 (ms x 1000) ; lửa: 10 (độ x 10)
    let tps: [Int]
    let rpm: [Int]
    let v: [[Int]]
    let o: [[Int]]?            // số gốc trong ECU
    let d: String?             // "0101..." ô đã sửa trên đồng hồ

    func fmt(_ x: Int) -> String {
        k == 1000 ? String(format: "%.3f", Double(x) / 1000) : String(format: "%.1f", Double(x) / Double(k))
    }
    func isDirty(_ r: Int, _ c: Int) -> Bool {
        guard let d = d else { return false }
        let i = r * rpm.count + c
        guard i < d.count else { return false }
        return d[d.index(d.startIndex, offsetBy: i)] == "1"
    }
    func tpsLabel(_ r: Int) -> String { tps[r] > 0 ? "\(tps[r])%" : "IDLE" }

    func csv() -> String {
        var s = "TPS\\RPM," + rpm.map(String.init).joined(separator: ",") + "\n"
        for r in 0..<v.count { s += tpsLabel(r) + "," + v[r].map { fmt($0) }.joined(separator: ",") + "\n" }
        return s
    }
}
