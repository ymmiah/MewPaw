// PAW-13 S3: download redirect / SSRF guards. Every hop is checked
// against the private/local/loopback/link-local blocklist, including
// resolved IPs and IPv4-mapped IPv6.
#pragma once
#include "security.h"
#include "../core/security/security_core.h"

#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#endif

namespace mewpaw {

inline bool IsRedirectStatus(int status) {
  return status == 301 || status == 302 || status == 303 || status == 307 ||
         status == 308;
}

inline std::string JoinRedirectUrl(const std::string& current,
                                   const std::string& location) {
  if (location.empty()) return "";
  if (location.rfind("https://", 0) == 0 || location.rfind("http://", 0) == 0)
    return location;
  // Absolute URI with any other scheme (file:, data:, blob:, ...):
  // return it unchanged so DownloadUrlBlocked refuses the scheme.
  // Joining it as a relative path would launder it onto the
  // current origin and the hop check would wave it through.
  {
    size_t i = 0;
    while (i < location.size() &&
           ((location[i] >= 'a' && location[i] <= 'z') ||
            (location[i] >= 'A' && location[i] <= 'Z') ||
            (i > 0 && ((location[i] >= '0' && location[i] <= '9') ||
                       location[i] == '+' || location[i] == '-' ||
                       location[i] == '.'))))
      i++;
    if (i > 0 && i < location.size() && location[i] == ':')
      return location;
  }
  if (location.rfind("//", 0) == 0) {
    auto scheme_end = current.find("://");
    std::string scheme =
        scheme_end == std::string::npos ? "https" : current.substr(0, scheme_end);
    return scheme + ":" + location;
  }
  auto scheme_end = current.find("://");
  if (scheme_end == std::string::npos) return location;
  std::string origin_and_path = current;
  auto q = origin_and_path.find_first_of("?#");
  if (q != std::string::npos) origin_and_path = origin_and_path.substr(0, q);
  if (!location.empty() && location[0] == '/') {
    auto path = origin_and_path.find('/', scheme_end + 3);
    std::string origin = path == std::string::npos
                             ? origin_and_path
                             : origin_and_path.substr(0, path);
    return origin + location;
  }
  auto slash = origin_and_path.find_last_of('/');
  if (slash == std::string::npos || slash < scheme_end + 3)
    return origin_and_path + "/" + location;
  return origin_and_path.substr(0, slash + 1) + location;
}

inline std::string IpToHost(const sockaddr* sa) {
  char buf[INET6_ADDRSTRLEN] = {0};
  if (sa->sa_family == AF_INET) {
    auto* in = reinterpret_cast<const sockaddr_in*>(sa);
    inet_ntop(AF_INET, &in->sin_addr, buf, sizeof buf);
    return buf;
  }
  if (sa->sa_family == AF_INET6) {
    auto* in6 = reinterpret_cast<const sockaddr_in6*>(sa);
    inet_ntop(AF_INET6, &in6->sin6_addr, buf, sizeof buf);
    return buf;
  }
  return "";
}

// Fail closed: no answers, an unparseable answer, or ANY private answer
// blocks. A name that resolves to both public and private addresses is
// a rebinding attempt, not a load-balancing choice.
// NOTE (D8 residual): this vets the guard's own lookup only; CEF
// re-resolves independently, so this does not pin the connection.
// Checked before each hop; DNS rebinding between check and connect
// remains possible until a pinning transport/proxy lands.
inline bool AnyResolvedPrivate(const std::vector<std::string>& ips) {
  if (ips.empty()) return true;
  for (const auto& ip : ips)
    if (ip.empty() || IsPrivateHost(ip) || sec::IsLocalHostExact(ip))
      return true;
  return false;
}

// Fail closed: DNS errors and any private resolved address are blocked.
inline bool ResolvedHostIsPrivate(const std::string& host) {
  if (host.empty()) return true;
  if (IsPrivateHost(host) || sec::IsLocalHostExact(host)) return true;
  addrinfo hints{};
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_ADDRCONFIG;
  addrinfo* res = nullptr;
  int rc = getaddrinfo(host.c_str(), nullptr, &hints, &res);
  if (rc != 0 || !res) return true;
  std::vector<std::string> ips;
  for (auto* p = res; p; p = p->ai_next) ips.push_back(IpToHost(p->ai_addr));
  freeaddrinfo(res);
  return AnyResolvedPrivate(ips);
}

inline bool DownloadUrlBlocked(const std::string& url, bool resolve_dns) {
  if (url.rfind("https://", 0) != 0 && url.rfind("http://", 0) != 0)
    return true;
  if (UrlHostIsPrivate(url) || sec::IsLocalHostExact(UrlRealHost(url)))
    return true;
  if (!resolve_dns) return false;
  return ResolvedHostIsPrivate(UrlRealHost(url));
}

inline bool RedirectHopBlocked(const std::string& current,
                               const std::string& location, bool resolve_dns) {
  std::string next = JoinRedirectUrl(current, location);
  if (next.empty()) return true;
  return DownloadUrlBlocked(next, resolve_dns);
}

}  // namespace mewpaw
