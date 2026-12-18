# Private search

MewPaw does not run its own web index, and it does not hide that.
Instead the desktop address bar offers a picker of independent
search engines, each labelled with whose index answers and who
receives your query, plus an on-device search that sends nothing
anywhere. Engine names below are functional labels — you cannot
choose who sees a query without being told who they are.

## Who sees your query

| Engine | Method | Index source | Who sees the query |
|---|---|---|---|
| DuckDuckGo (default) | POST | Mostly syndicated (labelled) | DuckDuckGo sees the query and your IP address; because results are mostly syndicated, upstream index providers can also see the query through DuckDuckGo. |
| Mojeek (private-tab default) | GET | Own index | Mojeek sees the query and your IP address. No upstream search provider receives it. |
| Brave Search | GET | Own index | Brave sees the query and your IP address. No upstream search provider receives it; some results may be blended by Brave. |
| Startpage | GET | Proxied major index (labelled) | Startpage sees the query and your IP address and proxies it to a major index, which receives the query text without your IP address attached by Startpage. |
| Qwant | GET | Own + syndicated | Qwant sees the query and your IP address; syndicated providers can also see the query through Qwant. |
| Ecosia | GET | Syndicated + ads | Ecosia sees the query and your IP address; syndicated result and ad providers can also see the query through Ecosia. |
| Marginalia | GET | Own small index | Marginalia sees the query and your IP address. No upstream search provider receives it. Coverage is much narrower. |
| My web (this device) | — | On-device only | Nobody. Only your bookmarks and history are searched; no network request is made. |
| Custom | GET | Your choice | Whoever runs the address you entered sees the query and your IP address. |

Honest limits of this table: it describes where the query is sent,
not what each provider logs or retains — that is governed by each
provider's own policy, which MewPaw cannot verify for you. Your
network provider can always see that you connected to a search
engine (though not the query inside HTTPS). A VPN or Tor would
change the IP-address part; MewPaw deliberately includes neither.

## How it behaves

- **Defaults:** normal tabs use DuckDuckGo; private tabs have a
  **separate** engine setting, defaulting to Mojeek. Changing one
  does not change the other.
- **POST where offered:** DuckDuckGo searches are sent as a POST
  form, so the query stays out of the address bar, the history
  address and the referrer. A GET form exists only as a labelled
  fallback. Every search navigation is sent with no referrer.
- **Suggestions are off by default.** Turning them on sends what
  you type to the engine as you type (labelled in Settings, and
  only for engines that offer a suggestions address). Fetches use
  an isolated context with no human cookies and are debounced.
  **Private tabs never fetch suggestions, even when the setting
  is on.**
- **My web first (on by default):** while you type, your bookmarks
  and history appear above the "Search … for …" entry. Choosing
  My web as the engine shows on-device results in the PawShield
  panel and makes no network request.
- **Bangs:** `!ddg`, `!mojeek`, `!brave`, `!sp`, `!qwant`,
  `!ecosia`, `!marg` and `!my` switch engine for one search;
  `!w` searches Wikipedia and `!gh` searches GitHub. An unknown
  bang is searched as plain text. There is deliberately no bang
  to a tracking-heavy default engine.
- **Custom engine:** your own `https://` template with `%s` where
  the query goes. `http://` is accepted only for localhost /
  loopback (a self-hosted engine on your own machine). Addresses
  with embedded usernames/passwords are refused. An unusable
  custom engine falls back with a visible warning, never silently.
- **Address-bar safety:** typed `javascript:`, `data:`, `file:`
  and similar schemes are searched as plain text, never executed
  or opened. Domains, `localhost`, IP addresses and explicit
  `http(s)://` addresses navigate; anything with spaces or without
  a dot searches.
- **Result clicks:** tracking parameters are stripped and the
  referrer is trimmed to the origin on cross-site navigation, so
  the search query does not leak to result sites through the
  referrer. Anti-phishing checks run on result clicks as on any
  navigation. When a search starts, a toast states which engine
  receives the query.

Settings persist in `mewpaw-settings.txt` as `search_engine`,
`search_private_engine`, `search_suggestions`, `search_myweb_first`,
`search_custom_name` and `search_custom_template`.
