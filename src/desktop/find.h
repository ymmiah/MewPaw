// Find-in-page state shared by the desktop shell and CEF Find/StopFinding.
#pragma once
#include <string>

namespace mewpaw {

struct FindSession {
  bool open = false;
  std::string query;
  int match_count = 0;
  int active_match = 0;
};

inline void FindClearResults(FindSession* session) {
  if (!session) return;
  session->match_count = 0;
  session->active_match = 0;
}

inline void FindOpen(FindSession* session) {
  if (!session) return;
  session->open = true;
}

inline void FindClose(FindSession* session) {
  if (!session) return;
  session->open = false;
  session->query.clear();
  FindClearResults(session);
}

inline void FindSetQuery(FindSession* session, const std::string& query) {
  if (!session) return;
  session->query = query;
  if (query.empty()) FindClearResults(session);
}

inline void FindSetResults(FindSession* session, int count, int active) {
  if (!session) return;
  session->match_count = count < 0 ? 0 : count;
  session->active_match = active < 0 ? 0 : active;
}

}  // namespace mewpaw
