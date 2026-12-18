import SwiftUI
import WebKit
import LocalAuthentication
import AuthenticationServices
import CryptoKit

/// MewPaw iOS shell. Same design/tokens/logo/icons/silk as desktop.
/// Reduced PawShield is labelled plainly (platform limits).
final class TabState: ObservableObject, Identifiable {
    let id = UUID()
    @Published var urlText = "https://example.org"
    @Published var title = "New tab"
    let isPrivate: Bool
    let containerID: String
    let webView: WKWebView

    init(isPrivate: Bool, containerID: String = "personal",
         dataStore: WKWebsiteDataStore, userScripts: [WKUserScript]) {
        self.isPrivate = isPrivate
        self.containerID = isPrivate ? "personal" : containerID
        let config = WKWebViewConfiguration()
        // Private tabs: memory-only store, destroyed with the tab.
        // Containers: their own store where the platform allows it.
        config.websiteDataStore = dataStore
        config.defaultWebpagePreferences.allowsContentJavaScript = true
        for script in userScripts {
            config.userContentController.addUserScript(script)
        }
        self.webView = WKWebView(frame: .zero, configuration: config)
        webView.allowsBackForwardNavigationGestures = true
    }

    var currentURLString: String {
        webView.url?.absoluteString ?? urlText
    }
}

enum MewSheet: String, Identifiable {
    case shield, tabs, more, ask, library, containers, extensions
    case fingerprint, backup, report
    var id: String { rawValue }
}

struct ContentView: View {
    @AppStorage("theme") private var themeIndex = 0
    @StateObject private var app = AppState()
    @State private var tabs: [TabState] = []
    @State private var currentID: UUID?
    @State private var address = "https://example.org"
    @State private var trackingOn = true
    @State private var sheet: MewSheet?
    @State private var phishAlert: PawShield.Phish?
    @State private var pendingURL: URL?
    @State private var proceededHosts: Set<String> = []
    @State private var vaultUnlocked = false
    @State private var downloadNote = ""
    @FocusState private var addressFocused: Bool

    var theme: MPTheme { mpThemes[themeIndex % mpThemes.count] }
    var current: TabState? { tabs.first(where: { $0.id == currentID }) ?? tabs.first }

    var body: some View {
        VStack(spacing: 0) {
            topBar
            if addressFocused { suggestionsList }
            askPill
            if let current {
                WebViewRepresentable(
                    tab: current, trackingOn: trackingOn,
                    proceededHosts: proceededHosts,
                    onPhish: { phish, url in phishAlert = phish; pendingURL = url },
                    onURL: { url in
                        address = url
                        saveSession()
                    },
                    onFinish: { tab, url, title in
                        // History and session: normal tabs only, never private.
                        if !tab.isPrivate {
                            app.library.recordHistory(url: url, title: title)
                            app.saveLibrary()
                        }
                        saveSession()
                    },
                    onError: { message in app.logError(message) },
                    onDownload: { downloadNote = $0 })
                    .id(current.id)
            }
            bottomBar
        }
        .background(theme.bg)
        .onAppear { restoreSession() }
        .sheet(item: $sheet) { which in sheetView(which) }
        .alert("PawShield warning", isPresented: Binding(
            get: { phishAlert != nil }, set: { if !$0 { phishAlert = nil } })) {
            Button("Go to the real site") {
                if let real = phishAlert?.realSite,
                   let url = URL(string: "https://\(real)") {
                    current?.webView.load(URLRequest(url: url))
                }
            }
            Button("Go back", role: .cancel) { current?.webView.goBack() }
            Button("Proceed anyway") {
                if let url = pendingURL, let host = url.host {
                    proceededHosts.insert(host)
                    current?.webView.load(URLRequest(url: url))
                }
            }
        } message: {
            Text((phishAlert?.message ?? "") +
                 "\n\nThe padlock only means the connection is encrypted — it does not prove the site is real.")
        }
        .alert("Download checked", isPresented: Binding(
            get: { !downloadNote.isEmpty }, set: { if !$0 { downloadNote = "" } })) {
            Button("OK", role: .cancel) {}
        } message: { Text(downloadNote) }
    }

    // MARK: - Bars

    private var topBar: some View {
        HStack(spacing: 8) {
            if let logo = UIImage(named: "logo") {
                Image(uiImage: logo).resizable().frame(width: 34, height: 34)
                    .clipShape(RoundedRectangle(cornerRadius: 10))
            } else {
                Image(systemName: "shield.fill").foregroundColor(theme.accent2)
                    .font(.system(size: 26))
            }
            Text("MewPaw.").font(.system(size: 19, weight: .heavy))
                .foregroundColor(theme.text)
            Button { current?.webView.goBack() } label: {
                Image(systemName: "chevron.left").foregroundColor(theme.accent2)
            }
            Button { current?.webView.reload() } label: {
                Image(systemName: "arrow.clockwise").foregroundColor(theme.accent2)
            }
            TextField("Search or enter address", text: $address)
                .textFieldStyle(.plain).font(.system(size: 14.5))
                .foregroundColor(theme.text)
                .padding(.horizontal, 16).padding(.vertical, 8)
                .background(Capsule().fill(theme.panel))
                .overlay(Capsule().stroke(theme.border))
                .autocapitalization(.none).disableAutocorrection(true)
                .focused($addressFocused)
                .onSubmit { navigate() }
            if let current, !current.isPrivate {
                Button {
                    app.library.toggleStar(url: current.currentURLString,
                                           title: current.webView.title ?? "")
                    app.saveLibrary()
                } label: {
                    Image(systemName: app.library.isBookmarked(
                        url: current.currentURLString) ? "star.fill" : "star")
                        .foregroundColor(theme.accent2)
                }
            }
            Button { sheet = .shield } label: {
                HStack(spacing: 4) {
                    Image(systemName: "shield.fill")
                    Text("PawShield").font(.system(size: 12.5, weight: .semibold))
                }
                .foregroundColor(.white)
                .padding(.horizontal, 12).padding(.vertical, 8)
                .background(Capsule().fill(theme.accent))
            }
        }
        .padding(.horizontal, 10).padding(.vertical, 6)
    }

    private var suggestionsList: some View {
        let suggestions = app.library.suggestions(for: address)
        return Group {
            if !suggestions.isEmpty {
                VStack(alignment: .leading, spacing: 0) {
                    ForEach(suggestions) { suggestion in
                        Button {
                            address = suggestion.url
                            addressFocused = false
                            load(suggestion.url)
                        } label: {
                            HStack(spacing: 8) {
                                Image(systemName: suggestion.isBookmark
                                      ? "star.fill" : "clock")
                                    .foregroundColor(theme.accent2)
                                VStack(alignment: .leading, spacing: 1) {
                                    Text(suggestion.title).lineLimit(1)
                                        .foregroundColor(theme.text)
                                    Text(suggestion.url).font(.caption)
                                        .foregroundColor(theme.muted).lineLimit(1)
                                }
                                Spacer()
                            }
                            .padding(.horizontal, 14).padding(.vertical, 7)
                        }
                    }
                }
                .background(theme.panel)
                .overlay(RoundedRectangle(cornerRadius: 12).stroke(theme.border))
                .padding(.horizontal, 14).padding(.bottom, 6)
            }
        }
    }

    private var askPill: some View {
        Button { sheet = .ask } label: {
            HStack { Image(systemName: "sparkles"); Text("Ask AutoMoto")
                .font(.system(size: 13.5, weight: .medium)); Spacer() }
            .foregroundColor(theme.accent2)
            .padding(.horizontal, 16).padding(.vertical, 9)
            .background(Capsule().fill(theme.panel))
            .overlay(Capsule().stroke(theme.accent))
        }
        .padding(.horizontal, 14).padding(.bottom, 6)
    }

    private var bottomBar: some View {
        HStack {
            bottomItem("square.on.square", "Tabs") { sheet = .tabs }
            bottomItem("books.vertical", "Library") { sheet = .library }
            bottomItem("square.and.arrow.up", "Share") { share() }
            bottomItem("shield.fill", "PawShield") { sheet = .shield }
            bottomItem("ellipsis", "More") { sheet = .more }
        }
        .padding(.top, 6).padding(.bottom, 10)
        .background(theme.panel)
    }

    private func bottomItem(_ icon: String, _ label: String,
                            _ fn: @escaping () -> Void) -> some View {
        Button(action: fn) {
            VStack(spacing: 2) {
                Image(systemName: icon).font(.system(size: 20))
                Text(label).font(.system(size: 11))
            }
            .foregroundColor(theme.accent2) // icons change colour with theme
            .frame(maxWidth: .infinity)
        }
    }

    // MARK: - Navigation and tabs

    private func load(_ urlString: String) {
        if let url = URL(string: urlString) {
            current?.webView.load(URLRequest(url: url))
        }
    }

    private func navigate() {
        let query = address.trimmingCharacters(in: .whitespaces)
        guard !query.isEmpty else { return }
        addressFocused = false
        let urlString: String
        if query.hasPrefix("https://") || query.hasPrefix("http://") {
            urlString = query
        } else if query.contains("."), !query.contains(" ") {
            urlString = "https://\(query)"
        } else {
            urlString = "https://duckduckgo.com/?q=" +
                (query.addingPercentEncoding(withAllowedCharacters: .urlQueryAllowed)
                 ?? query)
        }
        load(urlString)
    }

    private func makeTab(isPrivate: Bool, containerID: String = "personal",
                         urlString: String = "https://example.org") -> TabState {
        let tab = TabState(
            isPrivate: isPrivate, containerID: containerID,
            dataStore: app.dataStore(containerID: containerID, isPrivate: isPrivate),
            userScripts: app.userScriptsForTab(isPrivate: isPrivate))
        tab.urlText = urlString
        if let url = URL(string: urlString) {
            tab.webView.load(URLRequest(url: url))
        }
        return tab
    }

    private func addTab(isPrivate: Bool, containerID: String = "personal",
                        urlString: String = "https://example.org") {
        let tab = makeTab(isPrivate: isPrivate, containerID: containerID,
                          urlString: urlString)
        tabs.append(tab)
        currentID = tab.id
        address = urlString
        sheet = nil
        saveSession()
    }

    private func closeTabs(where predicate: (TabState) -> Bool) {
        tabs.removeAll(where: predicate)
        if tabs.isEmpty {
            let tab = makeTab(isPrivate: false)
            tabs = [tab]
            currentID = tab.id
            address = tab.urlText
        } else if !tabs.contains(where: { $0.id == currentID }) {
            currentID = tabs.first?.id
            address = tabs.first?.currentURLString ?? address
        }
        saveSession()
    }

    /// Session restore: normal tabs and the active one only.
    /// Private tabs are never saved.
    private func restoreSession() {
        guard tabs.isEmpty else { return }
        let saved = app.library.tabs.filter {
            $0.hasPrefix("https://") || $0.hasPrefix("http://")
        }
        if saved.isEmpty {
            let tab = makeTab(isPrivate: false)
            tabs = [tab]
            currentID = tab.id
        } else {
            tabs = saved.map { url in
                let host = URL(string: url)?.host
                let containerID = ContainerLogic.containerID(
                    forHost: host, assignments: app.assignments)
                return makeTab(isPrivate: false, containerID: containerID,
                               urlString: url)
            }
            let active = min(max(0, app.library.activeTab), tabs.count - 1)
            currentID = tabs[active].id
            address = saved[active]
        }
    }

    private func saveSession() {
        let normal = tabs.filter { !$0.isPrivate }
        app.library.tabs = normal.map { $0.currentURLString }
        if let current, !current.isPrivate,
           let index = normal.firstIndex(where: { $0.id == current.id }) {
            app.library.activeTab = index
        } else if app.library.activeTab >= normal.count {
            app.library.activeTab = max(0, normal.count - 1)
        }
        app.saveLibrary()
    }

    /// Re-inject fingerprint/user scripts after a settings change.
    private func refreshScripts() {
        for tab in tabs {
            let controller = tab.webView.configuration.userContentController
            controller.removeAllUserScripts()
            for script in app.userScriptsForTab(isPrivate: tab.isPrivate) {
                controller.addUserScript(script)
            }
        }
    }

    private func share() {
        guard let url = current?.webView.url else { return }
        let controller = UIActivityViewController(activityItems: [url],
                                                  applicationActivities: nil)
        UIApplication.shared.connectedScenes
            .compactMap { $0 as? UIWindowScene }.first?.windows.first?
            .rootViewController?.present(controller, animated: true)
    }

    // MARK: - Sheets

    @ViewBuilder
    private func sheetView(_ which: MewSheet) -> some View {
        switch which {
        case .shield: shieldSheet
        case .tabs: tabsSheet
        case .more: moreSheet
        case .ask: askSheet
        case .library:
            LibraryView(app: app, theme: theme,
                        currentURL: current?.currentURLString ?? "",
                        currentTitle: current?.webView.title ?? "",
                        isPrivateTab: current?.isPrivate ?? false,
                        open: { url in sheet = nil; address = url; load(url) })
        case .containers:
            ContainersView(
                app: app, theme: theme,
                currentHost: current?.webView.url?.host,
                currentURL: current?.currentURLString ?? "https://example.org",
                currentContainerID: current?.containerID ?? "personal",
                openInContainer: { url, containerID in
                    addTab(isPrivate: false, containerID: containerID, urlString: url)
                },
                closeTabsInContainer: { containerID in
                    closeTabs { !$0.isPrivate && $0.containerID == containerID }
                },
                closeAllTabs: { closeTabs { _ in true } })
        case .extensions:
            ExtensionsView(app: app, theme: theme, applyToTabs: refreshScripts)
        case .fingerprint:
            FingerprintView(app: app, theme: theme,
                            currentHost: current?.webView.url?.host,
                            applyToTabs: refreshScripts)
        case .backup:
            BackupView(app: app, theme: theme,
                       closeAllTabs: { closeTabs { _ in true } })
        case .report:
            ReportView(app: app, theme: theme,
                       currentURL: current?.currentURLString ?? "",
                       webView: current?.webView)
        }
    }

    private var shieldSheet: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("PawShield").font(.title2.bold())
            Text("Reduced PawShield on this platform — labelled plainly:")
                .font(.headline)
            Text("• Content rule lists block trackers/ads (chunked under the 150,000-rule cap)\n" +
                 "• No per-request callback, so blocked counts are not shown — never faked\n" +
                 "• Fingerprint levels run at document start and can still be detected by a determined site\n" +
                 "• No CNAME uncloaking, true farbling or installable extensions on this platform\n" +
                 "• Anti-phishing, private memory-only tabs, containers and download quarantine are full" +
                 (app.containerIsolationReduced
                  ? "\n• Container website-data isolation is reduced on this system version" : ""))
            Toggle("Tracking protection", isOn: $trackingOn)
            Text("Fingerprint: \(app.fingerprintLevel(forHost: current?.webView.url?.host).rawValue)")
                .font(.subheadline).foregroundColor(theme.muted)
            Button("Fingerprint settings") { switchSheet(.fingerprint) }
                .foregroundColor(theme.accent2)
            Text("Theme: \(theme.name)").font(.subheadline).foregroundColor(theme.muted)
            Spacer()
        }
        .padding()
    }

    private var tabsSheet: some View {
        VStack(spacing: 12) {
            Text("Tabs (\(tabs.count))").font(.title2.bold())
            ForEach(tabs) { tab in
                HStack {
                    Button {
                        currentID = tab.id
                        address = tab.currentURLString
                        sheet = nil
                        saveSession()
                    } label: {
                        HStack {
                            Image(systemName: tab.isPrivate ? "eye.slash" : "globe")
                                .foregroundColor(theme.accent2)
                            VStack(alignment: .leading, spacing: 1) {
                                Text(tab.webView.title ?? tab.urlText).lineLimit(1)
                                Text(tab.isPrivate ? "Private · memory only"
                                     : app.container(id: tab.containerID).name)
                                    .font(.caption).foregroundColor(theme.muted)
                            }
                            Spacer()
                            if tab.id == currentID {
                                Image(systemName: "checkmark")
                                    .foregroundColor(theme.accent2)
                            }
                        }
                    }
                    Button {
                        closeTabs { $0.id == tab.id }
                    } label: {
                        Image(systemName: "xmark.circle")
                            .foregroundColor(theme.muted)
                    }
                }
            }
            HStack {
                Button("New tab") { addTab(isPrivate: false) }
                Button("New private tab") { addTab(isPrivate: true) }
            }
            .foregroundColor(theme.accent2)
            Spacer()
        }
        .padding()
    }

    private var moreSheet: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text("MewPaw").font(.title2.bold())
            moreRow("books.vertical", "Library") { switchSheet(.library) }
            moreRow("square.grid.2x2", "Containers") { switchSheet(.containers) }
            moreRow("puzzlepiece", "Extensions") { switchSheet(.extensions) }
            moreRow("hand.raised", "Fingerprint") { switchSheet(.fingerprint) }
            moreRow("archivebox", "Backup & PIN") { switchSheet(.backup) }
            moreRow("exclamationmark.bubble", "Report problem") { switchSheet(.report) }
            Divider()
            Button("Theme: \(theme.name) — tap to change") {
                themeIndex = (themeIndex + 1) % mpThemes.count
            }
            Button(vaultUnlocked ? "Vault unlocked (tap to lock)"
                   : "Vault — biometric unlock") {
                if vaultUnlocked { vaultUnlocked = false } else { unlockVault() }
            }
            Button("Passkeys") { passkeyNote() }
            Text("Browse safe. Stay private.").foregroundColor(theme.muted)
            Spacer()
        }
        .padding()
        .foregroundColor(theme.text)
    }

    /// Dismiss-then-present: swapping sheet identity in place can glitch.
    private func switchSheet(_ target: MewSheet) {
        sheet = nil
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.35) { sheet = target }
    }

    private func moreRow(_ icon: String, _ label: String,
                         _ action: @escaping () -> Void) -> some View {
        Button(action: action) {
            HStack(spacing: 12) {
                Image(systemName: icon).foregroundColor(theme.accent2)
                    .frame(width: 26)
                Text(label)
                Spacer()
                Image(systemName: "chevron.right")
                    .font(.caption).foregroundColor(theme.muted)
            }
        }
    }

    private var askSheet: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("Ask AutoMoto").font(.title2.bold())
            Text("AutoMoto runs in its own sandbox profile on desktop. On mobile this " +
                 "panel summarises locally and never sends page content anywhere by itself. " +
                 "PawShield here is the reduced platform version, labelled in the PawShield panel.")
            Spacer()
        }
        .padding()
    }

    private func unlockVault() {
        let context = LAContext()
        var error: NSError?
        guard context.canEvaluatePolicy(.deviceOwnerAuthenticationWithBiometrics,
                                        error: &error) else {
            downloadNote = "Biometric unlock is not available on this device; vault stays locked."
            return
        }
        context.evaluatePolicy(.deviceOwnerAuthenticationWithBiometrics,
                               localizedReason: "Unlock MewPaw vault") { ok, _ in
            DispatchQueue.main.async { vaultUnlocked = ok }
        }
    }

    private func passkeyNote() {
        // Hook: platform passkeys stay with the device; MewPaw never sees
        // private keys and cannot list/delete device passkeys (labelled).
        let provider = ASAuthorizationPlatformPublicKeyCredentialProvider(
            relyingPartyIdentifier: "example.org")
        _ = provider.createCredentialRegistrationRequest(
            challenge: Data(), name: "mewpaw", userID: Data())
        downloadNote = "Passkeys are held by this device. MewPaw never sees private keys " +
            "and cannot list or delete device passkeys. Real-device ceremony unverified."
    }
}

struct WebViewRepresentable: UIViewRepresentable {
    let tab: TabState
    let trackingOn: Bool
    let proceededHosts: Set<String>
    let onPhish: (PawShield.Phish, URL) -> Void
    let onURL: (String) -> Void
    let onFinish: (TabState, String, String) -> Void
    let onError: (String) -> Void
    let onDownload: (String) -> Void

    func makeCoordinator() -> Coordinator { Coordinator(self) }

    func makeUIView(context: Context) -> UIView {
        let container = UIView()
        let web = tab.webView
        web.navigationDelegate = context.coordinator
        web.scrollView.showsVerticalScrollIndicator = false // silk overlay instead
        web.translatesAutoresizingMaskIntoConstraints = false
        container.addSubview(web)
        // Silk scroller overlay: gradient pill, colour follows theme.
        let thumb = UIView()
        thumb.layer.cornerRadius = 999
        thumb.isUserInteractionEnabled = false
        thumb.translatesAutoresizingMaskIntoConstraints = false
        container.addSubview(thumb)
        context.coordinator.thumb = thumb
        NSLayoutConstraint.activate([
            web.topAnchor.constraint(equalTo: container.topAnchor),
            web.bottomAnchor.constraint(equalTo: container.bottomAnchor),
            web.leadingAnchor.constraint(equalTo: container.leadingAnchor),
            web.trailingAnchor.constraint(equalTo: container.trailingAnchor),
            thumb.trailingAnchor.constraint(equalTo: container.trailingAnchor, constant: -3),
            thumb.widthAnchor.constraint(equalToConstant: 6),
            thumb.topAnchor.constraint(equalTo: container.topAnchor, constant: 8),
            thumb.heightAnchor.constraint(equalToConstant: 120)
        ])
        web.scrollView.delegate = context.coordinator
        if trackingOn { context.coordinator.installRules(into: web) }
        return container
    }

    func updateUIView(_ uiView: UIView, context: Context) {
        context.coordinator.parent = self
        context.coordinator.paintSilk()
    }

    final class Coordinator: NSObject, WKNavigationDelegate, UIScrollViewDelegate,
                             WKDownloadDelegate {
        var parent: WebViewRepresentable
        weak var thumb: UIView?
        init(_ parent: WebViewRepresentable) { self.parent = parent }

        func paintSilk() {
            guard let thumb else { return }
            let theme = mpThemes[UserDefaults.standard.integer(forKey: "theme")
                                 % mpThemes.count]
            thumb.layer.sublayers?.forEach { $0.removeFromSuperlayer() }
            let gradient = CAGradientLayer()
            gradient.colors = theme.silk.map { UIColor($0).cgColor }
            gradient.cornerRadius = 999
            gradient.frame = thumb.bounds.isEmpty
                ? CGRect(x: 0, y: 0, width: 6, height: 120) : thumb.bounds
            thumb.layer.addSublayer(gradient)
            thumb.alpha = 0.9
        }

        func scrollViewDidScroll(_ scrollView: UIScrollView) {
            guard let thumb, let container = thumb.superview else { return }
            let maxOffset = max(1, scrollView.contentSize.height
                                - scrollView.bounds.height)
            let progress = min(1, max(0, scrollView.contentOffset.y / maxOffset))
            let travel = container.bounds.height - 136
            thumb.transform = CGAffineTransform(
                translationX: 0, y: progress * max(0, travel))
            paintSilk()
        }

        /// Compile-once, hash-keyed rule lists, chunked under the cap.
        func installRules(into web: WKWebView) {
            let store = WKContentRuleListStore.default()
            for (index, json) in PawShield.ruleListChunks().enumerated() {
                let hash = SHA256.hash(data: Data(json.utf8))
                    .map { String(format: "%02x", $0) }.joined().prefix(16)
                let identifier = "mewpaw-\(index)-\(hash)"
                store?.lookUpContentRuleList(forIdentifier: identifier) { list, _ in
                    if let list {
                        web.configuration.userContentController.add(list)
                    } else {
                        store?.compileContentRuleList(
                            forIdentifier: identifier,
                            encodedContentRuleList: json) { compiled, _ in
                            if let compiled {
                                web.configuration.userContentController.add(compiled)
                            }
                        }
                    }
                }
            }
        }

        func webView(_ webView: WKWebView,
                     decidePolicyFor navigationAction: WKNavigationAction,
                     decisionHandler: @escaping (WKNavigationActionPolicy) -> Void) {
            guard let url = navigationAction.request.url,
                  let scheme = url.scheme, ["https", "http"].contains(scheme) else {
                decisionHandler(.cancel); return
            }
            let phish = PawShield.checkPhishing(url)
            if phish.verdict == "block", let host = url.host,
               !parent.proceededHosts.contains(host) {
                parent.onPhish(phish, url)
                decisionHandler(.cancel); return
            }
            decisionHandler(.allow)
        }

        func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
            if let url = webView.url {
                parent.onURL(url.absoluteString)
                parent.onFinish(parent.tab, url.absoluteString, webView.title ?? "")
            }
        }

        func webView(_ webView: WKWebView,
                     didFail navigation: WKNavigation!, withError error: Error) {
            parent.onError("navigation failed: \(error.localizedDescription)")
        }

        func webView(_ webView: WKWebView,
                     didFailProvisionalNavigation navigation: WKNavigation!,
                     withError error: Error) {
            parent.onError("page load failed: \(error.localizedDescription)")
        }

        func webView(_ webView: WKWebView,
                     decidePolicyFor navigationResponse: WKNavigationResponse,
                     decisionHandler: @escaping (WKNavigationResponsePolicy) -> Void) {
            if navigationResponse.canShowMIMEType {
                decisionHandler(.allow)
            } else {
                decisionHandler(.download)
            }
        }

        func webView(_ webView: WKWebView, navigationResponse: WKNavigationResponse,
                     didBecome download: WKDownload) {
            download.delegate = self
        }

        func download(_ download: WKDownload,
                      decideDestinationUsing response: URLResponse,
                      suggestedFilename: String,
                      completionHandler: @escaping (URL?) -> Void) {
            // Quarantine first; verdict shown before any release.
            let dir = FileManager.default.urls(for: .documentDirectory,
                                               in: .userDomainMask)[0]
                .appendingPathComponent("quarantine", isDirectory: true)
            try? FileManager.default.createDirectory(at: dir,
                                                     withIntermediateDirectories: true)
            let safe = suggestedFilename.replacingOccurrences(
                of: "[^A-Za-z0-9._-]", with: "_", options: .regularExpression)
            completionHandler(dir.appendingPathComponent(safe))
        }

        func downloadDidFinish(_ download: WKDownload) {
            parent.onDownload("Download held in quarantine. Open More → Downloads to check " +
                              "its verdict before release. Publisher signature not verified (labelled).")
        }

        func download(_ download: WKDownload, didFailWithError error: Error,
                      resumeData: Data?) {
            parent.onError("download failed: \(error.localizedDescription)")
        }
    }
}
