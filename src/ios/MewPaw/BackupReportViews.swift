import SwiftUI
import UIKit
import WebKit

// MARK: - Backup, PIN and erase

struct BackupView: View {
    @ObservedObject var app: AppState
    let theme: MPTheme
    let closeAllTabs: () -> Void

    @State private var note = ""
    @State private var showExporter = false
    @State private var exportDocument = TextFileDocument(text: "")
    @State private var exportName = "bookmarks.html"
    @State private var exportIsHTML = true
    @State private var pinPrompt: String? // set, change, remove, erase
    @State private var pinEntry = ""
    @State private var pinConfirm = ""
    @State private var busy = false

    var body: some View {
        NavigationStack {
            List {
                Section("Backup") {
                    Button {
                        exportDocument = TextFileDocument(
                            text: app.library.exportBookmarksHTML())
                        exportName = "bookmarks.html"; exportIsHTML = true
                        showExporter = true
                    } label: {
                        Label("Export bookmarks.html", systemImage: "star")
                    }
                    Button {
                        exportDocument = TextFileDocument(text: backupBundle())
                        exportName = "mewpaw-backup.txt"; exportIsHTML = false
                        showExporter = true
                    } label: {
                        Label("Export backup bundle", systemImage: "archivebox")
                    }
                    NoteText(text: "The bundle holds bookmarks.html, a JSON copy of bookmarks, history, containers and settings, and a short readme. For an encrypted copy use Library → Sync. Passwords and the vault are never exported.", theme: theme)
                }
                Section("App PIN") {
                    if app.pinHash == nil {
                        Button("Set a PIN") { startPIN("set") }
                        NoteText(text: "Off by default. A PIN (4–16 digits) gates erasing all data inside MewPaw. It cannot stop the operating system deleting the app itself — no app can block that, and that limit is labelled here.", theme: theme)
                    } else {
                        Button("Change PIN") { startPIN("change") }
                        Button("Remove PIN", role: .destructive) { startPIN("remove") }
                        NoteText(text: "A PIN is set. It gates erasing all data inside MewPaw; it cannot block deleting the app from the home screen.", theme: theme)
                    }
                }
                Section {
                    Button("Erase all data", role: .destructive) {
                        if app.pinHash == nil { erase() } else { startPIN("erase") }
                    }
                    NoteText(text: "Erases website data in every container, bookmarks, history, session, containers, scripts, settings, the error log and the PIN, and closes all tabs.", theme: theme)
                    if busy { ProgressView("Working…") }
                    if !note.isEmpty { NoteText(text: note, theme: theme) }
                }
            }
            .navigationTitle("Backup & PIN")
            .foregroundColor(theme.text)
        }
        .fileExporter(isPresented: $showExporter, document: exportDocument,
                      contentType: exportIsHTML ? .html : .plainText,
                      defaultFilename: exportName) { result in
            if case .failure = result {
                note = "Export failed."
                app.logError("backup export failed")
            } else {
                note = "Exported \(exportName)."
            }
        }
        .sheet(isPresented: Binding(get: { pinPrompt != nil },
                                     set: { if !$0 { pinPrompt = nil } })) {
            pinSheet
        }
    }

    private func backupBundle() -> String {
        struct Bundle: Codable {
            var bookmarks: [String]
            var history: [String]
            var containers: [String]
            var assignments: [String: String]
            var fingerprint: String
        }
        let bundle = Bundle(
            bookmarks: app.library.liveBookmarks.map { "\($0.folder)\t\($0.title)\t\($0.url)" },
            history: app.library.liveHistory.map { "\($0.title)\t\($0.url)" },
            containers: app.containers.map { $0.name },
            assignments: app.assignments,
            fingerprint: app.fingerprintGlobal.rawValue)
        let json = (try? JSONEncoder().encode(bundle))
            .flatMap { String(data: $0, encoding: .utf8) } ?? "{}"
        return """
        MewPaw backup bundle
        ====================
        This file contains bookmarks.html, a JSON summary and this readme.
        Passwords and the vault are not included and are never exported.
        For an encrypted, mergeable copy use Library > Sync instead.

        ----- bookmarks.html -----
        \(app.library.exportBookmarksHTML())
        ----- mewpaw-backup.json -----
        \(json)
        """
    }

    private func startPIN(_ action: String) {
        pinEntry = ""; pinConfirm = ""; pinPrompt = action
    }

    private var pinSheet: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text(pinTitle).font(.title3.bold())
            if pinPrompt == "set" || pinPrompt == "change" {
                if pinPrompt == "change" {
                    SecureField("Current PIN", text: $pinConfirm)
                        .keyboardType(.numberPad).textFieldStyle(.roundedBorder)
                }
                SecureField("New PIN (4–16 digits)", text: $pinEntry)
                    .keyboardType(.numberPad).textFieldStyle(.roundedBorder)
            } else {
                SecureField("PIN", text: $pinEntry)
                    .keyboardType(.numberPad).textFieldStyle(.roundedBorder)
            }
            HStack {
                Button("Cancel", role: .cancel) { pinPrompt = nil }
                Spacer()
                Button("Continue") { submitPIN() }
                    .disabled(busy || pinEntry.isEmpty)
            }
            if busy { ProgressView("Checking…") }
            Spacer()
        }
        .padding()
        .presentationDetents([.medium])
    }

    private var pinTitle: String {
        switch pinPrompt {
        case "set": return "Set a PIN"
        case "change": return "Change PIN"
        case "remove": return "Remove PIN"
        case "erase": return "Enter PIN to erase"
        default: return "PIN"
        }
    }

    private func submitPIN() {
        let action = pinPrompt ?? ""
        let entry = pinEntry
        let current = pinConfirm
        let stored = app.pinHash
        busy = true
        Task.detached(priority: .userInitiated) {
            var ok = false
            var newHash: String?
            switch action {
            case "set":
                if PINCrypto.isValidPIN(entry) {
                    newHash = PINCrypto.hash(pin: entry); ok = true
                }
            case "change":
                if let stored, PINCrypto.verify(pin: current, stored: stored),
                   PINCrypto.isValidPIN(entry) {
                    newHash = PINCrypto.hash(pin: entry); ok = true
                }
            case "remove", "erase":
                if let stored { ok = PINCrypto.verify(pin: entry, stored: stored) }
            default:
                break
            }
            await MainActor.run {
                busy = false
                guard ok else {
                    note = action == "set" || action == "change"
                        ? "PIN not changed. Use 4–16 digits, and check the current PIN."
                        : "Wrong PIN. Nothing was changed."
                    pinPrompt = nil
                    return
                }
                pinPrompt = nil
                switch action {
                case "set", "change":
                    app.pinHash = newHash
                    app.saveSettings()
                    note = "PIN saved. It is stored only as a one-way hash."
                case "remove":
                    app.pinHash = nil
                    app.saveSettings()
                    note = "PIN removed."
                case "erase":
                    erase()
                default:
                    break
                }
            }
        }
    }

    private func erase() {
        busy = true
        closeAllTabs()
        app.eraseAll {
            busy = false
            note = "All MewPaw data on this device has been erased."
        }
    }
}

// MARK: - Report a problem

struct ReportView: View {
    @ObservedObject var app: AppState
    let theme: MPTheme
    let currentURL: String
    let webView: WKWebView?

    @State private var title = ""
    @State private var details = ""
    @State private var includeAddress = false
    @State private var includeScreenshot = false
    @State private var consent = false
    @State private var preview = ""
    @State private var screenshotURL: URL?
    @State private var note = ""

    var body: some View {
        NavigationStack {
            Form {
                Section("What happened?") {
                    TextField("Short title", text: $title)
                    TextEditor(text: $details).frame(minHeight: 80)
                }
                Section("Include") {
                    Toggle("Current page address", isOn: $includeAddress)
                    Toggle("Screenshot of the page", isOn: $includeScreenshot)
                    NoteText(text: "Addresses, emails, tokens and device paths are removed from the report unless you switch the address on. A screenshot is saved for you to attach by hand after the form opens; it is never sent by itself.", theme: theme)
                    if includeScreenshot, let screenshotURL {
                        ShareLink(item: screenshotURL) {
                            Label("Share screenshot to attach", systemImage: "photo")
                        }
                    }
                }
                Section("Preview — edit freely") {
                    TextEditor(text: $preview).frame(minHeight: 160)
                        .font(.system(.footnote, design: .monospaced))
                    Button("Refresh preview") { refreshPreview() }
                }
                Section {
                    Toggle("I agree to send this report", isOn: $consent)
                    NoteText(text: "Nothing is sent until you submit the form that opens. MewPaw holds no token and sends nothing by itself. The form is on the MewPaw project page; check the preview before submitting.", theme: theme)
                    Button {
                        submit()
                    } label: {
                        Label("Open prefilled report form",
                              systemImage: "exclamationmark.bubble")
                    }
                    .disabled(!consent || title.trimmingCharacters(in: .whitespaces).isEmpty)
                    Button {
                        UIPasteboard.general.string = preview
                        note = "Report copied. You can paste it anywhere."
                    } label: {
                        Label("Copy report instead", systemImage: "doc.on.doc")
                    }
                    if !note.isEmpty { NoteText(text: note, theme: theme) }
                }
            }
            .navigationTitle("Report problem")
            .onAppear { refreshPreview() }
            .onChange(of: includeAddress) { _ in refreshPreview() }
            .onChange(of: details) { _ in refreshPreview() }
            .onChange(of: includeScreenshot) { on in
                if on { captureScreenshot() } else { screenshotURL = nil }
            }
        }
    }

    private func deviceDescription() -> String {
        var system = utsname()
        uname(&system)
        let machine = withUnsafePointer(to: &system.machine) { pointer in
            pointer.withMemoryRebound(to: CChar.self, capacity: 1) {
                String(cString: $0)
            }
        }
        let version = Bundle.main.infoDictionary?["CFBundleShortVersionString"]
            as? String ?? "unknown"
        return "MewPaw \(version) · \(UIDevice.current.systemName) "
            + "\(UIDevice.current.systemVersion) · \(machine)"
    }

    private func refreshPreview() {
        var body = details
        if includeAddress {
            body += "\n\nCurrent address: \(currentURL)"
        }
        body += "\n\n---\n\(deviceDescription())\n\nIn-app error log (redacted):\n"
        body += app.errorLog.text().isEmpty ? "(empty)" : app.errorLog.text()
        preview = Redactor.redact(body, includeURLs: includeAddress)
    }

    private func captureScreenshot() {
        guard let webView else {
            note = "No page to capture."
            return
        }
        webView.takeSnapshot(with: nil) { image, _ in
            guard let image, let data = image.pngData() else {
                note = "Screenshot failed."
                return
            }
            let url = FileManager.default.temporaryDirectory
                .appendingPathComponent("mewpaw-report-screenshot.png")
            try? data.write(to: url)
            screenshotURL = url
            note = "Screenshot saved. Attach it by hand after the form opens; it is not sent automatically."
        }
    }

    private func submit() {
        let cleanTitle = Redactor.redact(title, includeURLs: includeAddress)
        var body = preview
        if includeScreenshot {
            body += "\n\n(A screenshot was saved on the device to attach by hand.)"
        }
        // Keep the prefilled form within safe URL limits.
        if body.count > 6000 {
            body = String(body.prefix(6000)) + "\n…(truncated; full report copied in the app)"
        }
        var components = URLComponents()
        components.scheme = "https"
        components.host = "github.com"
        components.path = "/ymmiah/MewPaw/issues/new"
        components.queryItems = [
            URLQueryItem(name: "title", value: cleanTitle),
            URLQueryItem(name: "body", value: body)
        ]
        guard let url = components.url else {
            UIPasteboard.general.string = preview
            note = "Could not build the form link, so the report was copied instead."
            return
        }
        UIApplication.shared.open(url)
        note = "Form opened. Nothing is sent until you submit it there."
    }
}
