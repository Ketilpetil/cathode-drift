#!/usr/bin/env bash
# One-line install of Cathode Drift from GitHub Releases (macOS / Linux):
#
#   curl -fsSL https://raw.githubusercontent.com/Ketilpetil/cathode-drift/main/scripts/install-from-release.sh | bash
#
# Downloads the latest release binary, extracts it and copies the plugin
# to the standard VST3/AU folders on your OS. On macOS it also removes the
# Gatekeeper quarantine attribute and ad-hoc signs the bundles.
set -euo pipefail

REPO="Ketilpetil/cathode-drift"
API="https://api.github.com/repos/${REPO}/releases/latest"

say() { printf '\n==> %s\n' "$*"; }

asset_url() {
    # $1 = asset name pattern, e.g. 'macOS.zip'
    curl -fsSL "$API" \
        | tr ',' '\n' \
        | grep 'browser_download_url' \
        | grep -o 'https://[^"]*' \
        | grep "$1" \
        | head -1
}

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

case "$(uname -s)" in
    Darwin) PATTERN='macOS\.zip' ;;
    Linux)  PATTERN='Linux\.tar\.gz' ;;
    *) echo "Unsupported OS: $(uname -s) (use scripts/install-from-release.ps1 on Windows)"; exit 1 ;;
esac

say "Finding latest release of ${REPO}..."
URL="$(asset_url "$PATTERN")"
if [ -z "$URL" ]; then
    echo "No asset matching '$PATTERN' found in the latest release." >&2
    echo "See https://github.com/${REPO}/releases/latest" >&2
    exit 1
fi

say "Downloading $URL"
cd "$TMP"
curl -fsSL -o bundle "$URL"

say "Extracting..."
if [[ "$URL" == *.zip ]]; then
    unzip -q bundle
else
    tar -xzf bundle
fi

# Locate the bundles (they may be at top level or one level down)
VST3="$(find . -name '*.vst3' -type d | head -1)"
AU="$(find . -name '*.component' -type d | head -1)"
APP="$(find . -name '*.app' -type d | head -1)"
BIN="$(find . -type f -name 'Cathode Drift' | head -1)"

if [ -z "$VST3" ]; then echo "No .vst3 found in the downloaded bundle!" >&2; exit 1; fi

case "$(uname -s)" in
    Darwin)
        # Gatekeeper: strip quarantine (added by download/extract) + ad-hoc sign
        xattr -dr com.apple.quarantine . 2>/dev/null || true
        codesign --force --deep --sign - "$VST3" 2>/dev/null || true

        say "Installing VST3..."
        mkdir -p "$HOME/Library/Audio/Plug-Ins/VST3"
        rm -rf "$HOME/Library/Audio/Plug-Ins/VST3/Cathode Drift.vst3"
        cp -R "$VST3" "$HOME/Library/Audio/Plug-Ins/VST3/"
        echo "  -> $HOME/Library/Audio/Plug-Ins/VST3/Cathode Drift.vst3"

        if [ -n "$AU" ]; then
            codesign --force --deep --sign - "$AU" 2>/dev/null || true
            say "Installing AU..."
            mkdir -p "$HOME/Library/Audio/Plug-Ins/Components"
            rm -rf "$HOME/Library/Audio/Plug-Ins/Components/Cathode Drift.component"
            cp -R "$AU" "$HOME/Library/Audio/Plug-Ins/Components/"
            echo "  -> $HOME/Library/Audio/Plug-Ins/Components/Cathode Drift.component"
        fi

        if [ -n "$APP" ]; then
            codesign --force --deep --sign - "$APP" 2>/dev/null || true
            say "Installing Standalone..."
            mkdir -p "$HOME/Applications"
            rm -rf "$HOME/Applications/Cathode Drift.app"
            cp -R "$APP" "$HOME/Applications/"
            echo "  -> $HOME/Applications/Cathode Drift.app"
        fi
        ;;
    Linux)
        say "Installing VST3..."
        mkdir -p "$HOME/.vst3"
        rm -rf "$HOME/.vst3/Cathode Drift.vst3"
        cp -R "$VST3" "$HOME/.vst3/"
        echo "  -> $HOME/.vst3/Cathode Drift.vst3"

        if [ -n "$BIN" ]; then
            say "Installing Standalone..."
            mkdir -p "$HOME/.local/bin"
            cp "$BIN" "$HOME/.local/bin/cathode-drift"
            chmod +x "$HOME/.local/bin/cathode-drift"
            echo "  -> $HOME/.local/bin/cathode-drift"
        fi
        ;;
esac

say "Done!"
echo "Rescan plugins in your DAW to pick up Cathode Drift."
