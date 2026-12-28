# Step 1g: the gateway sends tournament results to the site

After every tournament the gateway sends one JSON file to the site repo (`kajjeb/tic-tac-toe-stadium`). GitHub Pages shows it. Chosen design: option A of [results-site-options.md](results-site-options.md), GitHub only, no server.

## Flow
1. The tournament ends, the nodes go back to training (gateway `Phase::Idle`).
2. The gateway joins the router (`WIFI_STA`), gets the time from NTP, and builds the file with `ttreport::Recorder` (lib/TournamentReport).
3. One HTTPS `PUT` to `api.github.com/repos/<repo>/contents/data/YYYY/MM/DD/HH.json` (UTC time of the tournament start). A name already taken (HTTP 422) is retried once as `HHMM.json`.
4. The gateway leaves the router and sets the radio back to the ESP-NOW channel (`GW_CHANNEL`, 1). Nodes may miss a few status reports meanwhile; they carry on alone.
5. In the site repo, a GitHub Action (`.github/workflows/index.yml`) rebuilds `data/index.json` and `data/journal.json`; Pages publishes.
6. If the upload fails (no WiFi, bad token), it is tried again 5 minutes later, 4 tries in all. The report is kept in RAM only: a reboot loses it.

Only the first 20 games are listed move by move; the standings count all of them. Reason: 1000 games with moves is about 75 KB a file, which would fill the 1 GB Pages limit within a year. A file is about 3 KB.

## Setting up the gateway (once, over serial, 115200)
```
:wifi <network name> <password>
:token <fine-grained GitHub token>
:net
```
The lines are saved in the board's NVS and survive reboots. `:repo owner/name` and `:branch name` change the target (defaults: `kajjeb/tic-tac-toe-stadium`, `main`). Lines start with `:` and end with Enter; one-letter commands work as before. `u` sends the waiting report now.

Built-in WiFi name (optional): create `src/gateway/Secrets.h` containing `#define GW_WIFI_SSID "Your Network Name"`. The file is in `.gitignore`, so the name is not published. It can also define `GW_WIFI_PASS` and `GW_GITHUB_TOKEN`; then nothing needs typing on serial. (Never commit this file; it is in `.gitignore`.)

Token: GitHub, Settings, Developer settings, Fine-grained tokens. Only repository `tic-tac-toe-stadium`, permission "Contents: Read and write", nothing else. If the board is lost, delete the token.

## What to look for on the first run
Serial lines starting `[upload]`: `WiFi up on channel N`, `PUT data/...: HTTP 201`, `done; ESP-NOW back on channel 1`. A TLS or HTTP error text follows a failure.

If the upload fails with `TLS error -9984` (certificate verification failed), GitHub has probably moved to a certificate root that `src/gateway/GithubRoots.h` does not hold: add it there. This happened on 2026-12-25, when the Let's Encrypt roots were missing (fixed in gateway 1.9.2).

## Not in this step
- Node `fw` and `vary` are written as `null` (the status message does not carry them).
- `story` is a fixed sentence. `reports` (gateway 1.7.9, step 1f) holds each player's tournament-win streak and the winner's interview; `mood` (gateway 1.7.10, job C) is the player's mood score, -100 to 100, or `null` when the tournament was cut short.
