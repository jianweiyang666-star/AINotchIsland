import AITrafficLightCore
import Foundation

public struct ESP32HardwarePayload: Equatable, Sendable {
    public let skin: String
    public let mood: String
    public let red: Int
    public let yellow: Int
    public let green: Int
    public let activeApp: String
    public let poke: Int

    public init(
        skin: String,
        mood: String,
        red: Int,
        yellow: Int,
        green: Int,
        activeApp: String,
        poke: Int
    ) {
        self.skin = skin
        self.mood = mood
        self.red = red
        self.yellow = yellow
        self.green = green
        self.activeApp = activeApp
        self.poke = poke
    }
}

public struct ESP32DiscoveredDevice: Equatable, Identifiable, Sendable {
    public let id: String           // 4-char hardware ID (e.g. "2ECC") or service name fallback
    public let serviceName: String  // Bonjour instance name
    public let deviceName: String   // Customizable display name (e.g. "AINotch-2ECC")
    public let ip: String           // Resolved IPv4
    public let hostname: String     // e.g. "ainotch-2ecc.local"
    public let board: String        // "esp32-8048s043c" or "esp32s3-s3cam"
    public let pairRequired: Bool

    public var boardShortLabel: String {
        if board.contains("8048") { return "4.3\" 触控屏" }
        if board.contains("s3cam") { return "2.0\" 竖屏" }
        return "ESP32"
    }
}

/// Discovers AINotchIsland ESP32-S3 desk displays over Bonjour (`_ainotch._tcp`),
/// supports selecting a specific board when multiple exist on the LAN, and authenticates
/// with each board's 4-character pairing PIN so multiple Macs never overwrite each other.
@MainActor
public final class ESP32HardwareBridge: NSObject, ObservableObject {
    @Published public var isEnabled: Bool {
        didSet {
            UserDefaults.standard.set(isEnabled, forKey: Self.enabledDefaultsKey)
            if isEnabled {
                startDiscovery()
                pushCurrentIfAvailable(force: true)
            } else {
                stopDiscovery()
                isConnected = false
                pairingRejected = false
            }
        }
    }

    @Published public var customHost: String {
        didSet {
            let trimmed = customHost.trimmingCharacters(in: .whitespacesAndNewlines)
            UserDefaults.standard.set(trimmed, forKey: Self.customHostDefaultsKey)
            pairingRejected = false
            if isEnabled {
                pushCurrentIfAvailable(force: true)
            }
        }
    }

    @Published public var selectedDeviceID: String {
        didSet {
            let trimmed = selectedDeviceID.trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
            UserDefaults.standard.set(trimmed, forKey: Self.selectedDeviceIDDefaultsKey)
            pairingRejected = false
            if isEnabled {
                pushCurrentIfAvailable(force: true)
            }
        }
    }

    @Published public var pairCode: String {
        didSet {
            let trimmed = pairCode.trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
            UserDefaults.standard.set(trimmed, forKey: Self.pairCodeDefaultsKey)
            pairingRejected = false
            if isEnabled {
                pushCurrentIfAvailable(force: true)
            }
        }
    }

    @Published public private(set) var discoveredDevices: [ESP32DiscoveredDevice] = []
    @Published public private(set) var isConnected: Bool = false
    @Published public private(set) var pairingRejected: Bool = false
    @Published public private(set) var lastError: String? = nil

    private static let enabledDefaultsKey = "AINotchIsland.ESP32Bridge.Enabled"
    private static let customHostDefaultsKey = "AINotchIsland.ESP32Bridge.CustomHost"
    private static let selectedDeviceIDDefaultsKey = "AINotchIsland.ESP32Bridge.SelectedDeviceID"
    private static let pairCodeDefaultsKey = "AINotchIsland.ESP32Bridge.PairCode"

    private let browser = NetServiceBrowser()
    private var resolvingServices: [NetService] = []
    private let session: URLSession
    private var heartbeatTimer: Timer?
    private var lastPayload: ESP32HardwarePayload?
    private var lastSentPayload: ESP32HardwarePayload?
    private var lastSentAt: Date = .distantPast
    private var inFlight = false
    private var pendingForcePush = false
    private let localMacName: String

    public override init() {
        let cfg = URLSessionConfiguration.ephemeral
        cfg.timeoutIntervalForRequest = 2.5
        cfg.timeoutIntervalForResource = 3.0
        cfg.waitsForConnectivity = false
        cfg.connectionProxyDictionary = [:] // Always connect directly over local LAN, never via proxy
        self.session = URLSession(configuration: cfg)

        if UserDefaults.standard.object(forKey: Self.enabledDefaultsKey) != nil {
            self.isEnabled = UserDefaults.standard.bool(forKey: Self.enabledDefaultsKey)
        } else {
            self.isEnabled = true
        }
        self.customHost = UserDefaults.standard.string(forKey: Self.customHostDefaultsKey) ?? ""
        self.selectedDeviceID = UserDefaults.standard.string(forKey: Self.selectedDeviceIDDefaultsKey) ?? ""
        self.pairCode = UserDefaults.standard.string(forKey: Self.pairCodeDefaultsKey) ?? ""
        self.localMacName = Self.resolveCleanMacName()

        super.init()
        browser.delegate = self
    }

    public var activeDevice: ESP32DiscoveredDevice? {
        if !selectedDeviceID.isEmpty,
           let matched = discoveredDevices.first(where: { $0.id.caseInsensitiveCompare(selectedDeviceID) == .orderedSame }) {
            return matched
        }
        return discoveredDevices.first
    }

    public var discoveredIP: String? {
        activeDevice?.ip
    }

    public var effectiveHost: String {
        let manual = customHost.trimmingCharacters(in: .whitespacesAndNewlines)
        if !manual.isEmpty {
            return manual
                .replacingOccurrences(of: "http://", with: "")
                .replacingOccurrences(of: "https://", with: "")
                .trimmingCharacters(in: CharacterSet(charactersIn: "/"))
        }
        if let dev = activeDevice, !dev.ip.isEmpty {
            return dev.ip
        }
        return "ainotch.local"
    }

    public var effectiveDeviceLabel: String {
        if let dev = activeDevice {
            return dev.deviceName
        }
        return effectiveHost
    }

    public var consoleURL: URL? {
        URL(string: "http://\(effectiveHost)/")
    }

    public var menuStatusTitle: String {
        if !isEnabled {
            return "ESP32 桌面副屏：已关闭"
        }
        if pairingRejected {
            return "ESP32 桌面副屏：需输入配对码（\(effectiveDeviceLabel)）"
        }
        if isConnected {
            return "ESP32 桌面副屏：已联动（\(effectiveDeviceLabel)）"
        }
        if let dev = activeDevice {
            return "ESP32 桌面副屏：已发现（\(dev.deviceName)）"
        }
        return "ESP32 桌面副屏：自动发现中..."
    }

    public func start() {
        guard isEnabled else { return }
        startDiscovery()
        startHeartbeat()
    }

    public func stop() {
        stopDiscovery()
        heartbeatTimer?.invalidate()
        heartbeatTimer = nil
    }

    public func refreshDiscovery() {
        guard isEnabled else { return }
        discoveredDevices.removeAll()
        startDiscovery()
        pushCurrentIfAvailable(force: true)
    }

    public func selectDevice(_ device: ESP32DiscoveredDevice) {
        customHost = ""
        selectedDeviceID = device.id
        pairingRejected = false
        pushCurrentIfAvailable(force: true)
    }

    public func sync(payload: ESP32HardwarePayload, force: Bool = false) {
        lastPayload = payload
        guard isEnabled else { return }
        let now = Date()
        let changed = (payload != lastSentPayload)
        let heartbeatDue = now.timeIntervalSince(lastSentAt) >= 14.0
        guard force || changed || heartbeatDue else { return }
        sendPayload(payload)
    }

    public func pushCurrentIfAvailable(force: Bool = true) {
        if let payload = lastPayload {
            sync(payload: payload, force: force)
        }
    }

    /// Renames the currently bound ESP32 device over LAN using the saved pairing PIN.
    public func renameActiveDevice(to newName: String, completion: @escaping @MainActor (Bool, String?) -> Void) {
        let trimmed = newName.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !trimmed.isEmpty, let url = URL(string: "http://\(effectiveHost)/api/device") else {
            completion(false, "设备名不能为空")
            return
        }
        let pin = pairCode.trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
        let payload: [String: Any] = [
            "deviceName": trimmed,
            "pair": pin
        ]
        guard let body = try? JSONSerialization.data(withJSONObject: payload) else {
            completion(false, "JSON 编码失败")
            return
        }
        var req = URLRequest(url: url)
        req.httpMethod = "POST"
        req.setValue("application/json", forHTTPHeaderField: "Content-Type")
        if !pin.isEmpty {
            req.setValue(pin, forHTTPHeaderField: "X-AINotch-Pair")
        }
        req.httpBody = body

        session.dataTask(with: req) { [weak self] _, response, error in
            Task { @MainActor [weak self] in
                if let error {
                    completion(false, error.localizedDescription)
                    return
                }
                guard let http = response as? HTTPURLResponse else {
                    completion(false, "未收到设备响应")
                    return
                }
                if http.statusCode == 401 {
                    self?.pairingRejected = true
                    completion(false, "配对码不对，请先绑定板子屏幕显示的 4 位配对码")
                    return
                }
                if (200..<300).contains(http.statusCode) {
                    self?.refreshDiscovery()
                    completion(true, nil)
                } else {
                    completion(false, "设备返回状态码 \(http.statusCode)")
                }
            }
        }.resume()
    }

    private func startDiscovery() {
        browser.stop()
        resolvingServices.removeAll()
        browser.searchForServices(ofType: "_ainotch._tcp.", inDomain: "local.")
    }

    private func stopDiscovery() {
        browser.stop()
        for svc in resolvingServices {
            svc.stop()
        }
        resolvingServices.removeAll()
    }

    private func startHeartbeat() {
        heartbeatTimer?.invalidate()
        heartbeatTimer = Timer.scheduledTimer(withTimeInterval: 15.0, repeats: true) { [weak self] _ in
            Task { @MainActor [weak self] in
                guard let self, self.isEnabled else { return }
                if let payload = self.lastPayload {
                    self.sendPayload(payload)
                }
            }
        }
    }

    private func sendPayload(_ payload: ESP32HardwarePayload) {
        if inFlight {
            pendingForcePush = true
            return
        }
        guard let url = URL(string: "http://\(effectiveHost)/api/state") else { return }

        let pin = pairCode.trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
        var jsonObj: [String: Any] = [
            "skin": payload.skin,
            "mood": payload.mood,
            "red": payload.red,
            "yellow": payload.yellow,
            "green": payload.green,
            "app": payload.activeApp,
            "host": localMacName,
            "poke": payload.poke,
            "ts": Int64(Date().timeIntervalSince1970)
        ]
        if !pin.isEmpty {
            jsonObj["pair"] = pin
        }
        guard let body = try? JSONSerialization.data(withJSONObject: jsonObj) else { return }

        var req = URLRequest(url: url)
        req.httpMethod = "POST"
        req.setValue("application/json", forHTTPHeaderField: "Content-Type")
        if !pin.isEmpty {
            req.setValue(pin, forHTTPHeaderField: "X-AINotch-Pair")
        }
        req.httpBody = body

        inFlight = true
        let sent = payload
        let task = session.dataTask(with: req) { [weak self] _, response, error in
            Task { @MainActor [weak self] in
                guard let self else { return }
                self.inFlight = false
                if let error {
                    self.isConnected = false
                    self.lastError = error.localizedDescription
                } else if let http = response as? HTTPURLResponse {
                    if (200..<300).contains(http.statusCode) {
                        self.isConnected = true
                        self.pairingRejected = false
                        self.lastError = nil
                        self.lastSentPayload = sent
                        self.lastSentAt = Date()
                    } else if http.statusCode == 401 {
                        self.isConnected = false
                        self.pairingRejected = true
                        self.lastError = "配对码不匹配（请在菜单栏输入屏幕显示的 4 位配对码）"
                        self.lastSentAt = Date()
                    } else {
                        self.isConnected = false
                        self.lastError = "HTTP \(http.statusCode)"
                    }
                } else {
                    self.isConnected = false
                }
                if self.pendingForcePush {
                    self.pendingForcePush = false
                    if let latest = self.lastPayload, latest != sent {
                        self.sendPayload(latest)
                    }
                }
            }
        }
        task.resume()
    }

    private nonisolated static func resolveCleanMacName() -> String {
        let raw = ProcessInfo.processInfo.hostName
            .replacingOccurrences(of: ".local", with: "")
            .trimmingCharacters(in: .whitespacesAndNewlines)
        if !raw.isEmpty {
            return String(raw.prefix(24))
        }
        return "Mac"
    }
}

extension ESP32HardwareBridge: NetServiceBrowserDelegate, NetServiceDelegate {
    nonisolated public func netServiceBrowser(_ browser: NetServiceBrowser, didFind service: NetService, moreComing: Bool) {
        Task { @MainActor [weak self] in
            guard let self else { return }
            service.delegate = self
            self.resolvingServices.append(service)
            service.resolve(withTimeout: 5.0)
        }
    }

    nonisolated public func netServiceBrowser(_ browser: NetServiceBrowser, didRemove service: NetService, moreComing: Bool) {
        let removedName = service.name
        Task { @MainActor [weak self] in
            guard let self else { return }
            self.resolvingServices.removeAll { $0 === service }
            self.discoveredDevices.removeAll { $0.serviceName == removedName }
        }
    }

    nonisolated public func netServiceDidResolveAddress(_ sender: NetService) {
        let ipv4 = Self.extractIPv4(from: sender.addresses ?? [])
        let txtMap = Self.parseTxtRecord(sender.txtRecordData())
        let serviceName = sender.name
        let hostName = sender.hostName?.trimmingCharacters(in: CharacterSet(charactersIn: ".")) ?? ""
        Task { @MainActor [weak self] in
            guard let self, let ipv4 else { return }
            let id = (txtMap["id"] ?? serviceName).uppercased()
            let devName = txtMap["name"] ?? serviceName
            let mdns = txtMap["host"].map { "\($0).local" } ?? (hostName.isEmpty ? "ainotch.local" : hostName)
            let board = txtMap["board"] ?? ""
            let pairReq = (txtMap["pair"] ?? "0") == "1"

            let dev = ESP32DiscoveredDevice(
                id: id,
                serviceName: serviceName,
                deviceName: devName,
                ip: ipv4,
                hostname: mdns,
                board: board,
                pairRequired: pairReq
            )

            if let idx = self.discoveredDevices.firstIndex(where: { $0.id == dev.id || $0.ip == dev.ip }) {
                self.discoveredDevices[idx] = dev
            } else {
                self.discoveredDevices.append(dev)
                self.discoveredDevices.sort { $0.deviceName.localizedCaseInsensitiveCompare($1.deviceName) == .orderedAscending }
            }
            self.pushCurrentIfAvailable(force: true)
        }
    }

    private nonisolated static func parseTxtRecord(_ data: Data?) -> [String: String] {
        guard let data else { return [:] }
        let dict = NetService.dictionary(fromTXTRecord: data)
        var out: [String: String] = [:]
        for (k, v) in dict {
            if let s = String(data: v, encoding: .utf8) {
                out[k] = s
            }
        }
        return out
    }

    private nonisolated static func extractIPv4(from addresses: [Data]) -> String? {
        for data in addresses {
            var hostname = [CChar](repeating: 0, count: Int(NI_MAXHOST))
            let ok = data.withUnsafeBytes { rawPtr -> Bool in
                guard let addr = rawPtr.baseAddress?.assumingMemoryBound(to: sockaddr.self) else {
                    return false
                }
                guard addr.pointee.sa_family == sa_family_t(AF_INET) else { return false }
                return getnameinfo(
                    addr,
                    socklen_t(data.count),
                    &hostname,
                    socklen_t(hostname.count),
                    nil,
                    0,
                    NI_NUMERICHOST
                ) == 0
            }
            if ok {
                let ip = String(cString: hostname)
                if !ip.isEmpty && !ip.hasPrefix("127.") {
                    return ip
                }
            }
        }
        return nil
    }
}
