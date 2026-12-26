import Darwin
import Foundation
#if canImport(ActivityKit)
import ActivityKit
#endif
import CryptoKit

/// One download's identity. The UUID is the sole key for the .part
/// file, resume data and taskDescription; `name` is display only,
/// so two same-name downloads never consume each other's bytes.
struct DownloadRecord: Codable, Equatable {
    var id: String
    var name: String
    var url: String
    var etag: String = ""
    var lastModified: String = ""
    var total: Int64 = -1
    var done: Int64 = 0  // offset the current task asked from
}

enum DownloadRecordStore {
    static func makeRecord(name: String, url: URL) -> DownloadRecord {
        DownloadRecord(id: UUID().uuidString, name: name,
                       url: url.absoluteString)
    }
    static func encode(_ records: [String: DownloadRecord]) -> Data? {
        try? JSONEncoder().encode(records)
    }
    static func decode(_ data: Data?) -> [String: DownloadRecord] {
        guard let data,
              let records = try? JSONDecoder().decode(
                  [String: DownloadRecord].self, from: data)
        else { return [:] }
        return records
    }
}

/// PAW-03 iOS downloads: background URLSession handoff (survives
/// suspend/termination), Range + If-Range resume onto the existing
/// .part, shared-core validation (validators + total + promised
/// bytes) before append, exact-length quarantine gate, streaming
/// SHA-256, Live Activity progress where available. Legacy
/// name-keyed resume data is never read: it may belong to a
/// different entity with the same suggested filename.
final class DownloadCore: NSObject, URLSessionDownloadDelegate {
    static let shared = DownloadCore()
    static let maxBytes: Int64 = 16 * 1024 * 1024 * 1024  // core cap
    private var session: URLSession!
    var onNote: ((String) -> Void)?
    private var backgroundCompletion: (() -> Void)?
    private var resumeStore: [String: Data] = [:]
    private let recordsLock = NSLock()

    // MARK: Private-address guard 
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

    // MARK: Records (dl-records-v1, keyed by id)
    private func loadRecords() -> [String: DownloadRecord] {
        DownloadRecordStore.decode(
            UserDefaults.standard.data(forKey: "dl-records-v1"))
    }
    private func saveRecords(_ records: [String: DownloadRecord]) {
        if let data = DownloadRecordStore.encode(records) {
            UserDefaults.standard.set(data, forKey: "dl-records-v1")
        }
    }
    private func record(id: String) -> DownloadRecord? {
        recordsLock.lock(); defer { recordsLock.unlock() }
        return loadRecords()[id]
    }
    private func upsert(_ rec: DownloadRecord) {
        recordsLock.lock(); defer { recordsLock.unlock() }
        var records = loadRecords()
        records[rec.id] = rec
        saveRecords(records)
    }
    private func removeRecord(id: String) {
        recordsLock.lock(); defer { recordsLock.unlock() }
        var records = loadRecords()
        records.removeValue(forKey: id)
        saveRecords(records)
        resumeStore.removeValue(forKey: id)
        UserDefaults.standard.removeObject(forKey: "dl-resume:\(id)")
    }

    private func partURL(id: String) -> URL {
        let dir = FileManager.default.urls(
            for: .documentDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("downloads", isDirectory: true)
        try? FileManager.default.createDirectory(
            at: dir, withIntermediateDirectories: true)
        return dir.appendingPathComponent("\(id).part")
    }

    private func fileSize(_ url: URL) -> Int64 {
        (try? FileManager.default.attributesOfItem(
            atPath: url.path)[.size] as? NSNumber)?.int64Value ?? -1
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

    /// A new user download is a new entity: always a fresh record
    /// and id, never another download's resume data.
    func start(url: URL, name: String) {
        // Initial destination is checked before any task starts;
        // redirects are checked in the delegate below.
        guard Self.downloadURLAllowed(url) else {
            onNote?("Download refused: private/local address.")
            return
        }
        let rec = DownloadRecordStore.makeRecord(name: name, url: url)
        upsert(rec)
        launch(rec)
        startLiveActivity(name: name)
    }

    private func launch(_ rec: DownloadRecord) {
        guard let url = URL(string: rec.url),
              Self.downloadURLAllowed(url) else {
            onNote?("Download refused: private/local address.")
            return
        }
        var request = URLRequest(url: url)
        request.setValue("bytes=\(rec.done)-", forHTTPHeaderField: "Range")
        let ifRange = rec.etag.isEmpty ? rec.lastModified : rec.etag
        if !ifRange.isEmpty {
            request.setValue(ifRange, forHTTPHeaderField: "If-Range")
        }
        request.timeoutInterval = 15 // stall watchdog window
        let task = session.downloadTask(with: request)
        task.taskDescription = rec.id
        task.resume()
    }

    func pauseAll() {
        session.getAllTasks { tasks in
            tasks.forEach { task in
                guard let id = task.taskDescription,
                      self.record(id: id) != nil else { return }
                (task as? URLSessionDownloadTask)?.cancel(
                    byProducingResumeData: { data in
                        if let data {
                            self.resumeStore[id] = data
                            UserDefaults.standard.set(
                                data, forKey: "dl-resume:\(id)")
                        }
                    })
            }
        }
        onNote?("Downloads paused — resume data and .part bytes are kept.")
    }

    func resume(id: String) {
        guard var rec = record(id: id) else { return }
        guard let url = URL(string: rec.url),
              Self.downloadURLAllowed(url) else {
            onNote?("Download refused: private/local address.")
            return
        }
        if let resume = resumeStore.removeValue(forKey: id) ??
            UserDefaults.standard.data(forKey: "dl-resume:\(id)") {
            UserDefaults.standard.removeObject(forKey: "dl-resume:\(id)")
            let task = session.downloadTask(withResumeData: resume)
            task.taskDescription = id
            task.resume()
            startLiveActivity(name: rec.name)
            return
        }
        // Disk is truth for the next Range offset.
        let disk = fileSize(partURL(id: id))
        if disk >= 0 { rec.done = disk }
        upsert(rec)
        launch(rec)
        startLiveActivity(name: rec.name)
    }

    // MARK: URLSessionDownloadDelegate
    /// Every redirect hop is re-checked . Refusing here stops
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
        guard let id = downloadTask.taskDescription,
              var rec = record(id: id) else {
            // Stale/legacy task: discard the temp file (URLSession
            // deletes it on return), never guess an owner by name.
            return
        }
        // Post-hoc final-URL check: a background redirect followed
        // while suspended may not have consulted the delegate.
        if let finalURL = downloadTask.response?.url,
           !Self.downloadURLAllowed(finalURL) {
            onNote?("Download refused: redirected to a private/local "
                    + "address. Nothing was kept.")
            return
        }
        let response = downloadTask.response as? HTTPURLResponse
        let status = response?.statusCode ?? 0
        func header(_ name: String) -> String {
            for (key, value) in response?.allHeaderFields ?? [:] {
                if String(describing: key).lowercased() == name,
                   let text = value as? String { return text }
            }
            return ""
        }
        let respEtag = header("etag")
        let respLm = header("last-modified")
        let contentLength = Int64(header("content-length")) ?? -1
        let encoding = header("content-encoding").lowercased()
        let encoded = !encoding.isEmpty && encoding != "identity"
        let result = DlCoreBridge.validateAppendExStatus(
            status, contentRange: header("content-range"),
            expectedFrom: rec.done, segmentEnd: -1,
            savedTotal: rec.total, savedEtag: rec.etag,
            savedLastModified: rec.lastModified, respEtag: respEtag,
            respLastModified: respLm, contentLength: contentLength,
            contentEncoded: encoded)
        let verdict = result["verdict"]?.intValue ?? 2
        let promised = result["promised"]?.int64Value ?? -1
        let respTotal = result["respTotal"]?.int64Value ?? -1
        let part = partURL(id: id)
        let tempSize = fileSize(location)

        switch verdict {
        case 3: // expired link: keep part + record
            onNote?("Link expired — downloaded bytes kept. "
                    + "Re-open the page, then resume \(rec.name).")
            return
        case 2: // reject: never write an error/mismatched body
            onNote?("Server error (HTTP \(status)) — nothing written.")
            return
        case 4: // complete already (416, offset == total)
            if fileSize(part) == respTotal {
                rec.total = respTotal
                rec.done = respTotal
                upsert(rec)
                finishToQuarantine(part: part, record: rec)
            } else {
                rec.done = max(0, fileSize(part))
                upsert(rec)
                onNote?("\(rec.name) is incomplete — resume to continue.")
            }
            return
        case 1: // restart: entity changed or Range ignored
            try? FileManager.default.removeItem(at: part)
            rec.done = 0
            rec.total = -1
            rec.etag = ""
            rec.lastModified = ""
            if status == 200 {
                // This body is the full fresh entity; copy it exactly.
                let freshPromised = (!encoded && contentLength >= 0)
                    ? contentLength : -1
                if freshPromised > Self.maxBytes || tempSize > Self.maxBytes
                    || (freshPromised >= 0 && tempSize != freshPromised) {
                    upsert(rec)
                    onNote?("\(rec.name) was refused or incomplete — "
                            + "resume to retry.")
                    return
                }
                guard let copied = streamCopy(
                    from: location, to: part, append: false,
                    maxBytes: Self.maxBytes), copied == tempSize else {
                    rec.done = max(0, fileSize(part))
                    upsert(rec)
                    onNote?("\(rec.name) is incomplete — resume to continue.")
                    return
                }
                rec.done = copied
                rec.total = freshPromised >= 0 ? freshPromised : copied
                rec.etag = respEtag
                rec.lastModified = respLm
                upsert(rec)
                finishToQuarantine(part: part, record: rec)
            } else {
                // Range body of a different entity: discard, re-request.
                upsert(rec)
                launch(rec)
            }
            return
        default: // append validated continuation
            break
        }

        if promised >= 0 && tempSize != promised {
            onNote?("\(rec.name) arrived short (\(tempSize) of "
                    + "\(promised) bytes) — resume to continue.")
            return
        }
        if rec.done + tempSize > Self.maxBytes {
            onNote?("\(rec.name) refused: larger than the 16 GiB limit.")
            return
        }
        if fileSize(part) != rec.done && !(rec.done == 0 && fileSize(part) < 0) {
            rec.done = max(0, fileSize(part))
            upsert(rec)
            onNote?("\(rec.name) is incomplete — resume to continue.")
            return
        }
        guard let copied = streamCopy(
            from: location, to: part, append: rec.done > 0,
            maxBytes: promised >= 0 ? promised : Self.maxBytes - rec.done),
            copied == tempSize,
            promised < 0 || copied == promised else {
            rec.done = max(0, fileSize(part))
            upsert(rec)
            onNote?("\(rec.name) is incomplete — resume to continue.")
            return
        }
        rec.done += copied
        if !respEtag.isEmpty { rec.etag = respEtag }
        if !respLm.isEmpty { rec.lastModified = respLm }
        if respTotal > 0 { rec.total = respTotal }
        upsert(rec)
        if rec.total > 0 && rec.done == rec.total {
            finishToQuarantine(part: part, record: rec)
        } else if rec.total > 0 && rec.done < rec.total {
            launch(rec)  // short range: continue from new offset
        } else if rec.total < 0 && status == 206 {
            launch(rec)  // unknown total: probe continuation
        } else if rec.total < 0 && status == 200 {
            rec.total = rec.done
            upsert(rec)
            finishToQuarantine(part: part, record: rec)
        } else {
            onNote?("\(rec.name) is incomplete — resume to continue.")
        }
    }

    func urlSession(_ session: URLSession, task: URLSessionTask,
                    didCompleteWithError error: Error?) {
        guard let error, let id = task.taskDescription,
              let rec = record(id: id) else { return }
        let ns = error as NSError
        if let data = ns.userInfo[NSURLSessionDownloadTaskResumeData] as? Data {
            resumeStore[id] = data
            UserDefaults.standard.set(data, forKey: "dl-resume:\(id)")
        }
        onNote?("Download interrupted (\(error.localizedDescription)) — "
                + "resume keeps downloaded bytes for \(rec.name).")
    }

    func urlSessionDidFinishEvents(forBackgroundURLSession session: URLSession) {
        DispatchQueue.main.async {
            self.backgroundCompletion?()
            self.backgroundCompletion = nil
        }
    }

    /// Returns bytes copied, or nil on any open/read/write error or
    /// if the source would exceed maxBytes.
    private func streamCopy(from source: URL, to dest: URL,
                            append: Bool, maxBytes: Int64) -> Int64? {
        if !append || !FileManager.default.fileExists(atPath: dest.path) {
            guard FileManager.default.createFile(
                atPath: dest.path, contents: nil) else { return nil }
        }
        guard let input = try? FileHandle(forReadingFrom: source),
              let output = try? FileHandle(forWritingTo: dest) else {
            return nil
        }
        defer {
            try? input.close()
            try? output.close()
        }
        do {
            if append { try output.seekToEnd() }
            else { try output.truncate(atOffset: 0) }
            var copied: Int64 = 0
            while let chunk = try input.read(upToCount: 256 * 1024),
                  !chunk.isEmpty {
                copied += Int64(chunk.count)
                if copied > maxBytes { return nil }
                try output.write(contentsOf: chunk)
            }
            try output.synchronize()
            return copied
        } catch {
            return nil
        }
    }

    private func finishToQuarantine(part: URL, record rec: DownloadRecord) {
        if rec.total > 0 && fileSize(part) != rec.total {
            onNote?("\(rec.name) is incomplete — not quarantined "
                    + "as complete.")
            return
        }
        let partSize = fileSize(part)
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
                    + "it was not quarantined. Resume to retry \(rec.name).")
            return
        }
        guard partSize >= 0, hashed == partSize else {
            onNote?("Downloaded file changed while checking — "
                    + "it was not quarantined. Resume to retry \(rec.name).")
            return
        }
        guard partSize >= 0, hashed == partSize else {
            onNote?("Downloaded file changed while checking — "
                    + "it was not quarantined. Resume to retry \(rec.name).")
            return
        }
        let sha = hasher.finalize().map { String(format: "%02x", $0) }
            .joined()
        let finding = DlCoreBridge.magicFinding(forName: rec.name, head: head)
        let dest = uniqueQuarantineURL(name: rec.name)
        do {
            try FileManager.default.moveItem(at: part, to: dest)
        } catch {
            onNote?("Could not move \(rec.name) into quarantine "
                    + "(\(error.localizedDescription)) — bytes are kept. "
                    + "Resume to retry.")
            return
        }
        guard fileSize(dest) == partSize else {
            onNote?("Quarantine move for \(rec.name) could not be "
                    + "verified — check storage before trusting the file.")
            return
        }
        removeRecord(id: rec.id)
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
