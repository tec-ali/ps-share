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
    private var busy = false               // ein Bild wird gerade kodiert/gesendet
    private var lastFrameTime: CFTimeInterval = 0
    private var lastSendTime: CFTimeInterval = 0
    private var lastJpeg: Data?
    private var running = false
    private var everConnected = false

    private var quality = MirrorConfig.Quality.medium
    private var sender: FrameSender?
    private var keepaliveTimer: DispatchSourceTimer?

    // MARK: - Lebenszyklus

    override func broadcastStarted(withSetupInfo setupInfo: [String: NSObject]?) {
        quality = MirrorConfig.quality
        running = true

        Task {
            var host = MirrorConfig.ps4Host
            if let saved = host, await PS4Finder.probe(host: saved) == false {
                host = nil
            }
            if host == nil {
                host = await PS4Finder.findPS4s(stopAtFirst: true).first
            }
            guard let found = host else {
                self.fail("Keine PS4 gefunden. Läuft „PS-Share“ auf der PS4 und sind iPhone und PS4 im selben Netzwerk?")
                return
            }
            MirrorConfig.ps4Host = found
            self.startSending(to: found)
        }
    }

    override func broadcastFinished() {
        running = false
        keepaliveTimer?.cancel()
        keepaliveTimer = nil
        sender?.close()
        sender = nil
    }

    override func broadcastPaused() {}
    override func broadcastResumed() {}

    // MARK: - Bilder

    override func processSampleBuffer(_ sampleBuffer: CMSampleBuffer, with sampleBufferType: RPSampleBufferType) {
        guard sampleBufferType == .video, let sender = sender,
              let pixelBuffer = CMSampleBufferGetImageBuffer(sampleBuffer) else { return }

        let now = CACurrentMediaTime()
        lock.lock()
        let tooEarly = now - lastFrameTime < (1.0 / quality.framesPerSecond) * 0.9
        if busy || tooEarly {
            lock.unlock()
            return  // Bild auslassen: PS4/Netz kommt nicht hinterher oder zu viele Bilder
        }
        busy = true
        lastFrameTime = now
        lock.unlock()

        var orientation = CGImagePropertyOrientation.up
        if let number = CMGetAttachment(sampleBuffer, key: RPVideoSampleOrientationKey as CFString,
                                        attachmentModeOut: nil) as? NSNumber,
           let value = CGImagePropertyOrientation(rawValue: number.uint32Value) {
            orientation = value
        }

        encodeQueue.async {
            guard let jpeg = self.encode(pixelBuffer, orientation: orientation) else {
                self.setBusy(false)
                return
            }
            self.lock.lock()
            self.lastJpeg = jpeg
            self.lastSendTime = CACurrentMediaTime()
            self.lock.unlock()
            sender.send(jpeg: jpeg) { self.setBusy(false) }
        }
    }

    private func encode(_ pixelBuffer: CVPixelBuffer, orientation: CGImagePropertyOrientation) -> Data? {
        autoreleasepool { () -> Data? in
            var image = CIImage(cvPixelBuffer: pixelBuffer).oriented(orientation)
            let extent = image.extent
            guard extent.width > 0, extent.height > 0 else { return nil }

            let box = quality.maxSize
            let scale = min(1, min(box.width / extent.width, box.height / extent.height))
            if scale < 1 {
                image = image.applyingFilter("CILanczosScaleTransform", parameters: [
                    kCIInputScaleKey: scale,
                    kCIInputAspectRatioKey: 1.0,
                ])
            }
            // Auf ganze Pixel bei (0,0) zuschneiden.
            image = image.transformed(by: CGAffineTransform(translationX: -image.extent.origin.x,
                                                            y: -image.extent.origin.y))
            let width = max(1, floor(extent.width * scale))
            let height = max(1, floor(extent.height * scale))
            image = image.cropped(to: CGRect(x: 0, y: 0, width: width, height: height))

            let options: [CIImageRepresentationOption: Any] = [
                CIImageRepresentationOption(rawValue: kCGImageDestinationLossyCompressionQuality as String): quality.jpegQuality,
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

    private func startSending(to host: String) {
        let sender = FrameSender(host: host)
        sender.onConnected = { [weak self] in
            self?.everConnected = true
            // Letztes Bild sofort schicken, damit die PS4 nicht leer bleibt.
            self?.resendLastFrame(force: true)
        }
        sender.onDisconnected = { [weak self] _ in
            guard let self = self, self.running else { return }
            if !self.everConnected {
                self.fail("Verbindung zur PS4 (\(host)) fehlgeschlagen. Ist „PS-Share“ auf der PS4 geöffnet?")
                return
            }
            // Automatisch neu verbinden (z. B. nach kurzem WLAN-Aussetzer).
            DispatchQueue.global().asyncAfter(deadline: .now() + 2) { [weak self] in
                guard let self = self, self.running else { return }
                self.sender?.connect()
            }
        }
        self.sender = sender
        sender.connect()

        // iOS liefert bei unveraendertem Bildschirm keine neuen Bilder. Damit die
        // Verbindung nicht als tot gilt, wird das letzte Bild jede Sekunde erneut gesendet.
        let timer = DispatchSource.makeTimerSource(queue: encodeQueue)
        timer.schedule(deadline: .now() + 1, repeating: 1)
        timer.setEventHandler { [weak self] in self?.resendLastFrame(force: false) }
        timer.resume()
        keepaliveTimer = timer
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
        let error = NSError(domain: "PSShare", code: 1, userInfo: [NSLocalizedDescriptionKey: message])
        finishBroadcastWithError(error)
    }
}
