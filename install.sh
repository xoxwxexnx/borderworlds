#!/usr/bin/env bash
set -euo pipefail

PREFIX="${PREFIX:-$HOME/.local}"
SKIP_DEPS=0

for arg in "$@"; do
  case "$arg" in
    --prefix=*) PREFIX="${arg#*=}" ;;
    --skip-deps) SKIP_DEPS=1 ;;
    -h|--help)
      echo "Usage: ./install.sh [--prefix=/path] [--skip-deps]"
      echo "Builds and installs Børderworlds (Borderlands 1 & 2 Mod Manager) for Linux."
      exit 0
      ;;
  esac
done

echo "==> Installing Børderworlds to $PREFIX"

install_deps() {
  if command -v cmake >/dev/null && command -v g++ >/dev/null && command -v unzip >/dev/null; then
    if pkg-config --exists Qt6Quick 2>/dev/null || [ -d /usr/lib/cmake/Qt6Quick ] || [ -d /usr/lib64/cmake/Qt6Quick ] || [ -d /usr/lib/x86_64-linux-gnu/cmake/Qt6Quick ]; then
      echo "==> Build dependencies already present."
      return 0
    fi
  fi

  echo "==> Installing Qt6 & CMake build dependencies..."
  if command -v pacman >/dev/null; then
    sudo pacman -S --needed --noconfirm base-devel cmake qt6-base qt6-declarative qt6-svg unzip tar
  elif command -v apt-get >/dev/null; then
    sudo apt-get update
    sudo apt-get install -y build-essential cmake qt6-base-dev qt6-declarative-dev qt6-svg-dev qml6-module-qtquick-controls qml6-module-qtquick-layouts unzip tar
  elif command -v dnf >/dev/null; then
    sudo dnf install -y gcc-c++ cmake qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtsvg-devel unzip tar
  elif command -v zypper >/dev/null; then
    sudo zypper install -y gcc-c++ cmake qt6-base-devel qt6-declarative-devel qt6-svg-devel unzip tar
  else
    echo "Warning: Unknown package manager. Ensure cmake, g++, Qt6 (Core, Gui, Network, Qml, Quick, QuickControls2, DBus, Svg), unzip, and tar are installed."
  fi
}

if [ "$SKIP_DEPS" -eq 0 ]; then
  install_deps
fi

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT_DIR"

echo "==> Configuring & building..."
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"

echo "==> Installing binary, desktop entry, and icon..."
cmake --install build --prefix "$PREFIX"

if command -v xdg-mime >/dev/null; then
  xdg-mime default borderworlds.desktop x-scheme-handler/nxm || true
fi
if command -v update-desktop-database >/dev/null && [ -d "$PREFIX/share/applications" ]; then
  update-desktop-database "$PREFIX/share/applications" 2>/dev/null || true
fi

echo ""
echo "Børderworlds installed successfully!"
echo "Launch it from your app menu or run: $PREFIX/bin/borderworlds"
