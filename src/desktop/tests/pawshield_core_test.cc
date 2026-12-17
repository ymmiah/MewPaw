#include "../pawshield_core.h"
#include <cassert>
#include <cstdio>
int main(){
  mewpaw::PawShield p;
  assert(p.ShouldBlock("https://ads.doubleclick.net/x","example.com"));
  assert(p.ShouldBlock("https://tracker.example.net/p","news.site"));
  assert(!p.ShouldBlock("https://example.com/app.js","example.com"));
  assert(!p.ShouldBlock("https://cdn.example.com/a","example.com"));
  assert(!p.ShouldBlock("https://other.com/a","example.com"));
  p.SetTracking("example.com",false);
  assert(!p.ShouldBlock("https://ads.doubleclick.net/x","example.com"));
  assert(p.ShouldBlock("https://ads.doubleclick.net/x","other.site"));
  assert(mewpaw::NormalizeUrl("example.com")=="https://example.com");
  assert(mewpaw::NormalizeUrl("https://x.y/")=="https://x.y/");
  printf("pawshield_core: 9/9 passed blocked=%d allowed=%d\n",p.blocked_count,p.allowed_count);
}
