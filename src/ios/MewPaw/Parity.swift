import Foundation

/// Containers, fingerprint levels, user content scripts, match patterns
/// and report redaction. Pure Foundation so unit tests need no WebKit.

// MARK: - Containers

struct BrowserContainer: Identifiable, Equatable, Codable, Sendable {
    var id: String
    var name: String
    var colourHex: String
    var icon: String
    /// Persisted identifier for this container's website data store.
    /// On iOS 17+ each container gets its own store; on iOS 16 the
    /// platform has no per-container store, which is labelled in-app
    /// as reduced isolation.
    var storeUUID: String
    var isBuiltIn: Bool

    static let builtIns: [BrowserContainer] = [
        BrowserContainer(id: "personal", name: "Personal", colourHex: "8B5CF6",
                         icon: "person.fill",
                         storeUUID: "00000000-0000-4000-8000-000000000001",
                         isBuiltIn: true),
        BrowserContainer(id: "work", name: "Work", colourHex: "2563EB",
                         icon: "briefcase.fill",
                         storeUUID: "00000000-0000-4000-8000-000000000002",
                         isBuiltIn: true),
        BrowserContainer(id: "banking", name: "Banking", colourHex: "059669",
                         icon: "lock.shield.fill",
                         storeUUID: "00000000-0000-4000-8000-000000000003",
                         isBuiltIn: true),
        BrowserContainer(id: "shopping", name: "Shopping", colourHex: "D97706",
                         icon: "bag.fill",
                         storeUUID: "00000000-0000-4000-8000-000000000004",
                         isBuiltIn: true)
    ]
}

enum ContainerLogic {
    /// Which container a host belongs to: longest assigned suffix wins,
    /// otherwise Personal. Private tabs ignore containers entirely.
    static func containerID(forHost host: String?,
                            assignments: [String: String]) -> String {
        guard let host = host?.lowercased(), !host.isEmpty else { return "personal" }
        var best: (host: String, container: String)?
        for (assignedHost, container) in assignments {
            let assigned = assignedHost.lowercased()
            if host == assigned || host.hasSuffix("." + assigned) {
                if best == nil || assigned.count > (best?.host.count ?? 0) {
                    best = (assigned, container)
                }
            }
        }
        return best?.container ?? "personal"
    }

    static func hostsAssigned(to containerID: String,
                              assignments: [String: String]) -> Set<String> {
        Set(assignments.filter { $0.value == containerID }.map { $0.key.lowercased() })
    }
}

// MARK: - Fingerprint levels

enum FingerprintLevel: String, Codable, CaseIterable, Sendable {
    case standard = "Standard"
    case strong = "Strong"
    case maximum = "Maximum"

    var summary: String {
        switch self {
        case .standard:
            return "Normal browser values. Tracking lists still block known trackers."
        case .strong:
            return "Canvas, WebGL and audio answers get small per-site noise; language and hardware values are bucketed; battery and sensor access is reduced."
        case .maximum:
            return "Canvas readback is blocked, time zone reports UTC, pixel ratio is 1, and WebRTC is off. Some sites may break."
        }
    }
}

enum FingerprintScript {
    /// Document-start script. Injection timing here is earlier than on
    /// desktop, but a determined site can still detect these changes —
    /// that limit is labelled in the app, never hidden.
    static func make(global: FingerprintLevel,
                     perSite: [String: FingerprintLevel]) -> String {
        let map = perSite.map { "\"\($0.key.lowercased())\":\"\($0.value.rawValue)\"" }
            .joined(separator: ",")
        return """
        (function(){
        try{
        var perSite={\(map)};
        var host=(location.hostname||"").toLowerCase();
        var level=perSite[host]||"\(global.rawValue)";
        if(level==="Standard"){return;}
        var seed=0; for(var i=0;i<host.length;i++){seed=(seed*31+host.charCodeAt(i))>>>0;}
        function rand(){seed=(seed*1664525+1013904223)>>>0;return seed/4294967296;}
        function def(obj,prop,value){try{Object.defineProperty(obj,prop,{get:function(){return value;},configurable:true});}catch(e){}}
        def(navigator,"language",level==="Maximum"?"en":"en-GB");
        def(navigator,"languages",level==="Maximum"?["en"]:["en-GB","en"]);
        def(navigator,"hardwareConcurrency",level==="Maximum"?2:4);
        def(navigator,"deviceMemory",level==="Maximum"?2:4);
        def(navigator,"maxTouchPoints",5);
        try{delete Navigator.prototype.getBattery;}catch(e){}
        try{if(navigator.getBattery){navigator.getBattery=function(){return Promise.reject(new Error("blocked"));};}}catch(e){}
        try{window.DeviceMotionEvent=undefined;window.DeviceOrientationEvent=undefined;}catch(e){}
        if(level==="Maximum"){
          def(window,"devicePixelRatio",1);
          try{window.RTCPeerConnection=undefined;window.webkitRTCPeerConnection=undefined;}catch(e){}
          try{
            var origResolved=Intl.DateTimeFormat.prototype.resolvedOptions;
            Intl.DateTimeFormat.prototype.resolvedOptions=function(){
              var o=origResolved.call(this); o.timeZone="UTC"; return o;};
            Date.prototype.getTimezoneOffset=function(){return 0;};
          }catch(e){}
          try{
            HTMLCanvasElement.prototype.toDataURL=function(){return "data:,";};
            HTMLCanvasElement.prototype.toBlob=function(cb){if(cb){cb(null);}};
            var origGetContext=HTMLCanvasElement.prototype.getContext;
            HTMLCanvasElement.prototype.getContext=function(type){
              var ctx=origGetContext.apply(this,arguments);
              if(ctx&&(type==="2d")){
                ctx.getImageData=function(x,y,w,h){
                  return new ImageData(w,h);};
              }
              return ctx;};
          }catch(e){}
          return;
        }
        // Strong: small deterministic per-site noise.
        try{
          var origToDataURL=HTMLCanvasElement.prototype.toDataURL;
          HTMLCanvasElement.prototype.toDataURL=function(){
            try{
              var ctx=this.getContext("2d");
              if(ctx&&this.width>0&&this.height>0){
                var img=ctx.getImageData(0,0,this.width,this.height);
                for(var p=0;p<img.data.length;p+=997){
                  img.data[p]=(img.data[p]+(rand()>0.5?1:255))%256;
                }
                ctx.putImageData(img,0,0);
              }
            }catch(e){}
            return origToDataURL.apply(this,arguments);
          };
        }catch(e){}
        try{
          var proto=(window.WebGLRenderingContext||{}).prototype;
          if(proto){
            var origGetParameter=proto.getParameter;
            proto.getParameter=function(param){
              if(param===37445){return "MewPaw";}
              if(param===37446){return "MewPaw Graphics";}
              return origGetParameter.call(this,param);
            };
          }
        }catch(e){}
        try{
          var analyser=(window.AnalyserNode||{}).prototype;
          if(analyser&&analyser.getFloatFrequencyData){
            var origAudio=analyser.getFloatFrequencyData;
            analyser.getFloatFrequencyData=function(array){
              origAudio.call(this,array);
              for(var a=0;a<array.length;a+=17){array[a]+= (rand()-0.5)*0.001;}
            };
          }
        }catch(e){}
        }catch(e){}
        })();
        """
    }
}

// MARK: - User content scripts (the labelled iOS subset of extensions)

struct UserContentScript: Identifiable, Equatable, Codable, Sendable {
    var id: String
    var name: String
    var code: String
    var matchPattern: String
    var enabled: Bool
    var allowInPrivate: Bool
}

enum MatchPattern {
    /// Supports patterns like `*://*.example.com/*`,
    /// `https://example.org/*` and `<all_urls>`.
    static func matches(pattern: String, url: URL) -> Bool {
        let trimmed = pattern.trimmingCharacters(in: .whitespaces)
        if trimmed == "<all_urls>" {
            return url.scheme == "https" || url.scheme == "http"
        }
        guard let schemeEnd = trimmed.range(of: "://") else { return false }
        let scheme = String(trimmed[trimmed.startIndex..<schemeEnd.lowerBound]).lowercased()
        let rest = String(trimmed[schemeEnd.upperBound...])
        guard let slash = rest.firstIndex(of: "/") else { return false }
        let hostPattern = String(rest[rest.startIndex..<slash]).lowercased()
        let pathPattern = String(rest[slash...])

        let urlScheme = (url.scheme ?? "").lowercased()
        if scheme == "*" {
            guard urlScheme == "https" || urlScheme == "http" else { return false }
        } else if scheme != urlScheme {
            return false
        }
        let host = (url.host ?? "").lowercased()
        if hostPattern == "*" {
            // any host
        } else if hostPattern.hasPrefix("*.") {
            let domain = String(hostPattern.dropFirst(2))
            guard host == domain || host.hasSuffix("." + domain) else { return false }
        } else if hostPattern != host {
            return false
        }
        let path = url.path.isEmpty ? "/" : url.path
        if pathPattern == "/*" || pathPattern == "*" { return true }
        if let star = pathPattern.firstIndex(of: "*") {
            let prefix = String(pathPattern[pathPattern.startIndex..<star])
            return path.hasPrefix(prefix)
        }
        return path == pathPattern
    }

    static func isValid(pattern: String) -> Bool {
        let trimmed = pattern.trimmingCharacters(in: .whitespaces)
        if trimmed == "<all_urls>" { return true }
        guard let schemeEnd = trimmed.range(of: "://") else { return false }
        let scheme = String(trimmed[trimmed.startIndex..<schemeEnd.lowerBound]).lowercased()
        guard ["*", "https", "http"].contains(scheme) else { return false }
        let rest = String(trimmed[schemeEnd.upperBound...])
        guard let slash = rest.firstIndex(of: "/") else { return false }
        let host = String(rest[rest.startIndex..<slash])
        return !host.isEmpty && !host.contains(" ")
    }

    /// JavaScript guard so one injected script only runs on matching
    /// sites. The script itself never gets vault access: it runs in the
    /// page, like any page script.
    static func javaScriptWrapper(pattern: String, code: String) -> String {
        let escaped = pattern.replacingOccurrences(of: "\\", with: "\\\\")
            .replacingOccurrences(of: "\"", with: "\\\"")
        return """
        (function(){
        try{
        var pattern="\(escaped)";
        var url=location.href;
        function hostMatches(hp,host){
          if(hp==="*"){return true;}
          if(hp.indexOf("*.")===0){var d=hp.slice(2);
            return host===d||host.slice(-(d.length+1))==="."+d;}
          return hp===host;
        }
        var ok=false;
        if(pattern==="<all_urls>"){ok=true;}
        else{
          var schemeEnd=pattern.indexOf("://");
          if(schemeEnd>0){
            var scheme=pattern.slice(0,schemeEnd);
            var rest=pattern.slice(schemeEnd+3);
            var slash=rest.indexOf("/");
            if(slash>0){
              var hp=rest.slice(0,slash).toLowerCase();
              var pp=rest.slice(slash);
              var schemeOk=(scheme==="*")||(scheme===location.protocol.slice(0,-1));
              var path=location.pathname||"/";
              var pathOk=(pp==="/*"||pp==="*")||
                (pp.indexOf("*")>=0?path.indexOf(pp.slice(0,pp.indexOf("*")))===0:path===pp);
              ok=schemeOk&&hostMatches(hp,(location.hostname||"").toLowerCase())&&pathOk;
            }
          }
        }
        if(ok){
        \(code)
        }
        }catch(e){}
        })();
        """
    }
}

enum BuiltInScripts {
    static let readingTintName = "Reading Tint"
    static let readingTintCode = """
    (function(){
      var style=document.createElement("style");
      style.textContent="html{filter:sepia(0.35) contrast(0.95);}body{line-height:1.6;}";
      (document.head||document.documentElement).appendChild(style);
    })();
    """
}

// MARK: - Error log and redaction

enum Redactor {
    /// Removes addresses (unless the user opted in), emails, tokens and
    /// device paths from text before it can leave the app.
    static func redact(_ text: String, includeURLs: Bool) -> String {
        var out = text
        func replace(_ pattern: String, with replacement: String) {
            if let regex = try? NSRegularExpression(pattern: pattern,
                                                    options: [.caseInsensitive]) {
                out = regex.stringByReplacingMatches(
                    in: out, range: NSRange(out.startIndex..., in: out),
                    withTemplate: replacement)
            }
        }
        if !includeURLs {
            replace("https?://[^\\s\"'<>]+", with: "[address redacted]")
        }
        replace("[A-Z0-9._%+-]+@[A-Z0-9.-]+\\.[A-Z]{2,}", with: "[email redacted]")
        replace("bearer\\s+[A-Za-z0-9._~+/=-]+", with: "Bearer [token redacted]")
        replace("(token|password|secret|api[_-]?key)\\s*[:=]\\s*\\S+",
                with: "$1=[redacted]")
        replace("/(Users|home|var|private|tmp)/[^\\s\"']+", with: "[path redacted]")
        replace("\\b[0-9a-f]{32,}\\b", with: "[token redacted]")
        replace("\\b[A-Za-z0-9+/=_-]{40,}\\b", with: "[token redacted]")
        return out
    }
}

struct ErrorLog: Equatable, Sendable {
    static let maxLines = 200
    var lines: [String] = []

    mutating func append(_ message: String, at date: Date = Date()) {
        let formatter = ISO8601DateFormatter()
        let clean = message.replacingOccurrences(of: "\n", with: " ")
        lines.append("\(formatter.string(from: date)) \(clean)")
        if lines.count > ErrorLog.maxLines {
            lines.removeFirst(lines.count - ErrorLog.maxLines)
        }
    }

    func text() -> String { lines.joined(separator: "\n") }

    static func parse(_ text: String) -> ErrorLog {
        var log = ErrorLog()
        log.lines = text.components(separatedBy: "\n").filter { !$0.isEmpty }
        if log.lines.count > maxLines {
            log.lines.removeFirst(log.lines.count - maxLines)
        }
        return log
    }
}
