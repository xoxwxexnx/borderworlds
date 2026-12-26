# Børderworlds

A native Linux mod manager for **Borderlands 1 (GOTY & GOTY Enhanced)** and **Borderlands 2** built with C++ and Qt Quick.

Works across **all Linux window managers and desktop environments** (Wayland & X11 — GNOME, KDE Plasma, Hyprland, Sway, i3, XFCE, Omarchy, and SteamOS).

## Features

- **Automatic Game & Proton Detection** — Finds Borderlands 2, Borderlands GOTY Enhanced, and Borderlands GOTY Classic across all Steam libraries (plus custom folder overrides in Settings).
- **1-Click Required Binaries** — Automatically downloads and extracts the latest **PythonSDK** (`willow1-mod-manager` / `willow2-mod-manager`) and **OpenBLCMM** from GitHub Releases, and generates exact Steam Proton launch options.
- **In-App Mod Browser & Downloader** — Browse, search, and download directly from:
  - **BL-SDK Mod DB** (Loot Randomizer, Enemy Randomizer, Text Mod Loader, Dialog Skipper, Commander, etc.)
  - **GameBanana** (public API, 1-click download)
  - **Nexus Mods** (direct 1-click download for Premium, plus registered `nxm://` handler for free accounts)
- **Automatic Dependency Resolution** — Automatically queues and installs required binaries (like PythonSDK) and prerequisite mods (like Text Mod Loader) before installing a mod.
- **Live Compatibility Checker** — Detects missing SDK binaries, missing/disabled dependencies, overlapping file conflicts between enabled mods, and Proton prefix issues with 1-click fixes.
- **Isolated Save Profiles** — Keeps each profile's `SaveData` folder and enabled mods completely separate, while preserving an untouched backup of your original saves.
- **Built-in Config Editor & Settings Menu** — Edit `WillowInput.ini`, console keybinds, and mod `settings.json` / `.txt` files right inside the app.

## Quick Install (One Command)

Install the precompiled Linux x86_64 release directly from your terminal (with progress bar & logs):

```bash
curl -fsSL https://raw.githubusercontent.com/xoxwxexnx/borderworlds/master/install.sh | bash
```

Or clone and build from source:

```bash
git clone https://github.com/xoxwxexnx/borderworlds.git
cd borderworlds
./install.sh --from-source
```

`install.sh` automatically detects your distro (`pacman`, `apt`, `dnf`, or `zypper`), ensures Qt6 runtime libraries are installed, downloads the latest precompiled release (or builds from source on non-x86_64 architectures), installs the `.desktop` entry + icon into `~/.local`, and registers `borderworlds` as your `nxm://` handler.

Pass `--prefix=/usr/local` to install system-wide, or `--skip-deps` to skip package manager checks.

## Keyboard Shortcuts

| Key | Action |
|---|---|
| `1`–`6` | Switch views (Installed, Browse, Profiles, Binaries & Checks, Config, Settings) |
| `N` | Create a new isolated save profile |
| `R` | Refresh mod browser / rescan Steam libraries |
| `L` | Launch active game via Steam |
| `?` | Toggle shortcuts help overlay |
| `Q` | Quit Børderworlds |

## Building & Testing

```bash
./bin/build
./bin/test -V
```

## License

MIT — see [LICENSE](LICENSE).
