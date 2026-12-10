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

/// Discovers an AINotchIsland ESP32-S3 desk display over Bonjour (`_ainotch._tcp` / `ainotch.local`)
/// and streams real-time skin, mood, traffic-light counters, active AI app, and poke triggers over LAN HTTP.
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
            }
        }
    }

    @Published public var customHost: String {
        didSet {
            let trimmed = customHost.trimmingCharacters(in: .whitespacesAndNewlines)
            UserDefaults.standard.set(trimmed, forKey: Self.customHostDefaultsKey)
            if isEnabled {
                pushCurrentIfAvailable(force: true)
            }
        }
    }

    @Published public private(set) var discoveredIP: String? = nil
    @Published public private(set) var isConnected: Bool = false
    @Published public private(set) var lastError: String? = nil

    private static let enabledDefaultsKey = "AINotchIsland.ESP32Bridge.Enabled"
    private static let customHostDefaultsKey = "AINotchIsland.ESP32Bridge.CustomHost"

    private let browser = NetServiceBrowser()
    private var resolvingServices: [NetService] = []
    private let session: URLSession
    private var heartbeatTimer: Timer?
    private var lastPayload: ESP32HardwarePayload?
    private var lastSentPayload: ESP32HardwarePayload?
    private var lastSentAt: Date = .distantPast
    private var inFlight = false
    private var pendingForcePush = false

    public override init() {
        let cfg = URLSessionConfiguration.ephemeral
        cfg.timeoutIntervalForRequest = 2.5
        cfg.timeoutIntervalForResource = 3.0
        cfg.waitsForConnectivity = false
        self.session = URLSession(configuration: cfg)

        if UserDefaults.standard.object(forKey: Self.enabledDefaultsKey) != nil {
            self.isEnabled = UserDefaults.standard.bool(forKey: Self.enabledDefaultsKey)
        } else {
            self.isEnabled = true
        }
        self.customHost = UserDefaults.standard.string(forKey: Self.customHostDefaultsKey) ?? ""

        super.init()
        browser.delegate = self
    }

    public var effectiveHost: String {
        let manual = customHost.trimmingCharacters(in: .whitespacesAndNewlines)
        if !manual.isEmpty {
            return manual
                .replacingOccurrences(of: "http://", with: "")
                .replacingOccurrences(of: "https://", with: "")
                .trimmingCharacters(in: CharacterSet(charactersIn: "/"))
        }
        if let ip = discoveredIP, !ip.isEmpty {
            return ip
        }
        return "ainotch.local"
    }

    public var consoleURL: URL? {
        URL(string: "http://\(effectiveHost)/")
    }

    public var menuStatusTitle: String {
        if !isEnabled {
            return "ESP32 桌面副屏：已关闭"
        }
        if isConnected {
            return "ESP32 桌面副屏：已联动（\(effectiveHost)）"
        }
        if let ip = discoveredIP {
            return "ESP32 桌面副屏：已发现（\(ip)）"
        }
        return "ESP32 桌面副屏：自动发现中（ainotch.local）"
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

        let jsonObj: [String: Any] = [
            "skin": payload.skin,
            "mood": payload.mood,
            "red": payload.red,
            "yellow": payload.yellow,
            "green": payload.green,
            "app": payload.activeApp,
            "poke": payload.poke,
            "ts": Int64(Date().timeIntervalSince1970)
        ]
        guard let body = try? JSONSerialization.data(withJSONObject: jsonObj) else { return }

        var req = URLRequest(url: url)
        req.httpMethod = "POST"
        req.setValue("application/json", forHTTPHeaderField: "Content-Type")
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
                } else if let http = response as? HTTPURLResponse, (200..<300).contains(http.statusCode) {
                    self.isConnected = true
                    self.lastError = nil
                    self.lastSentPayload = sent
                    self.lastSentAt = Date()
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
        Task { @MainActor [weak self] in
            guard let self else { return }
            self.resolvingServices.removeAll { $0 === service }
        }
    }

    nonisolated public func netServiceDidResolveAddress(_ sender: NetService) {
        let ipv4 = Self.extractIPv4(from: sender.addresses ?? [])
        Task { @MainActor [weak self] in
            guard let self, let ipv4 else { return }
            self.discoveredIP = ipv4
            self.pushCurrentIfAvailable(force: true)
        }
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
