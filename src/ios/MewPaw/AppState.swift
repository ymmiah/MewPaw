import SwiftUI
import WebKit

/// App-wide state: library, containers, fingerprint settings, user
/// scripts, PIN and the in-app error log. Everything is stored on this
/// device only; private tabs never touch any of it.
final class AppState: ObservableObject {
    @Published var library = Library()
    @Published var containers: [BrowserContainer] = BrowserContainer.builtIns
    @Published var assignments: [String: String] = [:]
    @Published var fingerprintGlobal: FingerprintLevel = .standard
    @Published var fingerprintPerSite: [String: FingerprintLevel] = [:]
    @Published var userScripts: [UserContentScript] = []
    @Published var readingTintOn = false
    @Published var pinHash: String?
    @Published var errorLog = ErrorLog()

    private struct Settings: Codable {
        var containers: [BrowserContainer]
        var assignments: [String: String]
        var fingerprintGlobal: FingerprintLevel
        var fingerprintPerSite: [String: FingerprintLevel]
        var userScripts: [UserContentScript]
        var readingTintOn: Bool
        var pinHash: String?
    }

    private var documentsURL: URL {
        FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
    }
    private var libraryURL: URL { documentsURL.appendingPathComponent("library.txt") }
    private var settingsURL: URL { documentsURL.appendingPathComponent("settings.json") }
    private var errorLogURL: URL { documentsURL.appendingPathComponent("error-log.txt") }

    init() {
        load()
    }

    func load() {
        if let text = try? String(contentsOf: libraryURL, encoding: .utf8),
           let parsed = Library.parse(text) {
            library = parsed
        }
        if let data = try? Data(contentsOf: settingsURL),
           let settings = try? JSONDecoder().decode(Settings.self, from: data) {
            containers = settings.containers.isEmpty
                ? BrowserContainer.builtIns : settings.containers
            assignments = settings.assignments
            fingerprintGlobal = settings.fingerprintGlobal
            fingerprintPerSite = settings.fingerprintPerSite
            userScripts = settings.userScripts
            readingTintOn = settings.readingTintOn
            pinHash = settings.pinHash
        }
        if let text = try? String(contentsOf: errorLogURL, encoding: .utf8) {
            errorLog = ErrorLog.parse(text)
        }
    }

    func saveLibrary() {
        try? library.serialize().write(to: libraryURL, atomically: true, encoding: .utf8)
    }

    func saveSettings() {
        let settings = Settings(containers: containers, assignments: assignments,
                                fingerprintGlobal: fingerprintGlobal,
                                fingerprintPerSite: fingerprintPerSite,
                                userScripts: userScripts,
                                readingTintOn: readingTintOn, pinHash: pinHash)
        if let data = try? JSONEncoder().encode(settings) {
            try? data.write(to: settingsURL, options: [.atomic])
        }
    }

    func logError(_ message: String) {
        errorLog.append(message)
        try? errorLog.text().write(to: errorLogURL, atomically: true, encoding: .utf8)
    }

    // MARK: - Containers and data stores

    func container(id: String) -> BrowserContainer {
        containers.first(where: { $0.id == id }) ?? BrowserContainer.builtIns[0]
    }

    /// Private tabs are memory-only. On iOS 17+ each container has its
    /// own website data store; on iOS 16 there is no per-container
    /// store, so containers share the default store (reduced isolation,
    /// labelled in the Containers panel).
    func dataStore(containerID: String, isPrivate: Bool) -> WKWebsiteDataStore {
        if isPrivate { return .nonPersistent() }
        if containerID == "personal" { return .default() }
        if #available(iOS 17.0, *) {
            if let uuid = UUID(uuidString: container(id: containerID).storeUUID) {
                return WKWebsiteDataStore(forIdentifier: uuid)
            }
        }
        return .default()
    }

    var containerIsolationReduced: Bool {
        if #available(iOS 17.0, *) { return false }
        return true
    }

    func assign(host: String, to containerID: String) {
        assignments[host.lowercased()] = containerID
        saveSettings()
    }

    func unassign(host: String) {
        assignments.removeValue(forKey: host.lowercased())
        saveSettings()
    }

    // MARK: - Shredding

    /// Removes stored website data for one host from a store.
    func shredSite(host: String, containerID: String, completion: @escaping () -> Void) {
        let store = dataStore(containerID: containerID, isPrivate: false)
        let types = WKWebsiteDataStore.allWebsiteDataTypes()
        store.fetchDataRecords(ofTypes: types) { records in
            let matching = records.filter {
                $0.displayName.lowercased() == host.lowercased()
                    || $0.displayName.lowercased().hasSuffix("." + host.lowercased())
            }
            store.removeData(ofTypes: types, for: matching) { completion() }
        }
    }

    /// Removes everything in a container's store and tombstones history
    /// for sites assigned to it, so sync cannot bring them back.
    func shredContainer(id: String, completion: @escaping () -> Void) {
        let store = dataStore(containerID: id, isPrivate: false)
        let types = WKWebsiteDataStore.allWebsiteDataTypes()
        store.removeData(ofTypes: types, modifiedSince: .distantPast) { [weak self] in
            guard let self else { completion(); return }
            let hosts = ContainerLogic.hostsAssigned(to: id, assignments: self.assignments)
            self.library.tombstoneHistory(hosts: hosts)
            self.saveLibrary()
            completion()
        }
    }

    /// New identity: every store, history and session cleared.
    /// Bookmarks and the vault are kept, and that is labelled.
    func newIdentity(completion: @escaping () -> Void) {
        let stores = containers.map { dataStore(containerID: $0.id, isPrivate: false) }
        let types = WKWebsiteDataStore.allWebsiteDataTypes()
        let group = DispatchGroup()
        for store in stores {
            group.enter()
            store.removeData(ofTypes: types, modifiedSince: .distantPast) { group.leave() }
        }
        group.notify(queue: .main) { [weak self] in
            guard let self else { completion(); return }
            self.library.clearHistory(.all, startOfToday: 0)
            self.library.tabs = []
            self.library.activeTab = 0
            self.saveLibrary()
            completion()
        }
    }

    /// Erase all data: stores, files and preferences. The operating
    /// system cannot block deleting the app itself with a PIN; that
    /// limit is labelled where the PIN is set.
    func eraseAll(completion: @escaping () -> Void) {
        newIdentity { [weak self] in
            guard let self else { completion(); return }
            self.library = Library()
            self.containers = BrowserContainer.builtIns
            self.assignments = [:]
            self.fingerprintGlobal = .standard
            self.fingerprintPerSite = [:]
            self.userScripts = []
            self.readingTintOn = false
            self.pinHash = nil
            self.errorLog = ErrorLog()
            for url in [self.libraryURL, self.settingsURL, self.errorLogURL] {
                try? FileManager.default.removeItem(at: url)
            }
            if let bundleID = Bundle.main.bundleIdentifier {
                UserDefaults.standard.removePersistentDomain(forName: bundleID)
            }
            completion()
        }
    }

    // MARK: - Injected scripts

    func userScriptsForTab(isPrivate: Bool) -> [WKUserScript] {
        var scripts: [WKUserScript] = []
        let fingerprint = FingerprintScript.make(global: fingerprintGlobal,
                                                 perSite: fingerprintPerSite)
        scripts.append(WKUserScript(source: fingerprint,
                                    injectionTime: .atDocumentStart,
                                    forMainFrameOnly: false))
        if readingTintOn {
            scripts.append(WKUserScript(
                source: MatchPattern.javaScriptWrapper(
                    pattern: "<all_urls>", code: BuiltInScripts.readingTintCode),
                injectionTime: .atDocumentEnd, forMainFrameOnly: true))
        }
        for script in userScripts where script.enabled {
            if isPrivate && !script.allowInPrivate { continue }
            scripts.append(WKUserScript(
                source: MatchPattern.javaScriptWrapper(
                    pattern: script.matchPattern, code: script.code),
                injectionTime: .atDocumentEnd, forMainFrameOnly: false))
        }
        return scripts
    }

    func fingerprintLevel(forHost host: String?) -> FingerprintLevel {
        guard let host = host?.lowercased() else { return fingerprintGlobal }
        return fingerprintPerSite[host] ?? fingerprintGlobal
    }
}
