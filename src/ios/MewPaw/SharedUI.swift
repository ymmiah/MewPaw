import SwiftUI
import UniformTypeIdentifiers

/// Shared theme tokens (same three themes as desktop) and small helpers.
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

    init(hexString: String) {
        var value: UInt64 = 0
        Scanner(string: hexString).scanHexInt64(&value)
        self.init(hex: UInt(value & 0xFF_FFFF))
    }
}

/// Plain-text file for the system file exporter (bookmarks, sync, backup).
struct TextFileDocument: FileDocument {
    static var readableContentTypes: [UTType] { [.plainText, .html, .data] }
    var text: String

    init(text: String) { self.text = text }

    init(configuration: ReadConfiguration) throws {
        if let data = configuration.file.regularFileContents {
            text = String(data: data, encoding: .utf8) ?? ""
        } else {
            text = ""
        }
    }

    func fileWrapper(configuration: WriteConfiguration) throws -> FileWrapper {
        FileWrapper(regularFileWithContents: Data(text.utf8))
    }
}

/// Reads a file picked with the system file importer.
func readPickedFile(_ result: Result<URL, Error>) -> (name: String, text: String)? {
    guard case .success(let url) = result else { return nil }
    let scoped = url.startAccessingSecurityScopedResource()
    defer { if scoped { url.stopAccessingSecurityScopedResource() } }
    guard let data = try? Data(contentsOf: url),
          let text = String(data: data, encoding: .utf8) else { return nil }
    return (url.lastPathComponent, text)
}

struct SheetHeader: View {
    let title: String
    let theme: MPTheme
    var body: some View {
        HStack(spacing: 8) {
            Image(systemName: "shield.fill").foregroundColor(theme.accent2)
            Text(title).font(.title2.bold()).foregroundColor(theme.text)
            Spacer()
        }
    }
}

struct NoteText: View {
    let text: String
    let theme: MPTheme
    var body: some View {
        Text(text).font(.footnote).foregroundColor(theme.muted)
            .fixedSize(horizontal: false, vertical: true)
    }
}
