#!/usr/bin/env bash
set -euo pipefail

REPO="xoxwxexnx/borderworlds"
PREFIX="${PREFIX:-$HOME/.local}"
FROM_SOURCE=0
SKIP_DEPS=0

for arg in "$@"; do
  case "$arg" in
    --prefix=*) PREFIX="${arg#*=}" ;;
    --from-source) FROM_SOURCE=1 ;;
    --skip-deps) SKIP_DEPS=1 ;;
    -h|--help)
      echo "Usage: install.sh [--prefix=/path] [--from-source] [--skip-deps]"
      echo "Installs Børderworlds (Borderlands 1 & 2 Mod Manager) on Linux."
      exit 0
      ;;
  esac
done

LOG_FILE="${TMPDIR:-/tmp}/borderworlds-install.log"
: > "$LOG_FILE"

progress() {
  local pct="$1"
  local label="$2"
  local width=28
  local filled=$(( pct * width / 100 ))
  local empty=$(( width - filled ))
  local bar=""
  for ((i = 0; i < filled; i++)); do bar+="█"; done
  for ((i = 0; i < empty; i++)); do bar+="░"; done
  printf "\r\033[K[%s] %3d%%  %s\n" "$bar" "$pct" "$label"
}

log() {
  local ts
  ts="$(date '+%H:%M:%S')"
  printf "  \033[2m[%s]\033[0m %s\n" "$ts" "$1"
  printf "[%s] %s\n" "$ts" "$1" >> "$LOG_FILE"
}

run_logged() {
  local desc="$1"
  shift
  log "$desc"
  if ! "$@" >> "$LOG_FILE" 2>&1; then
    echo ""
    echo "ERROR: $desc failed. Last 20 lines of $LOG_FILE:" >&2
    tail -n 20 "$LOG_FILE" >&2
    exit 1
  fi
}

apt_update_soft() {
  log "apt-get update"
  # Third-party repos (e.g. expired Spotify/PPA keys) can make apt-get update
  # exit non-zero even when distro repos are fine; warn instead of aborting.
  if ! sudo apt-get update >> "$LOG_FILE" 2>&1; then
    log "Warning: apt-get update reported a third-party repo issue; continuing with install."
  fi
}

echo "Børderworlds Installer (log: $LOG_FILE)"
echo "Target prefix: $PREFIX"
echo ""

progress 10 "Checking system environment"
ARCH="$(uname -m)"
log "Architecture: $ARCH"
log "Display session: ${XDG_SESSION_TYPE:-unknown} (${XDG_CURRENT_DESKTOP:-unknown})"

if ! command -v curl >/dev/null 2>&1; then
  echo "ERROR: curl is required." >&2
  exit 1
fi

install_runtime_deps() {
  if ldconfig -p 2>/dev/null | grep -q "libQt6Quick.so.6" && command -v unzip >/dev/null 2>&1; then
    log "Qt6 Quick runtime & unzip already installed."
    return 0
  fi
  log "Installing Qt6 runtime dependencies..."
  if command -v pacman >/dev/null 2>&1; then
    run_logged "pacman: qt6-base qt6-declarative qt6-svg unzip tar" \
      sudo pacman -S --needed --noconfirm qt6-base qt6-declarative qt6-svg unzip tar
  elif command -v apt-get >/dev/null 2>&1; then
    apt_update_soft
    run_logged "apt-get: Qt6 runtime packages" \
      sudo apt-get install -y qt6-base-dev qt6-declarative-dev qt6-svg-dev qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-templates unzip tar
  elif command -v dnf >/dev/null 2>&1; then
    run_logged "dnf: Qt6 runtime packages" \
      sudo dnf install -y qt6-qtbase qt6-qtdeclarative qt6-qtsvg unzip tar
  elif command -v zypper >/dev/null 2>&1; then
    run_logged "zypper: Qt6 runtime packages" \
      sudo zypper install -y libQt6Quick6 qt6-declarative-imports libQt6Svg6 unzip tar
  else
    log "Warning: Unknown package manager — ensure Qt6 Quick runtime, unzip, and tar are installed."
  fi
}

install_build_deps() {
  if command -v cmake >/dev/null 2>&1 && command -v g++ >/dev/null 2>&1 && command -v git >/dev/null 2>&1; then
    if [ -d /usr/lib/cmake/Qt6Quick ] || [ -d /usr/lib64/cmake/Qt6Quick ] || [ -d /usr/lib/x86_64-linux-gnu/cmake/Qt6Quick ]; then
      log "Qt6 & CMake build dependencies already present."
      return 0
    fi
  fi
  log "Installing Qt6 & CMake build dependencies..."
  if command -v pacman >/dev/null 2>&1; then
    run_logged "pacman: base-devel cmake git qt6" \
      sudo pacman -S --needed --noconfirm base-devel cmake git qt6-base qt6-declarative qt6-svg unzip tar
  elif command -v apt-get >/dev/null 2>&1; then
    apt_update_soft
    run_logged "apt-get: build-essential cmake git qt6-dev" \
      sudo apt-get install -y build-essential cmake git qt6-base-dev qt6-declarative-dev qt6-svg-dev qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-templates unzip tar
  elif command -v dnf >/dev/null 2>&1; then
    run_logged "dnf: gcc-c++ cmake git qt6-devel" \
      sudo dnf install -y gcc-c++ cmake git qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtsvg-devel unzip tar
  elif command -v zypper >/dev/null 2>&1; then
    run_logged "zypper: gcc-c++ cmake git qt6-devel" \
      sudo zypper install -y gcc-c++ cmake git qt6-base-devel qt6-declarative-devel qt6-svg-devel unzip tar
  fi
}

binary_is_compatible() {
  local bin="$1"
  if ldd "$bin" 2>&1 | grep -qE "not found|version \`"; then
    return 1
  fi
  # Verify Qt/glibc symbol binding cleanly offscreen.
  if ! QT_QPA_PLATFORM=offscreen timeout 3s "$bin" --version >/dev/null 2>&1; then
    if ldd -r "$bin" 2>&1 | grep -qE "undefined symbol|not found|version \`"; then
      return 1
    fi
  fi
  return 0
}

TMP_WORK="$(mktemp -d)"
trap 'rm -rf "$TMP_WORK"' EXIT

if [ "$FROM_SOURCE" -eq 0 ] && [ "$ARCH" = "x86_64" ]; then
  progress 25 "Checking runtime dependencies"
  if [ "$SKIP_DEPS" -eq 0 ]; then
    install_runtime_deps
  else
    log "Skipping dependency check (--skip-deps)."
  fi

  RELEASE_URL="https://github.com/${REPO}/releases/latest/download/borderworlds-linux-x86_64.tar.gz"
  ARCHIVE="$TMP_WORK/borderworlds-linux-x86_64.tar.gz"

  progress 45 "Downloading precompiled Børderworlds release"
  log "GET $RELEASE_URL"
  if curl -fL --progress-bar "$RELEASE_URL" -o "$ARCHIVE"; then
    progress 70 "Extracting & verifying release binary"
    run_logged "Extracting tarball into $TMP_WORK/stage" mkdir -p "$TMP_WORK/stage"
    run_logged "tar -xzf borderworlds-linux-x86_64.tar.gz" tar -xzf "$ARCHIVE" -C "$TMP_WORK/stage"

    if binary_is_compatible "$TMP_WORK/stage/bin/borderworlds"; then
      progress 85 "Installing binary, desktop entry, and icon"
      mkdir -p "$PREFIX/bin" "$PREFIX/share/applications" "$PREFIX/share/icons/hicolor/scalable/apps" "$PREFIX/share/licenses/borderworlds"
      run_logged "Installing $PREFIX/bin/borderworlds" install -m 755 "$TMP_WORK/stage/bin/borderworlds" "$PREFIX/bin/borderworlds"
      run_logged "Installing desktop entry" install -m 644 "$TMP_WORK/stage/share/applications/borderworlds.desktop" "$PREFIX/share/applications/borderworlds.desktop"
      run_logged "Installing icon" install -m 644 "$TMP_WORK/stage/share/icons/hicolor/scalable/apps/borderworlds.svg" "$PREFIX/share/icons/hicolor/scalable/apps/borderworlds.svg"
      if [ -f "$TMP_WORK/stage/share/licenses/borderworlds/LICENSE" ]; then
        run_logged "Installing LICENSE" install -m 644 "$TMP_WORK/stage/share/licenses/borderworlds/LICENSE" "$PREFIX/share/licenses/borderworlds/LICENSE"
      fi
    else
      log "Prebuilt binary targets a newer Qt6/glibc than this distro; building natively from source instead."
      FROM_SOURCE=1
    fi
  else
    log "Prebuilt release not reachable; falling back to building from source."
    FROM_SOURCE=1
  fi
fi

if [ "$FROM_SOURCE" -eq 1 ] || [ "$ARCH" != "x86_64" ]; then
  progress 30 "Checking build dependencies"
  if [ "$SKIP_DEPS" -eq 0 ]; then
    install_build_deps
  fi

  SRC_DIR=""
  if [ -f "./CMakeLists.txt" ] && grep -q "project(borderworlds" ./CMakeLists.txt 2>/dev/null; then
    SRC_DIR="$(pwd)"
    log "Building from local checkout: $SRC_DIR"
  else
    progress 45 "Cloning repository"
    SRC_DIR="$TMP_WORK/src"
    run_logged "git clone https://github.com/${REPO}.git" git clone --depth 1 "https://github.com/${REPO}.git" "$SRC_DIR"
  fi

  progress 60 "Configuring CMake"
  run_logged "cmake -B build -DCMAKE_BUILD_TYPE=Release" cmake -S "$SRC_DIR" -B "$SRC_DIR/build" -DCMAKE_BUILD_TYPE=Release

  progress 75 "Compiling Børderworlds"
  run_logged "cmake --build build -j$(nproc)" cmake --build "$SRC_DIR/build" -j"$(nproc)"

  progress 85 "Installing to $PREFIX"
  run_logged "cmake --install build --prefix $PREFIX" cmake --install "$SRC_DIR/build" --prefix "$PREFIX"
fi

progress 95 "Registering nxm:// handler & desktop menu"
DESKTOP_FILE="$PREFIX/share/applications/borderworlds.desktop"
if [ -f "$DESKTOP_FILE" ]; then
  # Use an absolute Exec= path so desktop menus (e.g. Cinnamon/Mint, GNOME, XFCE)
  # show the app even when ~/.local/bin isn't in the graphical session's PATH.
  sed -i "s|^Exec=borderworlds|Exec=$PREFIX/bin/borderworlds|" "$DESKTOP_FILE"
  if ! grep -q "^TryExec=" "$DESKTOP_FILE"; then
    sed -i "/^Exec=/a TryExec=$PREFIX/bin/borderworlds" "$DESKTOP_FILE"
  fi
fi
if command -v xdg-mime >/dev/null 2>&1; then
  run_logged "xdg-mime default borderworlds.desktop x-scheme-handler/nxm" \
    xdg-mime default borderworlds.desktop x-scheme-handler/nxm || true
fi
if command -v update-desktop-database >/dev/null 2>&1 && [ -d "$PREFIX/share/applications" ]; then
  run_logged "update-desktop-database $PREFIX/share/applications" \
    update-desktop-database "$PREFIX/share/applications" || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1 && [ -d "$PREFIX/share/icons/hicolor" ]; then
  run_logged "gtk-update-icon-cache $PREFIX/share/icons/hicolor" \
    gtk-update-icon-cache -f -t "$PREFIX/share/icons/hicolor" || true
fi

progress 100 "Børderworlds installed!"
echo ""
log "Binary:  $PREFIX/bin/borderworlds"
log "Log:     $LOG_FILE"
echo "Launch Børderworlds from your app menu, or run: $PREFIX/bin/borderworlds"
