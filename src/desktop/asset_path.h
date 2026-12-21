// PAW-15 M1: bundled-asset path helpers extracted from main.cc.
// Search stays inside the install/bundle tree, never the working
// directory, so a prepared folder cannot supply a fake shell.
#pragma once
#include <fstream>
#include <string>
#include <vector>

namespace mewpaw {
namespace asset {

inline bool FileExists(const std::string& p) {
  std::ifstream f(p);
  return f.good();
}

inline std::vector<std::string> SearchDirs(const std::string& exe_dir) {
  return {exe_dir,
          exe_dir + "/assets",
          exe_dir + "/../Resources",
          exe_dir + "/../src/desktop",
          exe_dir + "/../../src/desktop",
          exe_dir + "/../../app/assets"};
}

inline std::string FindInDirs(const std::vector<std::string>& dirs,
                              const std::string& name) {
  for (auto& d : dirs) {
    std::string p = d + "/" + name;
    if (FileExists(p)) return p;
  }
  return name;
}

inline bool IsAbsolutePath(const std::string& path) {
  if (path.empty()) return false;
  if (path[0] == '/' || path[0] == '\\') return true;
#ifdef _WIN32
  if (path.size() > 2 && ((path[0] >= 'A' && path[0] <= 'Z') ||
                          (path[0] >= 'a' && path[0] <= 'z')) &&
      path[1] == ':')
    return true;
#endif
  return false;
}

inline std::string Absolutize(const std::string& path,
                              const std::string& exe_dir,
                              const std::string& cwd) {
  if (IsAbsolutePath(path)) return path;
#ifdef _WIN32
  (void)cwd;
  return exe_dir + "/" + path;
#else
  (void)exe_dir;
  if (!cwd.empty()) return cwd + "/" + path;
  return path;
#endif
}

inline std::string FileUrl(const std::string& abs_path) {
  std::string out = "file://";
  for (char c : abs_path) out += (c == '\\' ? '/' : c);
  return out;
}

inline std::string SiblingFile(const std::string& path,
                               const std::string& name) {
  auto slash = path.find_last_of("/\\");
  if (slash == std::string::npos) return name;
  return path.substr(0, slash + 1) + name;
}

}  // namespace asset
}  // namespace mewpaw
