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

    func start(url: URL, name: String) {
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
        let task = session.downloadTask(with: request)
        task.taskDescription = name
        task.resume()
        startLiveActivity(name: name)
    }

    func pauseAll() {
        session.getAllTasks { tasks in
            tasks.forEach { ($0 as? URLSessionDownloadTask)?.cancel(
                byProducingResumeData: { _ in }) }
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
            try? FileManager.default.moveItem(at: location, to: part)
        default: // append validated continuation
            if disk > 0, let handle = try? FileHandle(forWritingTo: part),
               let data = try? Data(contentsOf: location) {
                handle.seekToEndOfFile()
                handle.write(data)
                try? handle.close()
            } else {
                try? FileManager.default.removeItem(at: part)
                try? FileManager.default.moveItem(at: location, to: part)
            }
        }
        if let etag = headers["ETag"] as? String {
            UserDefaults.standard.set(etag, forKey: "dl-etag:\(name)")
        }
        finishToQuarantine(part: part, name: name)
    }

    func urlSession(_ session: URLSession, task: URLSessionTask,
                    didCompleteWithError error: Error?) {
        guard let error else { return }
        let name = task.taskDescription ?? "download"
        onNote?("Download interrupted (\(error.localizedDescription)) — "
                + "resume keeps downloaded bytes for \(name).")
    }

    private func finishToQuarantine(part: URL, name: String) {
        let quarantine = FileManager.default.urls(
            for: .documentDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("quarantine", isDirectory: true)
        try? FileManager.default.createDirectory(
            at: quarantine, withIntermediateDirectories: true)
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
        let dest = quarantine.appendingPathComponent(name)
        try? FileManager.default.removeItem(at: dest)
        try? FileManager.default.moveItem(at: part, to: dest)
        UserDefaults.standard.removeObject(forKey: "dl-done:\(name)")
        onNote?(finding.isEmpty
            ? "\(name) in quarantine — SHA-256 \(String(sha.prefix(12)))…"
            : "\(name) held: \(finding)")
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
