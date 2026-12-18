import SwiftUI
import UniformTypeIdentifiers

/// Library: bookmarks (star, search, folders), history (search, clear)
/// and desktop-compatible sync export/import. Private tabs never appear
/// here: they are memory-only and record no history.
struct LibraryView: View {
    @ObservedObject var app: AppState
    let theme: MPTheme
    let currentURL: String
    let currentTitle: String
    let isPrivateTab: Bool
    let open: (String) -> Void

    @State private var section = 0
    @State private var bookmarkSearch = ""
    @State private var historySearch = ""
    @State private var folderFilter: String?
    @State private var note = ""
    @State private var confirmClear: Library.ClearRange?
    @State private var showImporter = false
    @State private var importKind = "html"
    @State private var showExporter = false
    @State private var exportDocument = TextFileDocument(text: "")
    @State private var exportName = "bookmarks.html"
    @State private var exportType: UTType = .html
    @State private var passphrasePrompt: String? // "export" or "import"
    @State private var passphrase = ""
    @State private var pendingSyncText = ""
    @State private var busy = false

    var body: some View {
        NavigationStack {
            VStack(alignment: .leading, spacing: 12) {
                SheetHeader(title: "Library", theme: theme)
                Picker("Section", selection: $section) {
                    Text("Bookmarks").tag(0)
                    Text("History").tag(1)
                    Text("Sync").tag(2)
                }
                .pickerStyle(.segmented)

                if section == 0 { bookmarksSection }
                else if section == 1 { historySection }
                else { syncSection }

                if busy { ProgressView("Working…") }
                if !note.isEmpty { NoteText(text: note, theme: theme) }
                Spacer()
            }
            .padding()
            .background(theme.bg)
        }
        .fileImporter(isPresented: $showImporter,
                      allowedContentTypes: [.html, .plainText, .data]) { result in
            handleImport(result)
        }
        .fileExporter(isPresented: $showExporter, document: exportDocument,
                      contentType: exportType, defaultFilename: exportName) { result in
            if case .failure(let error) = result {
                note = "Export failed: \(error.localizedDescription)"
                app.logError("library export failed")
            } else {
                note = "Exported \(exportName)."
            }
        }
        .sheet(isPresented: Binding(get: { passphrasePrompt != nil },
                                     set: { if !$0 { passphrasePrompt = nil } })) {
            passphraseSheet
        }
        .confirmationDialog("Clear history?", isPresented: Binding(
            get: { confirmClear != nil }, set: { if !$0 { confirmClear = nil } })) {
            Button("Clear", role: .destructive) {
                if let range = confirmClear { clear(range) }
                confirmClear = nil
            }
            Button("Cancel", role: .cancel) { confirmClear = nil }
        } message: {
            Text("Cleared entries are tombstoned, so sync will not bring them back. Bookmarks are kept.")
        }
    }

    // MARK: Bookmarks

    private var bookmarksSection: some View {
        VStack(alignment: .leading, spacing: 10) {
            if isPrivateTab {
                NoteText(text: "This is a private tab. It is memory-only: no history is recorded and it cannot be bookmarked from here.", theme: theme)
            } else {
                Button {
                    let starred = app.library.toggleStar(url: currentURL, title: currentTitle)
                    app.saveLibrary()
                    note = starred ? "Bookmarked." : "Bookmark removed."
                } label: {
                    Label(app.library.isBookmarked(url: currentURL)
                          ? "Remove bookmark for this page" : "Bookmark this page",
                          systemImage: app.library.isBookmarked(url: currentURL)
                          ? "star.fill" : "star")
                        .foregroundColor(theme.accent2)
                }
            }
            TextField("Search bookmarks", text: $bookmarkSearch)
                .textFieldStyle(.roundedBorder)
                .autocapitalization(.none).disableAutocorrection(true)
            if !app.library.folders.isEmpty {
                ScrollView(.horizontal, showsIndicators: false) {
                    HStack {
                        folderChip(nil, label: "All folders")
                        ForEach(app.library.folders, id: \.self) { folder in
                            folderChip(folder, label: folder)
                        }
                    }
                }
            }
            List {
                ForEach(app.library.searchBookmarks(bookmarkSearch, folder: folderFilter)) { bookmark in
                    Button { open(bookmark.url) } label: {
                        VStack(alignment: .leading, spacing: 2) {
                            HStack(spacing: 6) {
                                Image(systemName: "star.fill")
                                    .foregroundColor(theme.accent2).font(.caption)
                                Text(bookmark.title).lineLimit(1)
                            }
                            Text("\(bookmark.folder) · \(bookmark.url)")
                                .font(.caption).foregroundColor(theme.muted).lineLimit(1)
                        }
                    }
                    .swipeActions {
                        Button("Delete", role: .destructive) {
                            app.library.deleteBookmark(id: bookmark.id)
                            app.saveLibrary()
                        }
                    }
                }
            }
            .listStyle(.plain)
            HStack {
                Button {
                    importKind = "html"; showImporter = true
                } label: {
                    Label("Import bookmarks.html", systemImage: "square.and.arrow.down")
                }
                Spacer()
                Button {
                    exportDocument = TextFileDocument(text: app.library.exportBookmarksHTML())
                    exportName = "bookmarks.html"; exportType = .html
                    showExporter = true
                } label: {
                    Label("Export", systemImage: "square.and.arrow.up")
                }
            }
            .foregroundColor(theme.accent2)
        }
    }

    private func folderChip(_ folder: String?, label: String) -> some View {
        Button(label) { folderFilter = folder }
            .font(.caption)
            .padding(.horizontal, 10).padding(.vertical, 5)
            .background(Capsule().fill(folderFilter == folder ? theme.accent : theme.panel))
            .foregroundColor(folderFilter == folder ? .white : theme.text)
            .overlay(Capsule().stroke(theme.border))
    }

    // MARK: History

    private var historySection: some View {
        VStack(alignment: .leading, spacing: 10) {
            NoteText(text: "History is recorded only for normal tabs. Private tabs never appear here.", theme: theme)
            TextField("Search history", text: $historySearch)
                .textFieldStyle(.roundedBorder)
                .autocapitalization(.none).disableAutocorrection(true)
            List {
                ForEach(app.library.searchHistory(historySearch)) { entry in
                    Button { open(entry.url) } label: {
                        VStack(alignment: .leading, spacing: 2) {
                            Text(entry.title).lineLimit(1)
                            Text(entry.url).font(.caption)
                                .foregroundColor(theme.muted).lineLimit(1)
                        }
                    }
                }
            }
            .listStyle(.plain)
            Menu {
                Button("Clear last hour") { confirmClear = .lastHour }
                Button("Clear today") { confirmClear = .today }
                Button("Clear all history", role: .destructive) { confirmClear = .all }
            } label: {
                Label("Clear history", systemImage: "trash")
                    .foregroundColor(theme.accent2)
            }
        }
    }

    private func clear(_ range: Library.ClearRange) {
        let start = Calendar.current.startOfDay(for: Date()).timeIntervalSince1970
        app.library.clearHistory(range, startOfToday: Int64(start))
        app.saveLibrary()
        note = "History cleared."
    }

    // MARK: Sync

    private var syncSection: some View {
        VStack(alignment: .leading, spacing: 12) {
            NoteText(text: "Sync files are encrypted with your passphrase and match the desktop format. Bookmarks, history and deletions merge; the vault and passwords are never included.", theme: theme)
            Button {
                passphrase = ""; passphrasePrompt = "export"
            } label: {
                Label("Export sync file", systemImage: "lock.doc")
            }
            Button {
                importKind = "sync"; showImporter = true
            } label: {
                Label("Import sync file", systemImage: "lock.open")
            }
            NoteText(text: "This phone seals sync files with a phone-sized memory setting. A desktop sync file uses a much larger setting: importing one is attempted, and if it is too heavy for this device it fails with a plain message and changes nothing.", theme: theme)
            Spacer()
        }
        .foregroundColor(theme.accent2)
    }

    private var passphraseSheet: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text(passphrasePrompt == "export" ? "Protect sync file" : "Open sync file")
                .font(.title3.bold())
            SecureField("Passphrase (at least 8 characters)", text: $passphrase)
                .textFieldStyle(.roundedBorder)
            NoteText(text: "There is no recovery: without this passphrase the sync file cannot be opened.", theme: theme)
            HStack {
                Button("Cancel", role: .cancel) { passphrasePrompt = nil }
                Spacer()
                Button(passphrasePrompt == "export" ? "Export" : "Import and merge") {
                    let action = passphrasePrompt
                    passphrasePrompt = nil
                    if action == "export" { exportSync() } else { importSync() }
                }
                .disabled(passphrase.count < 8 || busy)
            }
            Spacer()
        }
        .padding()
        .presentationDetents([.medium])
    }

    private func handleImport(_ result: Result<URL, Error>) {
        guard let file = readPickedFile(result) else {
            note = "Could not read that file."
            app.logError("library import unreadable file")
            return
        }
        if importKind == "sync" {
            pendingSyncText = file.text
            passphrase = ""
            passphrasePrompt = "import"
        } else {
            let parsed = Library.parseBookmarksHTML(file.text)
            let changed = app.library.importBookmarks(parsed)
            app.saveLibrary()
            note = changed == 0
                ? "No web bookmarks found in \(file.name). Only http and https links are imported."
                : "Imported \(changed) bookmarks from \(file.name)."
        }
    }

    private func exportSync() {
        busy = true
        let library = app.library
        let pass = passphrase
        Task.detached(priority: .userInitiated) {
            let result = Result { try SyncCrypto.seal(library: library, passphrase: pass) }
            await MainActor.run {
                busy = false
                switch result {
                case .success(let text):
                    exportDocument = TextFileDocument(text: text)
                    exportName = "mewpaw-sync.txt"; exportType = .plainText
                    showExporter = true
                case .failure(let error):
                    note = (error as? SyncCrypto.SyncError)?.message
                        ?? "Sync export failed."
                    app.logError("sync export failed")
                }
            }
        }
    }

    private func importSync() {
        busy = true
        let text = pendingSyncText
        let pass = passphrase
        Task.detached(priority: .userInitiated) {
            let result = Result { try SyncCrypto.open(text, passphrase: pass) }
            await MainActor.run {
                busy = false
                switch result {
                case .success(let incoming):
                    app.library.merge(incoming)
                    app.saveLibrary()
                    note = "Sync file merged. Bookmarks and history are up to date; deletions were honoured."
                case .failure(let error):
                    note = (error as? SyncCrypto.SyncError)?.message
                        ?? "Sync import failed. Nothing was changed."
                    app.logError("sync import failed")
                }
            }
        }
    }
}
