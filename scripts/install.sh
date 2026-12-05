#!/usr/bin/env bash
# Install Cathode Drift binaries (VST3 / AU / Standalone) from a build directory.
#
# Usage:
#   ./scripts/install.sh                 # uses ./build
#   ./scripts/install.sh /path/to/build  # uses another build dir
#
# macOS:  VST3 -> ~/Library/Audio/Plug-Ins/VST3
#         AU   -> ~/Library/Audio/Plug-Ins/Components   (AU is macOS only)
#         Standalone -> ~/Applications
# Linux:  VST3 -> ~/.vst3
#         Standalone -> ~/.local/bin
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${1:-$ROOT/build}"
ARTEFACTS="$BUILD/CathodeDrift_artefacts/Release"

if [ ! -d "$ARTEFACTS" ]; then
    echo "Fant ingen bygde artefakter i $ARTEFACTS"
    echo "Bygg først:  ./scripts/build.sh   (macOS/Linux)"
    exit 1
fi

VST3="$ARTEFACTS/VST3/Cathode Drift.vst3"
AU="$ARTEFACTS/AU/Cathode Drift.component"
STANDALONE_APP="$ARTEFACTS/Standalone/Cathode Drift.app"
STANDALONE_BIN="$ARTEFACTS/Standalone/Cathode Drift"

# macOS Gatekeeper blocks quarantined, non-notarized bundles ("damaged" dialog).
# Strip the quarantine attribute and ad-hoc sign after every copy on macOS.
unquarantine() {
    if [ "$(uname -s)" = "Darwin" ]; then
        xattr -dr com.apple.quarantine "$1" 2>/dev/null || true
        codesign --force --deep --sign - "$1" 2>/dev/null || true
    fi
}

install_vst3() {
    local src="$1" dst="$2"
    mkdir -p "$dst"
    rm -rf "$dst/Cathode Drift.vst3"
    cp -R "$src" "$dst/"
    unquarantine "$dst/Cathode Drift.vst3"
    echo "VST3 installert: $dst/Cathode Drift.vst3"
}

case "$(uname -s)" in
    Darwin)
        install_vst3 "$VST3" "$HOME/Library/Audio/Plug-Ins/VST3"
        if [ -d "$AU" ]; then
            mkdir -p "$HOME/Library/Audio/Plug-Ins/Components"
            rm -rf "$HOME/Library/Audio/Plug-Ins/Components/Cathode Drift.component"
            cp -R "$AU" "$HOME/Library/Audio/Plug-Ins/Components/"
            unquarantine "$HOME/Library/Audio/Plug-Ins/Components/Cathode Drift.component"
            echo "AU installert:  $HOME/Library/Audio/Plug-Ins/Components/Cathode Drift.component"
        fi
        if [ -d "$STANDALONE_APP" ]; then
            mkdir -p "$HOME/Applications"
            rm -rf "$HOME/Applications/Cathode Drift.app"
            cp -R "$STANDALONE_APP" "$HOME/Applications/"
            unquarantine "$HOME/Applications/Cathode Drift.app"
            echo "Standalone installert: $HOME/Applications/Cathode Drift.app"
        fi
        echo "Husk å skanne plugin-mappen på nytt i DAW-en din (rescan)."
        ;;
    Linux)
        install_vst3 "$VST3" "$HOME/.vst3"
        if [ -f "$STANDALONE_BIN" ]; then
            mkdir -p "$HOME/.local/bin"
            cp "$STANDALONE_BIN" "$HOME/.local/bin/cathode-drift"
            echo "Standalone installert: $HOME/.local/bin/cathode-drift"
        fi
        ;;
    *)
        echo "Ukjent plattform: $(uname -s) — bruk scripts/install.ps1 på Windows."
        exit 1
        ;;
esac

echo "Ferdig."
