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
    func urlSession(_ session: URLSession,
                    downloadTask: URLSessionDownloadTask,
                    didFinishDownloadingTo location: URL) {
        let name = downloadTask.taskDescription ?? "download.bin"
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
        switch verdict {
        case 3: // expired link: keep .part, ask for a fresh link
            onNote?("Link expired — downloaded bytes kept. "
                    + "Re-open the page, then resume \(name).")
            return
        case 2: // reject: never write an error body
            onNote?("Server error (HTTP \(status)) — nothing written.")
            return
        case 1: // restart single-stream cleanly
            try? FileManager.default.removeItem(at: part)
            streamCopy(from: location, to: part, append: false)
        default: // append validated continuation
            if disk > 0 {
                streamCopy(from: location, to: part, append: true)
            } else {
                try? FileManager.default.removeItem(at: part)
                streamCopy(from: location, to: part, append: false)
            }
        }
        if let etag = headers["ETag"] as? String {
            UserDefaults.standard.set(etag, forKey: "dl-etag:\(name)")
        }
        let written = (try? FileManager.default.attributesOfItem(
            atPath: part.path)[.size] as? NSNumber)?.int64Value ?? 0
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

    private func streamCopy(from source: URL, to dest: URL, append: Bool) {
        if !append {
            FileManager.default.createFile(atPath: dest.path, contents: nil)
        } else if !FileManager.default.fileExists(atPath: dest.path) {
            FileManager.default.createFile(atPath: dest.path, contents: nil)
        }
        guard let input = try? FileHandle(forReadingFrom: source),
              let output = try? FileHandle(forWritingTo: dest) else { return }
        if append { output.seekToEndOfFile() }
        while true {
            let chunk = input.readData(ofLength: 256 * 1024)
            if chunk.isEmpty { break }
            output.write(chunk)
        }
        try? input.close()
        try? output.close()
    }

    private func finishToQuarantine(part: URL, name: String) {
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
        let finding = DlCoreBridge.magicFinding(forName: name, head: head)
        let dest = uniqueQuarantineURL(name: name)
        try? FileManager.default.moveItem(at: part, to: dest)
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
