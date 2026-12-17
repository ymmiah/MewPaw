// PawShield core logic (pure, testable): domain blocking + per-site toggle.
#pragma once
#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <vector>
namespace mewpaw {
inline std::string Lower(std::string s){for(char&c:s)c=tolower((unsigned char)c);return s;}
inline std::string HostOf(const std::string& u){auto p=u.find("://");if(p==std::string::npos)return "";auto s=u.substr(p+3);auto e=s.find_first_of("/: ?#");return Lower(s.substr(0,e));}
inline bool HostMatches(const std::string& host,const std::string& domain){
  return host==domain || (host.size()>domain.size() &&
    host.compare(host.size()-domain.size(),domain.size(),domain)==0 &&
    host[host.size()-domain.size()-1]=='.');}
struct PawShield {
  // Built-in starter list; full list fetching is the next layer.
  std::vector<std::string> blocked_domains = {
    "doubleclick.net","googlesyndication.com","googleadservices.com",
    "ads.example.net","tracker.example.net","scorecardresearch.com",
    "quantserve.com","amazon-adsystem.com","taboola.com","outbrain.com"};
  std::map<std::string,bool> site_tracking; // host -> enabled (default true)
  int blocked_count=0, allowed_count=0;
  int analytics_count=0, advertising_count=0, thirdparty_count=0;
  bool TrackingEnabledFor(const std::string& site) const {
    auto it=site_tracking.find(site); return it==site_tracking.end()||it->second;}
  void SetTracking(const std::string& site,bool on){site_tracking[site]=on;}
  bool ShouldBlock(const std::string& url,const std::string& top_site){
    std::string host=HostOf(url);
    if(host.empty()||host==top_site||HostMatches(host,top_site)){allowed_count++;return false;}
    if(!TrackingEnabledFor(top_site)){allowed_count++;return false;}
    for(auto&d:blocked_domains) if(HostMatches(host,d)){blocked_count++;
      if(d.find("scorecard")!=std::string::npos||d.find("quantserve")!=std::string::npos)analytics_count++;
      else if(d.find("ads")!=std::string::npos||d.find("doubleclick")!=std::string::npos||d.find("taboola")!=std::string::npos||d.find("outbrain")!=std::string::npos)advertising_count++;
      else thirdparty_count++;
      return true;}
    allowed_count++; return false;}
};
inline std::string NormalizeUrl(std::string u){
  while(!u.empty()&&isspace((unsigned char)u.front()))u.erase(u.begin());
  while(!u.empty()&&isspace((unsigned char)u.back()))u.pop_back();
  if(u.empty())return "about:blank";
  if(u.find("://")==std::string::npos){
    if(u.find('.')!=std::string::npos&&u.find(' ')==std::string::npos) return "https://"+u;
    return "https://search.example/?q="+u;}
  return u;}
}  // namespace mewpaw
