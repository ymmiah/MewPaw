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
        let rec = DownloadRecordStore.makeRecord(name: name, url: url)
        upsert(rec)
        launch(rec)
        startLiveActivity(name: name)
    }

    private func launch(_ rec: DownloadRecord) {
        guard let url = URL(string: rec.url) else { return }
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
    func urlSession(_ session: URLSession,
                    downloadTask: URLSessionDownloadTask,
                    didFinishDownloadingTo location: URL) {
        guard let id = downloadTask.taskDescription,
              var rec = record(id: id) else {
            // Stale/legacy task: discard the temp file (URLSession
            // deletes it on return), never guess an owner by name.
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
            FileManager.default.createFile(atPath: dest.path, contents: nil)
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
        var hasher = SHA256()
        var head = Data()
        if let handle = try? FileHandle(forReadingFrom: part) {
            while true {
                let chunk = handle.readData(ofLength: 256 * 1024)
                if chunk.isEmpty { break }
                if head.isEmpty { head = chunk.prefix(8192) }
                hasher.update(data: chunk)
            }
            try? handle.close()
        }
        let sha = hasher.finalize().map { String(format: "%02x", $0) }
            .joined()
        let finding = DlCoreBridge.magicFinding(forName: rec.name, head: head)
        let dest = uniqueQuarantineURL(name: rec.name)
        do {
            try FileManager.default.moveItem(at: part, to: dest)
        } catch {
            onNote?("Could not move \(rec.name) into quarantine — "
                    + "bytes are kept.")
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
