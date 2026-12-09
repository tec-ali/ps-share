import Foundation
import Network

/// TCP-Verbindung zur PS4. Alle Methoden sind threadsicher; intern laeuft
/// alles auf einer seriellen Queue.
final class FrameSender {
    let host: String
    var onConnected: (() -> Void)?
    var onDisconnected: ((Error?) -> Void)?

    private let queue = DispatchQueue(label: "psshare.sender")
    private var connection: NWConnection?
    private var isReady = false

    init(host: String) {
        self.host = host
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

    /// Sendet ein JPEG. `completion` wird gerufen, sobald die Daten vom
    /// Netzwerk uebernommen wurden (oder sofort, wenn keine Verbindung besteht).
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
                    self?.queue.async { self?.handleFailure(connection, error) }
                }
                completion()
            })
        }
    }

    // MARK: - Intern (nur auf `queue`)

    private func openConnection() {
        guard let port = NWEndpoint.Port(rawValue: MirrorConfig.port) else { return }
        let tcp = NWProtocolTCP.Options()
        tcp.noDelay = true
        tcp.connectionTimeout = 5
        let parameters = NWParameters(tls: nil, tcp: tcp)
        let connection = NWConnection(host: NWEndpoint.Host(host), port: port, using: parameters)
        self.connection = connection
        isReady = false

        connection.stateUpdateHandler = { [weak self] state in
            guard let self = self else { return }
            switch state {
            case .ready:
                self.readHello(connection)
            case .failed(let error), .waiting(let error):
                self.handleFailure(connection, error)
            default:
                break
            }
        }
        connection.start(queue: queue)
    }

    private func readHello(_ connection: NWConnection) {
        let count = MirrorConfig.hello.count
        connection.receive(minimumIncompleteLength: count, maximumLength: count) { [weak self] data, _, _, error in
            guard let self = self, connection === self.connection else { return }
            guard data == MirrorConfig.hello else {
                self.handleFailure(connection, error)
                return
            }
            self.isReady = true
            self.watchForClose(connection)
            self.onConnected?()
        }
    }

    /// Die PS4 sendet nach dem Hello nichts mehr; jedes Ende des Lesestroms
    /// bedeutet, dass die Verbindung weg ist.
    private func watchForClose(_ connection: NWConnection) {
        connection.receive(minimumIncompleteLength: 1, maximumLength: 64) { [weak self] _, _, isComplete, error in
            guard let self = self, connection === self.connection else { return }
            if isComplete || error != nil {
                self.handleFailure(connection, error)
            } else {
                self.watchForClose(connection)
            }
        }
    }

    private func handleFailure(_ connection: NWConnection, _ error: Error?) {
        guard connection === self.connection else { return }
        isReady = false
        connection.stateUpdateHandler = nil
        connection.cancel()
        self.connection = nil
        onDisconnected?(error)
    }
}
