import Foundation
import Network

/// Findet PS4-Konsolen mit laufender PS-Share-App im lokalen Netz.
/// Dazu wird jede Adresse des eigenen /24-Netzes auf Port 9988 angefragt und
/// geprueft, ob sie mit "PSMIRROR <version>\n" antwortet.
enum PS4Finder {
    /// Prueft, ob unter `host` ein PS-Share-Server laeuft.
    static func probe(host: String, port portNumber: UInt16 = MirrorConfig.port,
                      timeout: TimeInterval = 1.5) async -> Bool {
        guard let port = NWEndpoint.Port(rawValue: portNumber) else { return false }
        return await withCheckedContinuation { continuation in
            let queue = DispatchQueue(label: "psshare.probe")
            let connection = NWConnection(host: NWEndpoint.Host(host), port: port, using: .tcp)
            var finished = false  // nur auf `queue` benutzt

            func finish(_ ok: Bool) {
                if finished { return }
                finished = true
                connection.stateUpdateHandler = nil
                connection.cancel()
                continuation.resume(returning: ok)
            }

            connection.stateUpdateHandler = { state in
                switch state {
                case .ready:
                    let count = MirrorConfig.helloLength
                    connection.receive(minimumIncompleteLength: count, maximumLength: count) { data, _, _, _ in
                        finish(data?.starts(with: MirrorConfig.helloPrefix) ?? false)
                    }
                case .failed, .waiting, .cancelled:
                    finish(false)
                default:
                    break
                }
            }
            connection.start(queue: queue)
            queue.asyncAfter(deadline: .now() + timeout) { finish(false) }
        }
    }

    /// Durchsucht das lokale Netz. Mit `stopAtFirst` endet die Suche beim ersten Treffer.
    static func findPS4s(stopAtFirst: Bool = false) async -> [String] {
        let hosts = candidateHosts()
        if hosts.isEmpty { return [] }

        return await withTaskGroup(of: String?.self) { group in
            var found: [String] = []
            var iterator = hosts.makeIterator()
            let parallel = 48

            for _ in 0..<parallel {
                guard let host = iterator.next() else { break }
                group.addTask { await probe(host: host) ? host : nil }
            }
            while let result = await group.next() {
                if let host = result {
                    found.append(host)
                    if stopAtFirst {
                        group.cancelAll()
                        break
                    }
                }
                if let host = iterator.next() {
                    group.addTask { await probe(host: host) ? host : nil }
                }
            }
            return found.sorted { ipValue($0) < ipValue($1) }
        }
    }

    /// Alle Adressen im eigenen Netz (hoechstens /24), ohne die eigene.
    static func candidateHosts() -> [String] {
        guard let local = localIPv4() else { return [] }
        let mask: UInt32 = local.mask.nonzeroBitCount < 24 ? 0xFFFF_FF00 : local.mask
        let network = local.ip & mask
        let broadcast = network | ~mask
        guard broadcast > network &+ 1 else { return [] }
        var hosts: [String] = []
        for address in (network + 1)..<broadcast where address != local.ip {
            hosts.append(ipString(address))
        }
        return hosts
    }

    /// Eigene IPv4-Adresse im WLAN (en0) bzw. erste andere passende Schnittstelle.
    static func localIPv4() -> (ip: UInt32, mask: UInt32)? {
        var ifaddr: UnsafeMutablePointer<ifaddrs>?
        guard getifaddrs(&ifaddr) == 0, let first = ifaddr else { return nil }
        defer { freeifaddrs(ifaddr) }

        var fallback: (ip: UInt32, mask: UInt32)?
        for pointer in sequence(first: first, next: { $0.pointee.ifa_next }) {
            let ifa = pointer.pointee
            guard let addr = ifa.ifa_addr, addr.pointee.sa_family == UInt8(AF_INET),
                  let netmask = ifa.ifa_netmask else { continue }
            let flags = Int32(ifa.ifa_flags)
            guard flags & IFF_UP != 0, flags & IFF_LOOPBACK == 0 else { continue }

            let ip = addr.withMemoryRebound(to: sockaddr_in.self, capacity: 1) {
                UInt32(bigEndian: $0.pointee.sin_addr.s_addr)
            }
            let mask = netmask.withMemoryRebound(to: sockaddr_in.self, capacity: 1) {
                UInt32(bigEndian: $0.pointee.sin_addr.s_addr)
            }
            let name = String(cString: ifa.ifa_name)
            if name == "en0" { return (ip, mask) }
            if fallback == nil, !name.hasPrefix("pdp_ip"), !name.hasPrefix("utun"), !name.hasPrefix("ipsec") {
                fallback = (ip, mask)
            }
        }
        return fallback
    }

    static func ipString(_ value: UInt32) -> String {
        "\(value >> 24 & 0xFF).\(value >> 16 & 0xFF).\(value >> 8 & 0xFF).\(value & 0xFF)"
    }

    static func ipValue(_ string: String) -> UInt32 {
        string.split(separator: ".").compactMap { UInt32($0) }.reduce(0) { $0 << 8 | ($1 & 0xFF) }
    }
}
