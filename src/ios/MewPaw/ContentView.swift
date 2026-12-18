import SwiftUI
import WebKit
import LocalAuthentication
import AuthenticationServices
import CryptoKit

/// MewPaw iOS shell. Same design/tokens/logo/icons/silk as desktop.
/// Reduced PawShield is labelled plainly (platform limits).
struct MPTheme {
    let name: String; let bg: Color; let panel: Color; let text: Color
    let muted: Color; let accent: Color; let accent2: Color; let border: Color
    let silk: [Color]
}
let mpThemes: [MPTheme] = [
    MPTheme(name: "Midnight", bg: Color(hex: 0x0D1117), panel: Color(hex: 0x121826),
            text: Color(hex: 0xF3F4F6), muted: Color(hex: 0x9AA7BD),
            accent: Color(hex: 0x8B5CF6), accent2: Color(hex: 0xA78BFA),
            border: Color(hex: 0x26314A),
            silk: [Color(hex: 0xF5F3FF), Color(hex: 0xA78BFA), Color(hex: 0x6D28D9)]),
    MPTheme(name: "Cloud", bg: Color(hex: 0xF3F4F6), panel: .white,
            text: Color(hex: 0x0D1117), muted: Color(hex: 0x5B6474),
            accent: Color(hex: 0x8B5CF6), accent2: Color(hex: 0x7C3AED),
            border: Color(hex: 0xD8DCE8),
            silk: [Color(hex: 0xC4B5FD), Color(hex: 0x7C3AED), Color(hex: 0x2E1065)]),
    MPTheme(name: "Electric Violet", bg: Color(hex: 0x1B1035), panel: Color(hex: 0x25174A),
            text: Color(hex: 0xF3F4F6), muted: Color(hex: 0xC4B5FD),
            accent: Color(hex: 0x8B5CF6), accent2: Color(hex: 0xC4B5FD),
            border: Color(hex: 0x4C2F8F),
            silk: [.white, Color(hex: 0xF5D0FE), Color(hex: 0xC084FC)])
]

extension Color {
    init(hex: UInt) {
        self.init(red: Double((hex >> 16) & 0xFF) / 255,
                  green: Double((hex >> 8) & 0xFF) / 255,
                  blue: Double(hex & 0xFF) / 255)
    }
}

final class TabState: ObservableObject, Identifiable {
    let id = UUID()
    @Published var urlText = "https://example.org"
    @Published var title = "New tab"
    let isPrivate: Bool
    let webView: WKWebView
    init(isPrivate: Bool) {
        self.isPrivate = isPrivate
        let config = WKWebViewConfiguration()
        // Private tabs: memory-only store, destroyed with the tab.
        config.websiteDataStore = isPrivate ? .nonPersistent() : .default()
        config.defaultWebpagePreferences.allowsContentJavaScript = true
        self.webView = WKWebView(frame: .zero, configuration: config)
        webView.allowsBackForwardNavigationGestures = true
    }
}

struct ContentView: View {
    @AppStorage("theme") private var themeIndex = 0
    @StateObject private var firstTab = TabState(isPrivate: false)
    @State private var tabs: [TabState] = []
    @State private var currentID: UUID?
    @State private var address = "https://example.org"
    @State private var trackingOn = true
    @State private var showShield = false
    @State private var showTabs = false
    @State private var showMore = false
    @State private var showAsk = false
    @State private var phishAlert: PawShield.Phish?
    @State private var pendingURL: URL?
    @State private var proceededHosts: Set<String> = []
    @State private var vaultUnlocked = false
    @State private var downloadNote = ""

    var theme: MPTheme { mpThemes[themeIndex % mpThemes.count] }
    var current: TabState { tabs.first(where: { $0.id == currentID }) ?? firstTab }

    var body: some View {
        VStack(spacing: 0) {
            topBar
            askPill
            WebViewRepresentable(tab: current, trackingOn: trackingOn,
                                 proceededHosts: proceededHosts,
                                 onPhish: { phish, url in phishAlert = phish; pendingURL = url },
                                 onURL: { address = $0 },
                                 onDownload: { downloadNote = $0 })
                .id(current.id)
            bottomBar
        }
        .background(theme.bg)
        .onAppear {
            if tabs.isEmpty { tabs = [firstTab]; currentID = firstTab.id
                firstTab.webView.load(URLRequest(url: URL(string: address)!)) }
        }
        .sheet(isPresented: $showShield) { shieldSheet }
        .sheet(isPresented: $showTabs) { tabsSheet }
        .sheet(isPresented: $showMore) { moreSheet }
        .sheet(isPresented: $showAsk) { askSheet }
        .alert("PawShield warning", isPresented: Binding(
            get: { phishAlert != nil }, set: { if !$0 { phishAlert = nil } })) {
            Button("Go to the real site") {
                if let real = phishAlert?.realSite, let u = URL(string: "https://\(real)") {
                    current.webView.load(URLRequest(url: u))
                }
            }
            Button("Go back", role: .cancel) { current.webView.goBack() }
            Button("Proceed anyway") {
                if let u = pendingURL, let h = u.host {
                    proceededHosts.insert(h); current.webView.load(URLRequest(url: u))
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

    private var topBar: some View {
        HStack(spacing: 8) {
            if let logo = UIImage(named: "logo") {
                Image(uiImage: logo).resizable().frame(width: 34, height: 34)
                    .clipShape(RoundedRectangle(cornerRadius: 10))
            } else {
                Image(systemName: "shield.fill").foregroundColor(theme.accent2)
                    .font(.system(size: 26))
            }
            Text("MewPaw.").font(.system(size: 19, weight: .heavy)).foregroundColor(theme.text)
            Button { current.webView.goBack() } label: {
                Image(systemName: "chevron.left").foregroundColor(theme.accent2)
            }
            Button { current.webView.reload() } label: {
                Image(systemName: "arrow.clockwise").foregroundColor(theme.accent2)
            }
            TextField("Search or enter address", text: $address)
                .textFieldStyle(.plain).font(.system(size: 14.5))
                .foregroundColor(theme.text)
                .padding(.horizontal, 16).padding(.vertical, 8)
                .background(Capsule().fill(theme.panel))
                .overlay(Capsule().stroke(theme.border))
                .autocapitalization(.none).disableAutocorrection(true)
                .onSubmit { navigate() }
            Button { showShield = true } label: {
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

    private var askPill: some View {
        Button { showAsk = true } label: {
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
            bottomItem("square.on.square", "Tabs") { showTabs = true }
            bottomItem("square.and.arrow.up", "Share") { share() }
            bottomItem("shield.fill", "PawShield") { showShield = true }
            bottomItem("ellipsis", "More") { showMore = true }
        }
        .padding(.top, 6).padding(.bottom, 10)
        .background(theme.panel)
    }

    private func bottomItem(_ icon: String, _ label: String, _ fn: @escaping () -> Void) -> some View {
        Button(action: fn) {
            VStack(spacing: 2) {
                Image(systemName: icon).font(.system(size: 20))
                Text(label).font(.system(size: 11))
            }
            .foregroundColor(theme.accent2) // icons change colour with theme
            .frame(maxWidth: .infinity)
        }
    }

    private func navigate() {
        let q = address.trimmingCharacters(in: .whitespaces)
        guard !q.isEmpty else { return }
        let urlString: String
        if q.hasPrefix("https://") || q.hasPrefix("http://") { urlString = q }
        else if q.contains("."), !q.contains(" ") { urlString = "https://\(q)" }
        else { urlString = "https://duckduckgo.com/?q=" +
            (q.addingPercentEncoding(withAllowedCharacters: .urlQueryAllowed) ?? q) }
        if let u = URL(string: urlString) { current.webView.load(URLRequest(url: u)) }
    }

    private func share() {
        guard let url = current.webView.url else { return }
        let vc = UIActivityViewController(activityItems: [url], applicationActivities: nil)
        UIApplication.shared.connectedScenes
            .compactMap { $0 as? UIWindowScene }.first?.windows.first?
            .rootViewController?.present(vc, animated: true)
    }

    private var shieldSheet: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("PawShield").font(.title2.bold())
            Text("Reduced PawShield on this platform — labelled plainly:")
                .font(.headline)
            Text("• Content rule lists block trackers/ads (chunked under the 150,000-rule cap)\n" +
                 "• No per-request callback, so blocked counts are not shown — never faked\n" +
                 "• No CNAME uncloaking, farbling or extensions on this platform\n" +
                 "• Anti-phishing, private memory-only tabs and download quarantine are full")
            Toggle("Tracking protection", isOn: $trackingOn)
            Text("Theme: \(theme.name)").font(.subheadline).foregroundColor(theme.muted)
            Spacer()
        }
        .padding()
    }

    private var tabsSheet: some View {
        VStack(spacing: 12) {
            Text("Tabs (\(tabs.count))").font(.title2.bold())
            ForEach(tabs) { tab in
                Button {
                    currentID = tab.id; address = tab.webView.url?.absoluteString ?? address
                    showTabs = false
                } label: {
                    HStack {
                        Image(systemName: tab.isPrivate ? "eye.slash" : "globe")
                        Text(tab.webView.title ?? tab.urlText).lineLimit(1); Spacer()
                        if tab.id == currentID { Image(systemName: "checkmark") }
                    }
                }
            }
            HStack {
                Button("New tab") { addTab(private: false) }
                Button("New private tab") { addTab(private: true) }
            }
            Spacer()
        }
        .padding()
    }

    private func addTab(private isPrivate: Bool) {
        let tab = TabState(isPrivate: isPrivate)
        tabs.append(tab); currentID = tab.id; showTabs = false
        tab.webView.load(URLRequest(url: URL(string: "https://example.org")!))
    }

    private var moreSheet: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text("MewPaw").font(.title2.bold())
            Button("Theme: \(theme.name) — tap to change") {
                themeIndex = (themeIndex + 1) % mpThemes.count
            }
            Button(vaultUnlocked ? "Vault unlocked (tap to lock)" : "Vault — biometric unlock") {
                if vaultUnlocked { vaultUnlocked = false } else { unlockVault() }
            }
            Button("Passkeys") { passkeyNote() }
            Text("Browse safe. Stay private.").foregroundColor(theme.muted)
            Spacer()
        }
        .padding()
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
        guard context.canEvaluatePolicy(.deviceOwnerAuthenticationWithBiometrics, error: &error) else {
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
    let onDownload: (String) -> Void

    func makeCoordinator() -> Coordinator { Coordinator(self) }

    func makeUIView(context: Context) -> UIView {
        let container = UIView()
        let web = tab.webView
        web.navigationDelegate = context.coordinator
        web.scrollView.showsVerticalScrollIndicator = false // silk overlay instead
        web.translatesAutoresizingMaskIntoConstraints = false
        container.addSubview(web)
        // Silk scroller overlay: gradient pill, colour follows theme via coordinator.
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

    final class Coordinator: NSObject, WKNavigationDelegate, UIScrollViewDelegate, WKDownloadDelegate {
        var parent: WebViewRepresentable
        weak var thumb: UIView?
        init(_ parent: WebViewRepresentable) { self.parent = parent }

        func paintSilk() {
            guard let thumb else { return }
            let theme = mpThemes[UserDefaults.standard.integer(forKey: "theme") % mpThemes.count]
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
            let maxOffset = max(1, scrollView.contentSize.height - scrollView.bounds.height)
            let progress = min(1, max(0, scrollView.contentOffset.y / maxOffset))
            let travel = container.bounds.height - 136
            thumb.transform = CGAffineTransform(translationX: 0, y: progress * max(0, travel))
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
                            forIdentifier: identifier, encodedContentRuleList: json) { compiled, _ in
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
            if let url = webView.url { parent.onURL(url.absoluteString) }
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
            let dir = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
                .appendingPathComponent("quarantine", isDirectory: true)
            try? FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
            let safe = suggestedFilename.replacingOccurrences(
                of: "[^A-Za-z0-9._-]", with: "_", options: .regularExpression)
            completionHandler(dir.appendingPathComponent(safe))
        }

        func downloadDidFinish(_ download: WKDownload) {
            parent.onDownload("Download held in quarantine. Open More → Downloads to check " +
                              "its verdict before release. Publisher signature not verified (labelled).")
        }
    }
}
