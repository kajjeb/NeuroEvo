# Moving to the NeuroEvo repo (2026-12-05)

The code used to live in the `NeuroEvo/` subfolder of [kajjeb/Tic-tac-toe](https://github.com/kajjeb/Tic-tac-toe). It now has its own repository, [kajjeb/NeuroEvo](https://github.com/kajjeb/NeuroEvo), with that subfolder as the root. The history of the subfolder came along (`git subtree split --prefix=NeuroEvo`), so `git log` and blame still work. The older sketches, including the original plan in `Artificial Neural Network/ESP32-S3/README.md`, stay in Tic-tac-toe.

Nothing on the boards changes: champions and touch calibration are in NVS on each device, not in the repo.

## Before you start (both machines)
In the old folder, run `git status` and `git log origin/main..HEAD`. Both should show nothing. If there is uncommitted work, copy those files over after cloning.

## Windows PC "Eli"
In a terminal (PowerShell or the VS Code terminal):

```powershell
cd D:\AI\VSCode
git clone https://github.com/kajjeb/NeuroEvo.git
code D:\AI\VSCode\NeuroEvo
```

1. In VS Code, pick the `native` environment and run the tests (flask icon, or `pio test -e native`). Expect 45/45. The first build fills `.pio/` again; the ESP32 toolchain in `%USERPROFILE%\.platformio` is reused, so nothing big downloads.
2. In Claude desktop, allow the new folder `D:\AI\VSCode\NeuroEvo` for the NeuroEvo project when a thread asks.
3. Keep the old `D:\AI\VSCode\Tic-tac-toe\NeuroEvo` until the new one builds, then delete or rename it so you do not edit the wrong copy.

## Steam Deck (inside the `dev` box)
In "Konsole (dev box)" or `distrobox enter dev`:

```bash
cd ~/dev
git clone https://github.com/kajjeb/NeuroEvo.git
code ~/dev/NeuroEvo
```

Point the Konsole launcher at the new folder (both copies, start menu and desktop):

```bash
sed -i 's#/home/deck/dev/Tic-tac-toe/NeuroEvo#/home/deck/dev/NeuroEvo#' \
  ~/.local/share/applications/dev-konsole.desktop ~/Desktop/dev-konsole.desktop
grep Exec ~/.local/share/applications/dev-konsole.desktop
```

Then run T1 from `doc/steam-deck-setup.md` (`pio test -e native`, 45/45) and, in Claude desktop, allow `~/dev/NeuroEvo` for the project. Keep or delete `~/dev/Tic-tac-toe` as you like.

## Visibility
To change whether the repo is public or private: GitHub, the repo, Settings, General, Danger Zone, Change visibility.
