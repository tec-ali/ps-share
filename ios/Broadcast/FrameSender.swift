import Foundation
import Network

/// TCP-Verbindung zur PS4 – direkt oder über einen Relay-Server.
/// Alle Methoden sind threadsicher; intern läuft alles auf einer seriellen Queue.
final class FrameSender {
    struct Target {
        var host: String
        var port: UInt16
        var relayCode: String?   // gesetzt = Verbindung über Relay
    }

    let target: Target
    var onConnected: (() -> Void)?
    var onDisconnected: ((String?) -> Void)?
    /// Wunsch-Auflösung der PS4 (0,0 = Handy entscheidet)
    var onResolutionRequest: ((Int, Int) -> Void)?

    private let queue = DispatchQueue(label: "psshare.sender")
    private var connection: NWConnection?
    private var isReady = false
    private var lineBuffer = Data()

    init(target: Target) {
        self.target = target
    }

    func connect() {
        queue.async { self.openConnection() }
    }

    func close() {
        queue.async {
            self.isReady = false
            self.connection?.stateUpdateHandler = nil
            self.connection?.cancel()
            self.connection = nil
        }
    }

    /// Sendet ein JPEG. `completion` kommt, sobald das Netz die Daten übernommen hat.
    func send(jpeg: Data, completion: @escaping () -> Void) {
        queue.async {
            guard self.isReady, let connection = self.connection else {
                completion()
                return
            }
            var packet = Data(capacity: jpeg.count + 8)
            packet.append(contentsOf: Array("PSMF".utf8))
            var length = UInt32(jpeg.count).bigEndian
            withUnsafeBytes(of: &length) { packet.append(contentsOf: $0) }
            packet.append(jpeg)
            connection.send(content: packet, completion: .contentProcessed { [weak self] error in
                if let error = error {
                    self?.queue.async { self?.fail(connection, error.localizedDescription) }
                }
                completion()
            })
        }
    }

    // MARK: - Intern (nur auf `queue`)

    private func openConnection() {
        guard let port = NWEndpoint.Port(rawValue: target.port) else { return }
        let tcp = NWProtocolTCP.Options()
        tcp.noDelay = true
        tcp.connectionTimeout = 6
        let connection = NWConnection(host: NWEndpoint.Host(target.host), port: port,
                                      using: NWParameters(tls: nil, tcp: tcp))
        self.connection = connection
        isReady = false
        lineBuffer = Data()

        connection.stateUpdateHandler = { [weak self] state in
            guard let self = self else { return }
            switch state {
            case .ready:
                if let code = self.target.relayCode {
                    connection.send(content: Data("PSRELAY JOIN \(code)\n".utf8), completion: .contentProcessed { _ in })
                }
                self.readHello(connection)
            case .failed(let error), .waiting(let error):
                self.fail(connection, error.localizedDescription)
            default:
                break
            }
        }
        connection.start(queue: queue)
    }

    private func readHello(_ connection: NWConnection) {
        let count = MirrorConfig.helloLength
        connection.receive(minimumIncompleteLength: count, maximumLength: count) { [weak self] data, _, isComplete, error in
            guard let self = self, connection === self.connection else { return }
            guard let data = data, data.starts(with: MirrorConfig.helloPrefix) else {
                if let data = data, data.starts(with: Data("ERR".utf8)) {
                    let reason = String(decoding: data, as: UTF8.self)
                    self.fail(connection, reason.contains("NOHOST")
                              ? "Keine PS4 mit diesem Code beim Relay. Ist die Fernverbindung auf der PS4 an?"
                              : "Relay meldet: \(reason.trimmingCharacters(in: .whitespacesAndNewlines))")
                } else {
                    self.fail(connection, error?.localizedDescription ?? (isComplete ? "Verbindung geschlossen" : nil))
                }
                return
            }
            self.isReady = true
            self.readControl(connection)
            self.onConnected?()
        }
    }

    /// Steuerzeilen der PS4 lesen (z. B. "RES 1280 720"). Ende des Stroms = Verbindung weg.
    private func readControl(_ connection: NWConnection) {
        connection.receive(minimumIncompleteLength: 1, maximumLength: 512) { [weak self] data, _, isComplete, error in
            guard let self = self, connection === self.connection else { return }
            if let data = data, !data.isEmpty {
                self.lineBuffer.append(data)
                while let nl = self.lineBuffer.firstIndex(of: 0x0A) {
                    let line = String(decoding: self.lineBuffer[self.lineBuffer.startIndex..<nl], as: UTF8.self)
                    self.lineBuffer.removeSubrange(self.lineBuffer.startIndex...nl)
                    let parts = line.split(separator: " ")
                    if parts.count == 3, parts[0] == "RES", let w = Int(parts[1]), let h = Int(parts[2]) {
                        self.onResolutionRequest?(w, h)
                    }
                }
                if self.lineBuffer.count > 4096 { self.lineBuffer.removeAll() }
            }
            if isComplete || error != nil {
                self.fail(connection, error?.localizedDescription)
            } else {
                self.readControl(connection)
            }
        }
    }

    private func fail(_ connection: NWConnection, _ reason: String?) {
        guard connection === self.connection else { return }
        isReady = false
        connection.stateUpdateHandler = nil
        connection.cancel()
        self.connection = nil
        onDisconnected?(reason)
    }
}
