# Step 1g: the Tic Tac Toe Stadium results site, ideas and options

Renamed 2026-12-08: kajjeb named the Project 1 site **Tic Tac Toe Stadium** (repo `kajjeb/tic-tac-toe-stadium`). The "intranet café" idea moves to Project 2's BobNet site.

Status: kajjeb chose option A (GitHub only, no server) on 2026-12-08. Nothing built yet.
Free-tier limits below were checked on the providers' pages in December 2026. They change often, so check again before signing up.

## What the site has to do
- Show tournament results: standings, each game's moves, win percentages, streaks.
- Show "interviews": the winner's journal entry with bravado, written from the nodes' post-tournament reports (step 1f).
- Get new data from the gateway every hour, after each tournament.
- Allow more than two players, and later a pyramid tournament (step 1h).
- Cost nothing, and keep running with nobody looking after it.
- Keep secrets (WiFi password, upload key) out of this public MIT repo.

## The four ways to build it

### A. GitHub only, no server (recommended)
This is how microcontroland works (see [microcontroland-notes.md](microcontroland-notes.md)).
1. After each tournament the gateway joins the router and sends one JSON file to GitHub over HTTPS (the Contents API: one `PUT` request writes one file and makes one commit).
2. A GitHub Action in that repo wakes on the new commit. It updates the index, the standings and the RSS feed, then publishes the site to GitHub Pages.
3. The site is plain HTML and JavaScript that reads those JSON files. No database.

- Cost: free. Pages gives 1 GB per site, a soft limit of 100 GB of traffic a month and 10 builds an hour (builds started by our own Action don't count). Actions minutes are free in public repos.
- Never sleeps, nothing expires. The data is just files, with full history in git.
- Size: about 3 to 5 KB per tournament, so about 100 KB a day and 40 MB a year. Far below 1 GB.
- The catch: a GitHub token lives on the gateway. See "Keeping the upload safe".
- Close to microcontroland, so its ideas carry over: one file per period never changed afterwards, `null` for missing data, facts kept apart from the story.

### B. Cloudflare Worker in front, then GitHub or a small database
The gateway posts to a small script on Cloudflare (a Worker). The script checks a signature, checks the data, and only then writes it to GitHub (as in A) or to Cloudflare's D1 database.
- Free: 100,000 requests a day, 10 ms of CPU per request; D1 5 GB, 100,000 row writes a day (enforced since September 2026). We need 24 uploads a day.
- Gain: the GitHub token stays on Cloudflare, never on the board. A stolen gateway can only send tournament files, which the Worker can reject.
- Cost: a second account and service to learn, and JavaScript code to keep up.
- Good upgrade path from A later, without changing the site.

### C. Supabase (Postgres database with a ready-made web API)
The gateway posts rows straight into a database table; the site reads them with JavaScript.
- Free: 500 MB database. A free project pauses after a week with too little activity (hourly uploads should keep it awake, but Supabase does not promise it).
- Gain: real database queries (per player, per day).
- Cost: the gateway would need a key that can write to the database, and the site a public read key with access rules to set up correctly. One more account. The data is not in git.

### D. Render or Railway (a small always-on web server)
This was the first idea in the original plan.
- Render free: the server sleeps after 15 minutes without traffic and takes about a minute to wake, so each hourly upload would wait or time out. The free Postgres database is deleted 30 days after creation. Traffic included dropped to 5 GB a month in August 2026.
- Railway free: US$5 of usage a month, 1 project, services sleep after 5 to 10 minutes.
- Not recommended: the sleeping and the expiring database work against a site that should run for months on its own.

### Comparison
| | A. GitHub only | B. Worker + GitHub | C. Supabase | D. Render / Railway |
|---|---|---|---|---|
| Monthly cost | 0 | 0 | 0 | 0 (limits) |
| Sleeps or expires | No | No | Pauses if idle a week | Sleeps; Render DB deleted after 30 days |
| Secret on the gateway | GitHub token (one repo only) | Signing key only | Database write key | Server key |
| New accounts | None | Cloudflare | Supabase | Render or Railway |
| Code to keep up | Gateway upload + site + 1 Action | + Worker | + database rules | + server app |
| History | Every file in git | Every file in git (or D1) | In the database | In the database |

## Keeping the upload safe (option A)
- Put site and data in a **separate repo** (`kajjeb/tic-tac-toe-stadium`), not in `kajjeb/NeuroEvo`. The token can then never touch the code.
- Use a **fine-grained personal access token**: access to that one repo only, permission "Contents: read and write", nothing else. It can be set to expire after up to a year, or never.
- The token and the WiFi password go into the gateway's NVS through serial commands (for example `wifi set <ssid> <password>` and `token set <token>`), the same way the nodes take `vary N`. They never appear in the code or in `platformio.ini`.
- If the gateway is lost, delete the token on GitHub; the worst anyone could have done is write files in the site repo, which git can undo.
- HTTPS on the ESP32: the Arduino core ships the root certificate bundle, so no certificate needs copying by hand. A TLS (HTTPS) connection needs roughly 40 to 50 KB of RAM while it runs; the N16R8 has plenty, and so does the Cardputer stand-in (257 KB free). Measure on the board.
- Each upload carries the firmware version and a tournament number, so the Action can ignore duplicates when the gateway retries after a lost answer.

## The data (works for 2 players now and a pyramid later)
One file per tournament, never changed afterwards, for example `data/2026/12/08/14.json`. A first sketch:

```json
{
  "format": 1,
  "firmware": "1.7.0",
  "tournament": 412,
  "start": "2026-12-08T14:00:00Z",
  "end": "2026-12-08T14:11:40Z",
  "kind": "round-robin",
  "players": [
    {"id": "1b88", "name": "vegeta", "fw": "1.4.2", "generation": 18250, "vary": 20},
    {"id": "1024", "name": "goku",   "fw": "1.4.2", "generation": 17990, "vary": 20}
  ],
  "games": [
    {"x": "1b88", "o": "1024", "moves": [4, 0, 8, 2, 1, 7, 6, 3, 5], "result": "draw", "round": 1}
  ],
  "standings": [{"id": "1b88", "won": 6, "drawn": 12, "lost": 2, "missed": 0}],
  "winner": "1b88",
  "reports": [{"id": "1b88", "mood": 72, "streak": 3, "text": null}],
  "story": {"fr": "…", "en": "…"},
  "notes": ["gateway restart: power on"]
}
```
- Players are a list keyed by the node's MAC ending, so a third or tenth node needs no format change.
- `kind` and `round` leave room for the pyramid of step 1h (rounds, byes, who goes up). The bracket rules are still an open question.
- Missing data is `null`, never 0. `notes` explains gaps (restart, lost WiFi, failed upload), as microcontroland does.
- `format` goes up when fields are added; old files keep theirs.
- Facts (`games`, `standings`) and the story (`story`) stay apart, so the stories can be rewritten later from the same facts.

## The interviews
The nodes' post-tournament report (step 1f, protocol v2) gives the facts: wins, streak, mood, maybe a "favourite move". Who writes the sentences?

1. **Sentence bank on the gateway (recommended to start).** Sentences written in advance, in French and English; the results pick which ones are used and a mood score sets the tone (boastful after a streak, sulky after a loss). This is microcontroland's way: no AI service, no cost, works offline, and kajjeb can write the lines himself.
2. **Written by an AI model in the GitHub Action.** The Action sends the facts to a language model and saves the answer. Livelier and never repeats, but it needs a paid API key (kept as a GitHub Actions secret, never on the board) and can invent things that did not happen.
3. **Both:** start with the sentence bank; add the AI writer later as an extra "press review" next to the original, since the facts are kept.

## What the site could look like
kajjeb's choice (2026-12-08): a battle stadium in the spirit of 1990s console monster-battle games, with a live crowd. Our own original art only: no characters, logos or graphics from any existing game.
- **Arena:** a stadium seen from the stands, the 3x3 board drawn on the pitch, the two nodes' banners at each end, a big scoreboard.
- **Live crowd:** stands full of small animated fans that cheer, wave and do a wave after a win; louder for a streak or an upset. Drawn in code (canvas), so it costs nothing to host.
- **Replays:** the last tournament's games play move by move on the pitch, with the announcer's lines (the same voice idea as the gateway's stadium clip).
- **Pages:** Arena (latest tournament), Fighters (one card per node: record, streak, mood, generation, firmware), Interviews (post-match words from the winner, newest first), Archive (every tournament, raw JSON, RSS feed).
- English first, French added as we go.

The "intranet café" look (late-1990s cybercafé, green text, guestbook) moves to Project 2's BobNet site. Its assets and plan are in the [Project 2 repository](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-).

## Proposed order of work (once an option is chosen)
1. Agree on the data format above and write it in `doc/` (data dictionary, like microcontroland's).
2. Create the site repo with a fake data file and the static pages; check it on GitHub Pages.
3. Gateway: WiFi + token setup over serial, saved in NVS; join the router after a tournament, `PUT` the file, go back to ESP-NOW (kajjeb's reference pattern: `WIFI_AP_STA`, `HTTPClient`). Test on the Cardputer stand-in first.
4. Check that ESP-NOW still works after the router join (the gateway moves to the router's channel; nodes already scan 1 to 13).
5. The GitHub Action that builds standings, index and RSS.
6. The interviews, once step 1f's reports exist.

## Questions for kajjeb
- ~~Which option?~~ Decided 2026-12-08: A, GitHub only.
- Site layout decided 2026-12-08: two repos, two sites. Project 1 repo: `tic-tac-toe-stadium`.
- ~~Languages?~~ Decided 2026-12-08: both official languages. Build in English first, add French as we go.
- ~~Interviews?~~ Decided 2026-12-08: sentence bank on the gateway, results and mood pick the lines.
- ~~Upload how often?~~ Decided 2026-12-08: after every tournament. Project 2 may need another pace (ship travel time between stars).

## Project 1 site, then Project 2
GitHub Pages gives each account one "user site" (`kajjeb.github.io`) but any number of "project sites", one per repo (`kajjeb.github.io/<repo>`). So the BobNet site never needs the Stadium site removed.
- **Two repos, two sites (chosen by kajjeb, 2026-12-08).** `tic-tac-toe-stadium` for Project 1 and `bobnet` for Project 2. When Project 1 stops, archive its repo: GitHub keeps the site online, read-only, as a permanent record. Each gateway gets a token for its own repo only. The BobNet site can build on bobiverse-map (CC BY-SA 4.0) without that licence touching the Stadium.
- **One repo with sections** (`/stadium/` and `/bobnet/`): one look and one address, but one token writes both, the CC BY-SA licence would have to be kept apart by folder, and the Stadium files stay mixed in with live work.
- **Optional later:** a small front page at `kajjeb.github.io` linking both sites (and the NeuroEvo repo).
- Data licence: MIT covers code. For the data files, a "free to reuse with credit" licence such as CC BY 4.0 is common; or keep it simply under MIT.

## Sources
- GitHub Pages limits: https://docs.github.com/en/pages/getting-started-with-github-pages/github-pages-limits
- Fine-grained tokens: https://docs.github.com/en/authentication/keeping-your-account-and-data-secure/managing-your-personal-access-tokens
- Cloudflare Workers pricing: https://developers.cloudflare.com/workers/platform/pricing/ and D1 enforcement: https://developers.cloudflare.com/changelog/post/2026-09-01-d1-free-tier-limit-enforcement/
- Supabase pausing: https://supabase.com/kb/faqs/platform/free-project-pausing
- Render free tier: https://render.com/docs/free and the August 2026 plan change: https://jwatte.com/blog/render-com-platform-review/
- Railway free plan: https://docs.railway.com/pricing/free-plan
