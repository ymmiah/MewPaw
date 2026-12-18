import SwiftUI

/// Containers, fingerprint levels and user content scripts panels.

// MARK: - Containers

struct ContainersView: View {
    @ObservedObject var app: AppState
    let theme: MPTheme
    let currentHost: String?
    let currentURL: String
    let currentContainerID: String
    let openInContainer: (String, String) -> Void // url, containerID
    let closeTabsInContainer: (String) -> Void
    let closeAllTabs: () -> Void

    @State private var note = ""
    @State private var newName = ""
    @State private var newColour = "8B5CF6"
    @State private var newIcon = "square.grid.2x2"
    @State private var confirmShredSite = false
    @State private var confirmShredContainer: BrowserContainer?
    @State private var confirmNewIdentity = false

    private let colours = ["8B5CF6", "2563EB", "059669", "D97706", "DC2626", "0891B2"]
    private let icons = ["square.grid.2x2", "person.fill", "briefcase.fill",
                         "lock.shield.fill", "bag.fill", "gamecontroller.fill",
                         "graduationcap.fill", "heart.fill"]

    var body: some View {
        NavigationStack {
            List {
                Section {
                    NoteText(text: app.containerIsolationReduced
                        ? "Reduced isolation on this system version: containers organise tabs and assignments, but website data shares one store because separate per-container stores need a newer system. Private tabs are still memory-only."
                        : "Each container has its own website data store, so cookies and site data stay separate. Private tabs are memory-only and ignore containers.",
                        theme: theme)
                    if let host = currentHost {
                        Text("Current site: \(host)")
                        Menu("Assign \(host) to…") {
                            ForEach(app.containers) { container in
                                Button(container.name) {
                                    app.assign(host: host, to: container.id)
                                    note = "\(host) assigned to \(container.name)."
                                }
                            }
                            Button("Remove assignment", role: .destructive) {
                                app.unassign(host: host)
                                note = "Assignment removed for \(host)."
                            }
                        }
                        Button("Shred this site's data", role: .destructive) {
                            confirmShredSite = true
                        }
                    }
                }
                Section("Containers") {
                    ForEach(app.containers) { container in
                        VStack(alignment: .leading, spacing: 6) {
                            HStack(spacing: 8) {
                                Image(systemName: container.icon)
                                    .foregroundColor(Color(hexString: container.colourHex))
                                Text(container.name).font(.headline)
                                if container.id == currentContainerID {
                                    Text("current tab").font(.caption)
                                        .foregroundColor(theme.muted)
                                }
                                Spacer()
                            }
                            HStack(spacing: 14) {
                                Button("Open current page here") {
                                    openInContainer(currentURL, container.id)
                                }
                                Button("Shred container", role: .destructive) {
                                    confirmShredContainer = container
                                }
                            }
                            .font(.subheadline)
                        }
                    }
                }
                Section("New container") {
                    TextField("Name", text: $newName)
                        .autocapitalization(.words)
                    HStack {
                        ForEach(colours, id: \.self) { colour in
                            Button {
                                newColour = colour
                            } label: {
                                Circle().fill(Color(hexString: colour))
                                    .frame(width: 26, height: 26)
                                    .overlay(Circle().stroke(
                                        newColour == colour ? theme.text : .clear,
                                        lineWidth: 2))
                            }
                            .buttonStyle(.plain)
                        }
                    }
                    HStack {
                        ForEach(icons, id: \.self) { icon in
                            Button {
                                newIcon = icon
                            } label: {
                                Image(systemName: icon)
                                    .foregroundColor(newIcon == icon
                                                     ? theme.accent2 : theme.muted)
                            }
                            .buttonStyle(.plain)
                        }
                    }
                    Button("Add container") { addContainer() }
                        .disabled(newName.trimmingCharacters(in: .whitespaces).isEmpty)
                }
                if !app.assignments.isEmpty {
                    Section("Site assignments") {
                        ForEach(app.assignments.keys.sorted(), id: \.self) { host in
                            HStack {
                                Text(host)
                                Spacer()
                                Text(app.container(id: app.assignments[host] ?? "personal").name)
                                    .foregroundColor(theme.muted)
                            }
                            .swipeActions {
                                Button("Remove", role: .destructive) {
                                    app.unassign(host: host)
                                }
                            }
                        }
                    }
                }
                Section {
                    Button("New identity", role: .destructive) {
                        confirmNewIdentity = true
                    }
                    NoteText(text: "New identity clears every container's website data, history and the saved session, and closes all tabs. Bookmarks and the vault are kept.", theme: theme)
                    if !note.isEmpty { NoteText(text: note, theme: theme) }
                }
            }
            .navigationTitle("Containers")
        }
        .confirmationDialog("Shred this site?", isPresented: $confirmShredSite) {
            Button("Shred site data", role: .destructive) {
                if let host = currentHost {
                    app.shredSite(host: host, containerID: currentContainerID) {
                        note = "Stored data for \(host) removed from this container."
                    }
                }
            }
            Button("Cancel", role: .cancel) {}
        } message: {
            Text("Cookies and stored data for this site in the current container are removed. You may be signed out there.")
        }
        .confirmationDialog("Shred container?", isPresented: Binding(
            get: { confirmShredContainer != nil },
            set: { if !$0 { confirmShredContainer = nil } })) {
            Button("Shred container", role: .destructive) {
                if let container = confirmShredContainer {
                    closeTabsInContainer(container.id)
                    app.shredContainer(id: container.id) {
                        note = "\(container.name) shredded: website data removed, its tabs closed, assigned-site history tombstoned."
                    }
                }
                confirmShredContainer = nil
            }
            Button("Cancel", role: .cancel) { confirmShredContainer = nil }
        } message: {
            Text("All website data in this container is removed, its tabs close, and history for its assigned sites is tombstoned so sync cannot restore it.")
        }
        .confirmationDialog("Start a new identity?", isPresented: $confirmNewIdentity) {
            Button("New identity", role: .destructive) {
                closeAllTabs()
                app.newIdentity {
                    note = "New identity started. Bookmarks and the vault were kept."
                }
            }
            Button("Cancel", role: .cancel) {}
        } message: {
            Text("Every container's website data, history and the saved session are cleared and all tabs close. Bookmarks and the vault are kept.")
        }
    }

    private func addContainer() {
        let name = newName.trimmingCharacters(in: .whitespaces)
        guard !name.isEmpty else { return }
        app.containers.append(BrowserContainer(
            id: UUID().uuidString.lowercased(), name: name,
            colourHex: newColour, icon: newIcon,
            storeUUID: UUID().uuidString, isBuiltIn: false))
        app.saveSettings()
        newName = ""
        note = "Container \(name) added."
    }
}

// MARK: - Fingerprint

struct FingerprintView: View {
    @ObservedObject var app: AppState
    let theme: MPTheme
    let currentHost: String?
    let applyToTabs: () -> Void

    var body: some View {
        NavigationStack {
            List {
                Section("Everywhere") {
                    ForEach(FingerprintLevel.allCases, id: \.self) { level in
                        levelRow(level, selected: app.fingerprintGlobal == level) {
                            app.fingerprintGlobal = level
                            app.saveSettings()
                            applyToTabs()
                        }
                    }
                }
                if let host = currentHost {
                    Section("This site (\(host))") {
                        Button {
                            app.fingerprintPerSite.removeValue(forKey: host.lowercased())
                            app.saveSettings()
                            applyToTabs()
                        } label: {
                            HStack {
                                Text("Use the everywhere setting")
                                Spacer()
                                if app.fingerprintPerSite[host.lowercased()] == nil {
                                    Image(systemName: "checkmark")
                                        .foregroundColor(theme.accent2)
                                }
                            }
                        }
                        ForEach(FingerprintLevel.allCases, id: \.self) { level in
                            levelRow(level,
                                     selected: app.fingerprintPerSite[host.lowercased()] == level) {
                                app.fingerprintPerSite[host.lowercased()] = level
                                app.saveSettings()
                                applyToTabs()
                            }
                        }
                    }
                }
                Section {
                    NoteText(text: "These protections run at document start, earlier than on desktop. A determined site can still detect that values were changed — that limit is real and is labelled here, not hidden. Reduced PawShield on this platform: content-rule blocking counts are unavailable, so no blocked count is shown or invented.", theme: theme)
                }
            }
            .navigationTitle("Fingerprint")
        }
    }

    private func levelRow(_ level: FingerprintLevel, selected: Bool,
                          action: @escaping () -> Void) -> some View {
        Button(action: action) {
            VStack(alignment: .leading, spacing: 3) {
                HStack {
                    Image(systemName: "hand.raised").foregroundColor(theme.accent2)
                    Text(level.rawValue).font(.headline).foregroundColor(theme.text)
                    Spacer()
                    if selected {
                        Image(systemName: "checkmark").foregroundColor(theme.accent2)
                    }
                }
                Text(level.summary).font(.footnote).foregroundColor(theme.muted)
                    .fixedSize(horizontal: false, vertical: true)
            }
        }
    }
}

// MARK: - Extensions (labelled iOS subset)

struct ExtensionsView: View {
    @ObservedObject var app: AppState
    let theme: MPTheme
    let applyToTabs: () -> Void

    @State private var note = ""
    @State private var showImporter = false
    @State private var pendingName = ""
    @State private var pendingCode = ""
    @State private var pendingPattern = "*://*/*"
    @State private var pendingPrivate = false
    @State private var showConsent = false

    var body: some View {
        NavigationStack {
            List {
                Section {
                    NoteText(text: "Browser extensions cannot be installed on this platform — that is a platform limit, labelled plainly. What MewPaw can do here is run your own content scripts on sites you choose. There is no background running and no extension API; a script runs in the page like page code and never gets vault access.", theme: theme)
                }
                Section("Built in") {
                    Toggle(isOn: Binding(
                        get: { app.readingTintOn },
                        set: { app.readingTintOn = $0; app.saveSettings(); applyToTabs() })) {
                        Label(BuiltInScripts.readingTintName, systemImage: "puzzlepiece")
                            .foregroundColor(theme.accent2)
                    }
                    NoteText(text: "A warm reading tint on every page. Applies to new pages and after reload.", theme: theme)
                }
                Section("Your content scripts") {
                    if app.userScripts.isEmpty {
                        NoteText(text: "None yet. Import a .js file you trust; you will be asked to confirm where it may run before anything is enabled.", theme: theme)
                    }
                    ForEach(app.userScripts) { script in
                        VStack(alignment: .leading, spacing: 4) {
                            HStack {
                                Image(systemName: "puzzlepiece")
                                    .foregroundColor(theme.accent2)
                                Text(script.name).font(.headline)
                                Spacer()
                                Toggle("", isOn: Binding(
                                    get: { script.enabled },
                                    set: { setEnabled(script.id, $0) }))
                                    .labelsHidden()
                            }
                            Text("Runs on \(script.matchPattern)\(script.allowInPrivate ? " · also in private tabs" : " · never in private tabs")")
                                .font(.caption).foregroundColor(theme.muted)
                        }
                        .swipeActions {
                            Button("Remove", role: .destructive) {
                                app.userScripts.removeAll { $0.id == script.id }
                                app.saveSettings()
                                applyToTabs()
                            }
                        }
                    }
                    Button {
                        showImporter = true
                    } label: {
                        Label("Import a .js content script", systemImage: "square.and.arrow.down")
                            .foregroundColor(theme.accent2)
                    }
                }
                if !note.isEmpty {
                    Section { NoteText(text: note, theme: theme) }
                }
            }
            .navigationTitle("Extensions")
        }
        .fileImporter(isPresented: $showImporter,
                      allowedContentTypes: [.plainText, .data]) { result in
            guard let file = readPickedFile(result) else {
                note = "Could not read that file."
                return
            }
            pendingName = file.name
            pendingCode = file.text
            pendingPattern = "*://*/*"
            pendingPrivate = false
            showConsent = true
        }
        .sheet(isPresented: $showConsent) { consentSheet }
    }

    private var consentSheet: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text("Allow this script?").font(.title3.bold())
            Text("\(pendingName) · \(pendingCode.utf8.count) bytes")
                .font(.subheadline).foregroundColor(theme.muted)
            NoteText(text: "A content script can read and change pages it runs on, like the site's own code. It cannot reach the vault or MewPaw settings, has no background running and no extension API. Only allow scripts you trust.", theme: theme)
            TextField("Match pattern, e.g. *://*.example.com/*", text: $pendingPattern)
                .textFieldStyle(.roundedBorder)
                .autocapitalization(.none).disableAutocorrection(true)
            if !MatchPattern.isValid(pattern: pendingPattern) {
                Text("That pattern is not valid. Use *://host/* form or <all_urls>.")
                    .font(.footnote).foregroundColor(.red)
            }
            Toggle("Also run in private tabs", isOn: $pendingPrivate)
            NoteText(text: "Off by default: private tabs stay clean unless you choose otherwise for this script.", theme: theme)
            HStack {
                Button("Cancel", role: .cancel) { showConsent = false }
                Spacer()
                Button("Allow and enable") {
                    app.userScripts.append(UserContentScript(
                        id: UUID().uuidString.lowercased(), name: pendingName,
                        code: pendingCode, matchPattern: pendingPattern,
                        enabled: true, allowInPrivate: pendingPrivate))
                    app.saveSettings()
                    applyToTabs()
                    note = "\(pendingName) enabled for \(pendingPattern). It applies to new pages and after reload."
                    showConsent = false
                }
                .disabled(!MatchPattern.isValid(pattern: pendingPattern))
            }
            Spacer()
        }
        .padding()
        .presentationDetents([.large])
    }

    private func setEnabled(_ id: String, _ enabled: Bool) {
        if let index = app.userScripts.firstIndex(where: { $0.id == id }) {
            app.userScripts[index].enabled = enabled
            app.saveSettings()
            applyToTabs()
        }
    }
}
