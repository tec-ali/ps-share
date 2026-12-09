import CoreImage
import CoreMedia
import ImageIO
import ReplayKit

/// ReplayKit-Broadcast-Erweiterung: bekommt den kompletten iPhone-Bildschirm,
/// verkleinert ihn, komprimiert als JPEG und schickt ihn an die PS4.
final class SampleHandler: RPBroadcastSampleHandler {
    private let encodeQueue = DispatchQueue(label: "psshare.encode", qos: .userInteractive)
    private let ciContext = CIContext(options: [.cacheIntermediates: false])
    private let colorSpace = CGColorSpace(name: CGColorSpace.sRGB)!

    private let lock = NSLock()
    private var busy = false
    private var lastFrameTime: CFTimeInterval = 0
    private var lastSendTime: CFTimeInterval = 0
    private var lastJpeg: Data?
    private var running = false
    private var everConnected = false
    private var requestedSize = CGSize.zero   // Wunsch der PS4

    private var resolution = MirrorConfig.Resolution.auto
    private var framesPerSecond = 30.0
    private var jpegQuality = 0.6
    private var sender: FrameSender?
    private var timer: DispatchSourceTimer?
    private var sentFrames = 0
    private var fpsWindowStart = CACurrentMediaTime()

    // MARK: - Lebenszyklus

    override func broadcastStarted(withSetupInfo setupInfo: [String: NSObject]?) {
        resolution = MirrorConfig.resolution
        framesPerSecond = Double(MirrorConfig.frameRate)
        jpegQuality = MirrorConfig.jpegQuality
        running = true
        MirrorConfig.publishStatus("connecting", detail: "PS4 wird gesucht …")

        Task {
            switch await self.resolveTarget() {
            case .success(let target):
                self.startSending(to: target)
            case .failure(let message):
                self.fail(message.text)
            }
        }
    }

    override func broadcastFinished() {
        running = false
        timer?.cancel()
        timer = nil
        sender?.close()
        sender = nil
        MirrorConfig.publishStatus("idle", detail: "Beendet")
    }

    struct Message: Error { let text: String }

    private func resolveTarget() async -> Result<FrameSender.Target, Message> {
        switch MirrorConfig.mode {
        case .manual:
            guard let hp = MirrorConfig.split(MirrorConfig.manualAddress, defaultPort: MirrorConfig.port) else {
                return .failure(Message(text: "Keine Adresse eingetragen. Bitte in PS-Share eine IP oder Adresse eingeben."))
            }
            return .success(.init(host: hp.host, port: hp.port, relayCode: nil))

        case .remote:
            guard let hp = MirrorConfig.split(MirrorConfig.relayAddress, defaultPort: MirrorConfig.relayPort) else {
                return .failure(Message(text: "Kein Relay-Server eingetragen."))
            }
            let code = MirrorConfig.relayCode
            guard !code.isEmpty else {
                return .failure(Message(text: "Kein Code eingetragen. Der Code steht auf dem Fernseher."))
            }
            return .success(.init(host: hp.host, port: hp.port, relayCode: code))

        case .auto:
            if let saved = MirrorConfig.lastFoundHost, await PS4Finder.probe(host: saved) {
                return .success(.init(host: saved, port: MirrorConfig.port, relayCode: nil))
            }
            if let found = await PS4Finder.findPS4s(stopAtFirst: true).first {
                MirrorConfig.lastFoundHost = found
                return .success(.init(host: found, port: MirrorConfig.port, relayCode: nil))
            }
            return .failure(Message(text: "Keine PS4 im WLAN gefunden. Läuft „PS-Share“ auf der PS4? Für andere Netze „Von überall“ wählen."))
        }
    }

    // MARK: - Bilder

    override func processSampleBuffer(_ sampleBuffer: CMSampleBuffer, with sampleBufferType: RPSampleBufferType) {
        guard sampleBufferType == .video, let sender = sender,
              let pixelBuffer = CMSampleBufferGetImageBuffer(sampleBuffer) else { return }

        let now = CACurrentMediaTime()
        lock.lock()
        let tooEarly = now - lastFrameTime < (1.0 / framesPerSecond) * 0.9
        if busy || tooEarly {
            lock.unlock()
            return
        }
        busy = true
        lastFrameTime = now
        let box = targetBox()
        lock.unlock()

        var orientation = CGImagePropertyOrientation.up
        if let number = CMGetAttachment(sampleBuffer, key: RPVideoSampleOrientationKey as CFString,
                                        attachmentModeOut: nil) as? NSNumber,
           let value = CGImagePropertyOrientation(rawValue: number.uint32Value) {
            orientation = value
        }

        encodeQueue.async {
            guard let jpeg = self.encode(pixelBuffer, orientation: orientation, box: box) else {
                self.setBusy(false)
                return
            }
            self.lock.lock()
            self.lastJpeg = jpeg
            self.lastSendTime = CACurrentMediaTime()
            self.sentFrames += 1
            self.lock.unlock()
            sender.send(jpeg: jpeg) { self.setBusy(false) }
        }
    }

    /// Größe, in die das Bild passen soll. Aufruf nur mit gehaltenem `lock`.
    private func targetBox() -> CGSize {
        if let fixed = resolution.size { return fixed }
        if requestedSize.width > 0 && requestedSize.height > 0 { return requestedSize }
        return CGSize(width: 1280, height: 720)
    }

    private func encode(_ pixelBuffer: CVPixelBuffer, orientation: CGImagePropertyOrientation, box: CGSize) -> Data? {
        autoreleasepool { () -> Data? in
            var image = CIImage(cvPixelBuffer: pixelBuffer).oriented(orientation)
            let extent = image.extent
            guard extent.width > 0, extent.height > 0 else { return nil }

            let scale = min(1, min(box.width / extent.width, box.height / extent.height))
            if scale < 1 {
                image = image.applyingFilter("CILanczosScaleTransform", parameters: [
                    kCIInputScaleKey: scale,
                    kCIInputAspectRatioKey: 1.0,
                ])
            }
            image = image.transformed(by: CGAffineTransform(translationX: -image.extent.origin.x,
                                                            y: -image.extent.origin.y))
            let width = max(1, floor(extent.width * scale))
            let height = max(1, floor(extent.height * scale))
            image = image.cropped(to: CGRect(x: 0, y: 0, width: width, height: height))

            let options: [CIImageRepresentationOption: Any] = [
                CIImageRepresentationOption(rawValue: kCGImageDestinationLossyCompressionQuality as String): jpegQuality,
            ]
            return ciContext.jpegRepresentation(of: image, colorSpace: colorSpace, options: options)
        }
    }

    private func setBusy(_ value: Bool) {
        lock.lock()
        busy = value
        lock.unlock()
    }

    // MARK: - Verbindung

    private func startSending(to target: FrameSender.Target) {
        let sender = FrameSender(target: target)
        let label = target.relayCode != nil ? "über Relay" : target.host
        MirrorConfig.publishStatus("connecting", detail: "Verbinde mit \(label) …")

        sender.onConnected = { [weak self] in
            self?.everConnected = true
            MirrorConfig.publishStatus("live", detail: "Verbunden \(target.relayCode != nil ? "über Relay" : "mit \(target.host)")")
            self?.resendLastFrame(force: true)
        }
        sender.onResolutionRequest = { [weak self] w, h in
            guard let self = self else { return }
            self.lock.lock()
            self.requestedSize = CGSize(width: w, height: h)
            self.lock.unlock()
        }
        sender.onDisconnected = { [weak self] reason in
            guard let self = self, self.running else { return }
            if !self.everConnected {
                self.fail(reason.map { "Verbindung fehlgeschlagen: \($0)" }
                          ?? "Verbindung zur PS4 fehlgeschlagen. Ist „PS-Share“ auf der PS4 geöffnet?")
                return
            }
            MirrorConfig.publishStatus("connecting", detail: "Verbindung unterbrochen – verbinde neu …")
            DispatchQueue.global().asyncAfter(deadline: .now() + 2) { [weak self] in
                guard let self = self, self.running else { return }
                self.sender?.connect()
            }
        }
        self.sender = sender
        sender.connect()

        // iOS liefert bei stehendem Bild keine neuen Bilder: letztes Bild jede
        // Sekunde erneut senden (hält die Verbindung am Leben) und Status melden.
        let timer = DispatchSource.makeTimerSource(queue: encodeQueue)
        timer.schedule(deadline: .now() + 1, repeating: 1)
        timer.setEventHandler { [weak self] in
            guard let self = self else { return }
            self.resendLastFrame(force: false)
            self.lock.lock()
            let now = CACurrentMediaTime()
            let fps = Double(self.sentFrames) / max(0.001, now - self.fpsWindowStart)
            self.sentFrames = 0
            self.fpsWindowStart = now
            self.lock.unlock()
            if self.everConnected, self.running {
                MirrorConfig.publishStatus("live", detail: "Verbunden \(target.relayCode != nil ? "über Relay" : "mit \(target.host)")", fps: fps)
            }
        }
        timer.resume()
        self.timer = timer
    }

    private func resendLastFrame(force: Bool) {
        lock.lock()
        let idle = CACurrentMediaTime() - lastSendTime > 1.0
        guard let jpeg = lastJpeg, !busy, force || idle, let sender = sender else {
            lock.unlock()
            return
        }
        busy = true
        lastSendTime = CACurrentMediaTime()
        lock.unlock()
        sender.send(jpeg: jpeg) { [weak self] in self?.setBusy(false) }
    }

    private func fail(_ message: String) {
        running = false
        MirrorConfig.publishStatus("error", detail: message)
        let error = NSError(domain: "PSShare", code: 1, userInfo: [NSLocalizedDescriptionKey: message])
        finishBroadcastWithError(error)
    }
}
