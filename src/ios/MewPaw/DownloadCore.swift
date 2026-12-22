import Darwin
import Foundation
#if canImport(ActivityKit)
import ActivityKit
#endif
import CryptoKit

/// PAW-03 iOS downloads: background URLSession handoff (survives
/// suspend/termination), Range + If-Range resume onto the existing
/// .part, shared-core validation before append, streaming SHA-256
/// into quarantine, Live Activity progress where available.
final class DownloadCore: NSObject, URLSessionDownloadDelegate {
    static let shared = DownloadCore()
    private var session: URLSession!
    var onNote: ((String) -> Void)?
    private var backgroundCompletion: (() -> Void)?
    private var resumeStore: [String: Data] = [:]

    // MARK: Private-address guard (D25)
    // Mirrors the desktop blocklist. Checked for the initial URL,
    // every redirect the delegate is consulted on, the final response
    // URL, and reattached background tasks. Residual (same as desktop
    // D8): the resolved address is vetted, not pinned - URLSession
    // re-resolves at connect time, and a background task may follow a
    // redirect while the app is suspended without consulting the
    // delegate; the final-URL check then refuses the file, but the
    // request itself may already have been made.
    static func isPrivateHost(_ rawHost: String) -> Bool {
        var host = rawHost.lowercased()
        while host.hasSuffix(".") { host.removeLast() }
        if host.isEmpty || host == "localhost" { return true }
        for suffix in [".local", ".internal", ".intranet", ".home",
                       ".lan", ".corp"] where host.hasSuffix(suffix) {
            return true
        }
        if host.contains(":") {  // IPv6 literal (URL host strips brackets)
            if host == "::1" || host == "::" { return true }
            for prefix in ["fe8", "fe9", "fea", "feb",  // fe80::/10
                           "fc", "fd",                  // fc00::/7 ULA
                           "ff",                        // multicast
                           "64:ff9b:"] where host.hasPrefix(prefix) {
                return true
            }
            if host.hasPrefix("::ffff:") {
                let mapped = String(host.dropFirst(7))
                if !mapped.contains(":") { return isPrivateHost(mapped) }
                // Hex form ::ffff:c0a8:0101 - decode to dotted quad.
                let hextets = mapped.split(separator: ":")
                if hextets.count == 2,
                   let hi = UInt32(hextets[0], radix: 16),
                   let lo = UInt32(hextets[1], radix: 16),
                   hi <= 0xffff, lo <= 0xffff {
                    return isPrivateHost(
                        "\(hi >> 8).\(hi & 255).\(lo >> 8).\(lo & 255)")
                }
                return true  // unparseable mapped form: fail closed
            }
            return false
        }
        // IPv4 dotted quad, or a single integer form (2130706433).
        let parts = host.split(separator: ".", omittingEmptySubsequences: false)
        var octets: [UInt32] = []
        if parts.count == 1, let value = UInt32(parts[0]) {
            octets = [value >> 24, (value >> 16) & 255,
                      (value >> 8) & 255, value & 255]
        } else if parts.count == 4 {
            for part in parts {
                guard let value = UInt32(part), value <= 255 else {
                    return false  // ordinary hostname; resolution decides
                }
                octets.append(value)
            }
        } else {
            return false  // ordinary hostname; resolution decides
        }
        let a = octets[0], b = octets[1]
        if a == 0 || a == 10 || a == 127 { return true }
        if a == 172 && (16...31).contains(b) { return true }
        if a == 192 && b == 168 { return true }
        if a == 169 && b == 254 { return true }       // link-local/metadata
        if a == 100 && (64...127).contains(b) { return true }  // CGNAT
        if a == 192 && b == 0 { return true }
        if a == 198 && (b == 18 || b == 19) { return true }    // benchmarking
        if a >= 224 { return true }                    // multicast/reserved
        return false
    }

    /// Fail closed: non-http(s), private literal, DNS error, no
    /// answers, or ANY private resolved answer blocks.
    static func downloadURLAllowed(_ url: URL) -> Bool {
        guard let scheme = url.scheme?.lowercased(),
              scheme == "http" || scheme == "https",
              let host = url.host, !host.isEmpty,
              !isPrivateHost(host) else { return false }
        var hints = addrinfo()
        hints.ai_socktype = SOCK_STREAM
        var result: UnsafeMutablePointer<addrinfo>?
        guard getaddrinfo(host, nil, &hints, &result) == 0,
              let first = result else { return false }
        defer { freeaddrinfo(result) }
        var answers = 0
        var cursor: UnsafeMutablePointer<addrinfo>? = first
        while let node = cursor {
            answers += 1
            var buffer = [CChar](repeating: 0, count: Int(INET6_ADDRSTRLEN))
            let family = node.pointee.ai_addr.pointee.sa_family
            let text: String?
            if family == sa_family_t(AF_INET) {
                text = node.pointee.ai_addr.withMemoryRebound(
                    to: sockaddr_in.self, capacity: 1) { pointer in
                    var addr = pointer.pointee.sin_addr
                    return inet_ntop(AF_INET, &addr, &buffer,
                                     socklen_t(buffer.count))
                        .map { String(cString: $0) }
                }
            } else if family == sa_family_t(AF_INET6) {
                text = node.pointee.ai_addr.withMemoryRebound(
                    to: sockaddr_in6.self, capacity: 1) { pointer in
                    var addr = pointer.pointee.sin6_addr
                    return inet_ntop(AF_INET6, &addr, &buffer,
                                     socklen_t(buffer.count))
                        .map { String(cString: $0) }
                }
            } else {
                text = nil
            }
            guard let ip = text, !ip.isEmpty, !isPrivateHost(ip) else {
                return false
            }
            cursor = node.pointee.ai_next
        }
        return answers > 0
    }

    private override init() {
        super.init()
        let config = URLSessionConfiguration.background(
            withIdentifier: "com.mewlith.mewpaw.downloads")
        config.isDiscretionary = false
        config.sessionSendsLaunchEvents = true
        config.waitsForConnectivity = true // auto-resume after drops
        session = URLSession(configuration: config, delegate: self,
                             delegateQueue: nil)
    }

    func handleBackgroundEvents(completion: @escaping () -> Void) {
        backgroundCompletion = completion
        // Recreate/attach the background session so queued events drain.
        _ = session
        // Tasks reattached after relaunch never passed this launch's
        // guard: cancel any whose current/original URL is private.
        session.getAllTasks { tasks in
            for task in tasks {
                let url = task.currentRequest?.url
                    ?? task.originalRequest?.url
                if let url, !Self.downloadURLAllowed(url) {
                    task.cancel()
                    self.onNote?("Download refused: private/local address.")
                }
            }
        }
    }

    private func partURL(name: String) -> URL {
        let dir = FileManager.default.urls(
            for: .documentDirectory, in: .userDomainMask)[0]
            .appendingPathComponent(
                "downloads/\(DlCoreBridge.categoryRoute(forName: name))",
                isDirectory: true)
        try? FileManager.default.createDirectory(
            at: dir, withIntermediateDirectories: true)
        return dir.appendingPathComponent(name + ".part")
    }

    private func uniqueQuarantineURL(name: String) -> URL {
        let quarantine = FileManager.default.urls(
            for: .documentDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("quarantine", isDirectory: true)
        try? FileManager.default.createDirectory(
            at: quarantine, withIntermediateDirectories: true)
        var candidate = name
        var n = 2
        while FileManager.default.fileExists(
            atPath: quarantine.appendingPathComponent(candidate).path) {
            let ext = (name as NSString).pathExtension
            let stem = (name as NSString).deletingPathExtension
            candidate = ext.isEmpty ? "\(stem) (\(n))" : "\(stem) (\(n)).\(ext)"
            n += 1
            if n > 1000 { break }
        }
        return quarantine.appendingPathComponent(candidate)
    }

    func start(url: URL, name: String) {
        // Initial destination is checked before any task (or resume
        // data) is used; redirects are checked in the delegate below.
        guard Self.downloadURLAllowed(url) else {
            resumeStore.removeValue(forKey: name)
            UserDefaults.standard.removeObject(forKey: "dl-resume:\(name)")
            onNote?("Download refused: private/local address.")
            return
        }
        // Resume data is opaque: only reuse it when the stored URL it
        // was created for is exactly the URL just checked. Otherwise
        // discard it and start fresh from the checked URL.
        let storedURL = UserDefaults.standard.string(forKey: "dl-url:\(name)")
        if storedURL != url.absoluteString {
            resumeStore.removeValue(forKey: name)
            UserDefaults.standard.removeObject(forKey: "dl-resume:\(name)")
        }
        if let resume = resumeStore.removeValue(forKey: name) ??
            UserDefaults.standard.data(forKey: "dl-resume:\(name)") {
            UserDefaults.standard.removeObject(forKey: "dl-resume:\(name)")
            let task = session.downloadTask(withResumeData: resume)
            task.taskDescription = name
            task.resume()
            startLiveActivity(name: name)
            return
        }
        let part = partURL(name: name)
        let disk = (try? FileManager.default.attributesOfItem(
            atPath: part.path)[.size] as? NSNumber)?.int64Value ?? -1
        let done = DlCoreBridge.reconcileManifestDone(
            Int64(UserDefaults.standard.integer(forKey: "dl-done:\(name)")),
            diskSize: disk, segmentLength: -1)
        var request = URLRequest(url: url)
        request.setValue("bytes=\(done)-", forHTTPHeaderField: "Range")
        if let etag = UserDefaults.standard.string(forKey: "dl-etag:\(name)"),
           !etag.isEmpty {
            request.setValue(etag, forHTTPHeaderField: "If-Range")
        }
        request.timeoutInterval = 15 // stall watchdog window
        UserDefaults.standard.set(url.absoluteString, forKey: "dl-url:\(name)")
        let task = session.downloadTask(with: request)
        task.taskDescription = name
        task.resume()
        startLiveActivity(name: name)
    }

    func pauseAll() {
        session.getAllTasks { tasks in
            tasks.forEach { task in
                let name = task.taskDescription ?? "download.bin"
                (task as? URLSessionDownloadTask)?.cancel(
                    byProducingResumeData: { data in
                        if let data {
                            self.resumeStore[name] = data
                            UserDefaults.standard.set(data, forKey: "dl-resume:\(name)")
                        }
                    })
            }
        }
        onNote?("Downloads paused — resume data and .part bytes are kept.")
    }

    func resume(name: String) {
        if let urlText = UserDefaults.standard.string(forKey: "dl-url:\(name)"),
           let url = URL(string: urlText) {
            start(url: url, name: name)
        }
    }

    // MARK: URLSessionDownloadDelegate
    /// Every redirect hop is re-checked (D25). Refusing here stops
    /// URLSession following it; a nil request fails the task honestly.
    func urlSession(_ session: URLSession, task: URLSessionTask,
                    willPerformHTTPRedirection response: HTTPURLResponse,
                    newRequest request: URLRequest,
                    completionHandler: @escaping (URLRequest?) -> Void) {
        guard let url = request.url, Self.downloadURLAllowed(url) else {
            onNote?("Download refused: redirect to a private/local address.")
            completionHandler(nil)
            return
        }
        completionHandler(request)
    }

    func urlSession(_ session: URLSession,
                    downloadTask: URLSessionDownloadTask,
                    didFinishDownloadingTo location: URL) {
        let name = downloadTask.taskDescription ?? "download.bin"
        // Post-hoc final-URL check: a background redirect followed
        // while suspended may not have consulted the delegate above.
        // Refuse the file even though the request already happened.
        if let finalURL = downloadTask.response?.url,
           !Self.downloadURLAllowed(finalURL) {
            onNote?("Download refused: redirected to a private/local "
                    + "address. Nothing was kept.")
            return
        }
        let status = (downloadTask.response as? HTTPURLResponse)?
            .statusCode ?? 0
        let headers = (downloadTask.response as? HTTPURLResponse)?
            .allHeaderFields ?? [:]
        let contentRange = (headers["Content-Range"] as? String) ?? ""
        let part = partURL(name: name)
        let disk = (try? FileManager.default.attributesOfItem(
            atPath: part.path)[.size] as? NSNumber)?.int64Value ?? 0
        let verdict = DlCoreBridge.validateAppendStatus(
            status, contentRange: contentRange,
            expectedFrom: disk, segmentEnd: -1)
        let sourceSize = (try? FileManager.default.attributesOfItem(
            atPath: location.path)[.size] as? NSNumber)?.int64Value ?? -1
        let append: Bool
        switch verdict {
        case 3: // expired link: keep .part, ask for a fresh link
            onNote?("Link expired — downloaded bytes kept. "
                    + "Re-open the page, then resume \(name).")
            return
        case 2: // reject: never write an error body
            onNote?("Server error (HTTP \(status)) — nothing written.")
            return
        case 1: // restart single-stream cleanly
            append = false
        default: // append validated continuation
            append = disk > 0
        }
        // D27: a failed/short copy is an error, never a checked file.
        let copied = streamCopy(from: location, to: part, append: append)
        let written = (try? FileManager.default.attributesOfItem(
            atPath: part.path)[.size] as? NSNumber)?.int64Value ?? -1
        let expected = (append ? disk : 0) + copied
        guard copied >= 0, sourceSize >= 0, copied == sourceSize,
              written == expected else {
            // Roll the .part back to its pre-copy state for resume.
            if append, let handle = try? FileHandle(forWritingTo: part) {
                try? handle.truncate(atOffset: UInt64(disk))
                try? handle.close()
            } else if !append {
                try? FileManager.default.removeItem(at: part)
            }
            onNote?("Download failed while saving \(name) — "
                    + "it was not checked or quarantined. Resume to retry.")
            return
        }
        if let etag = headers["ETag"] as? String {
            UserDefaults.standard.set(etag, forKey: "dl-etag:\(name)")
        }
        UserDefaults.standard.set(Int(written), forKey: "dl-done:\(name)")
        finishToQuarantine(part: part, name: name)
    }

    func urlSession(_ session: URLSession, task: URLSessionTask,
                    didCompleteWithError error: Error?) {
        guard let error else { return }
        let ns = error as NSError
        if let data = ns.userInfo[NSURLSessionDownloadTaskResumeData] as? Data {
            let name = task.taskDescription ?? "download.bin"
            resumeStore[name] = data
            UserDefaults.standard.set(data, forKey: "dl-resume:\(name)")
        }
        let name = task.taskDescription ?? "download"
        onNote?("Download interrupted (\(error.localizedDescription)) — "
                + "resume keeps downloaded bytes for \(name).")
    }

    func urlSessionDidFinishEvents(forBackgroundURLSession session: URLSession) {
        DispatchQueue.main.async {
            self.backgroundCompletion?()
            self.backgroundCompletion = nil
        }
    }

    /// Returns bytes copied, or -1 on any failure (D27). Callers must
    /// verify the count against the source size before quarantining.
    private func streamCopy(from source: URL, to dest: URL,
                            append: Bool) -> Int64 {
        if append {
            guard FileManager.default.fileExists(atPath: dest.path) else {
                return -1
            }
        } else {
            try? FileManager.default.removeItem(at: dest)
            guard FileManager.default.createFile(
                atPath: dest.path, contents: nil) else { return -1 }
        }
        guard let input = try? FileHandle(forReadingFrom: source),
              let output = try? FileHandle(forWritingTo: dest) else {
            return -1
        }
        defer {
            try? input.close()
            try? output.close()
        }
        do {
            if append { try output.seekToEnd() }
            var copied: Int64 = 0
            while let chunk = try input.read(upToCount: 256 * 1024),
                  !chunk.isEmpty {
                try output.write(contentsOf: chunk)
                copied += Int64(chunk.count)
            }
            try output.synchronize()
            return copied
        } catch {
            return -1
        }
    }

    /// D27: success is announced (and resume state cleared) only
    /// after the file is hashed from a readable .part and the move
    /// into quarantine verifiably lands with the same byte count.
    /// On failure the .part and resume metadata are retained.
    private func finishToQuarantine(part: URL, name: String) {
        let partSize = (try? FileManager.default.attributesOfItem(
            atPath: part.path)[.size] as? NSNumber)?.int64Value ?? -1
        var hasher = SHA256()
        var head = Data()
        var hashed: Int64 = 0
        do {
            let handle = try FileHandle(forReadingFrom: part)
            defer { try? handle.close() }
            while let chunk = try handle.read(upToCount: 256 * 1024),
                  !chunk.isEmpty {
                if head.isEmpty { head = chunk.prefix(8192) }
                hasher.update(data: chunk)
                hashed += Int64(chunk.count)
            }
        } catch {
            onNote?("Downloaded file could not be read for checking — "
                    + "it was not quarantined. Resume to retry \(name).")
            return
        }
        guard partSize >= 0, hashed == partSize else {
            onNote?("Downloaded file changed while checking — "
                    + "it was not quarantined. Resume to retry \(name).")
            return
        }
        let sha = hasher.finalize().map { String(format: "%02x", $0) }
            .joined()
        let finding = DlCoreBridge.magicFinding(forName: name, head: head)
        let dest = uniqueQuarantineURL(name: name)
        do {
            try FileManager.default.moveItem(at: part, to: dest)
        } catch {
            onNote?("Could not move \(name) into quarantine "
                    + "(\(error.localizedDescription)) — downloaded bytes "
                    + "are kept. Resume to retry.")
            return
        }
        let destSize = (try? FileManager.default.attributesOfItem(
            atPath: dest.path)[.size] as? NSNumber)?.int64Value ?? -1
        guard destSize == partSize else {
            onNote?("Quarantine move for \(name) could not be verified — "
                    + "check storage before trusting the file.")
            return
        }
        UserDefaults.standard.removeObject(forKey: "dl-done:\(name)")
        UserDefaults.standard.removeObject(forKey: "dl-resume:\(name)")
        onNote?(finding.isEmpty
            ? "\(dest.lastPathComponent) in quarantine — SHA-256 \(String(sha.prefix(12)))…"
            : "\(dest.lastPathComponent) held: \(finding)")
        endLiveActivity()
    }

    // MARK: Live Activity (attributes shared with the widget target)
    private func startLiveActivity(name: String) {
        #if canImport(ActivityKit)
        if #available(iOS 16.1, *) {
            let attributes = DownloadActivityAttributes(fileName: name)
            let state = DownloadActivityAttributes.ContentState(
                fraction: 0, status: "Downloading")
            _ = try? Activity.request(attributes: attributes,
                                      contentState: state)
        }
        #endif
    }
    private func endLiveActivity() {
        #if canImport(ActivityKit)
        if #available(iOS 16.1, *) {
            Task {
                for activity in Activity<DownloadActivityAttributes>
                    .activities {
                    await activity.end(dismissalPolicy: .default)
                }
            }
        }
        #endif
    }
}

#if canImport(ActivityKit)
@available(iOS 16.1, *)
struct DownloadActivityAttributes: ActivityAttributes {
    struct ContentState: Codable, Hashable {
        var fraction: Double
        var status: String
    }
    var fileName: String
}
#endif
