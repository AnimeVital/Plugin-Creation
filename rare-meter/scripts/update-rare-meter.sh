#!/usr/bin/env bash
set -euo pipefail

# Rare Meter — macOS 1-Click Installer & Auto-Updater
# Keeps the plugin binary 100% offline/network-free while syncing builds from GitHub Releases.

REPO="AnimeVital/Plugin-Creation"
TAG="latest"
STATE_DIR="$HOME/.rare-meter"
VERSION_FILE="$STATE_DIR/version.txt"

INSTALL_AUTO=0
FORCE=0
for arg in "$@"; do
  case "$arg" in
    --install-auto-update) INSTALL_AUTO=1 ;;
    --force) FORCE=1 ;;
  esac
done

if [[ "$INSTALL_AUTO" -eq 1 ]]; then
  SCRIPT_PATH="$(cd "$(dirname "$0")" && pwd)/$(basename "$0")"
  PLIST="$HOME/Library/LaunchAgents/com.raremusic.raremeter.updater.plist"
  mkdir -p "$HOME/Library/LaunchAgents" "$STATE_DIR"
  cat > "$PLIST" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>Label</key>
  <string>com.raremusic.raremeter.updater</string>
  <key>ProgramArguments</key>
  <array>
    <string>/bin/bash</string>
    <string>${SCRIPT_PATH}</string>
  </array>
  <key>RunAtLoad</key>
  <true/>
  <key>StartInterval</key>
  <integer>21600</integer>
  <key>StandardOutPath</key>
  <string>${STATE_DIR}/updater.log</string>
  <key>StandardErrorPath</key>
  <string>${STATE_DIR}/updater.log</string>
</dict>
</plist>
EOF
  launchctl unload "$PLIST" 2>/dev/null || true
  launchctl load "$PLIST"
  echo "Auto-update enabled! Rare Meter will check for updates at login and every 6 hours (only when DAWs are closed)."
  exit 0
fi

# Safety check: never overwrite plugins while a DAW is open
for daw in "Live" "Logic Pro" "OsxFL" "FL Studio" "REAPER" "Bitwig Studio" "Studio One"; do
  if pgrep -x "$daw" >/dev/null 2>&1; then
    echo "Skipping update: $daw is currently running. Close your DAW and run again."
    exit 0
  fi
done

mkdir -p "$STATE_DIR"
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

download_asset() {
  local asset="$1"
  local dest="$2"
  if command -v gh >/dev/null 2>&1 && gh auth status >/dev/null 2>&1; then
    gh release download "$TAG" --repo "$REPO" --pattern "$asset" --dir "$dest" --clobber
  else
    curl -fsSL "https://github.com/${REPO}/releases/download/${TAG}/${asset}" -o "${dest}/${asset}"
  fi
}

echo "Checking Rare Meter ($TAG) for macOS..."
download_asset "version.txt" "$TMP_DIR" || {
  echo "Could not fetch release info. For private repos, install GitHub CLI (brew install gh) and run: gh auth login"
  exit 1
}

REMOTE_VER="$(tr -d '[:space:]' < "$TMP_DIR/version.txt")"
LOCAL_VER=""
[[ -f "$VERSION_FILE" ]] && LOCAL_VER="$(tr -d '[:space:]' < "$VERSION_FILE")"

if [[ "$FORCE" -eq 0 && -n "$LOCAL_VER" && "$LOCAL_VER" == "$REMOTE_VER" ]]; then
  echo "Rare Meter is already up to date ($LOCAL_VER)."
  exit 0
fi

echo "Downloading Rare Meter Universal macOS build ($REMOTE_VER)..."
download_asset "Rare-Meter-macOS-Universal.zip" "$TMP_DIR"
unzip -q "$TMP_DIR/Rare-Meter-macOS-Universal.zip" -d "$TMP_DIR/unpacked"

VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"
AU_DIR="$HOME/Library/Audio/Plug-Ins/Components"
CLAP_DIR="$HOME/Library/Audio/Plug-Ins/CLAP"
APP_DIR="$HOME/Applications"
mkdir -p "$VST3_DIR" "$AU_DIR" "$CLAP_DIR" "$APP_DIR"

install_bundle() {
  local name="$1"
  local target_dir="$2"
  local found
  found="$(find "$TMP_DIR/unpacked" -maxdepth 3 -name "$name" -print -quit)"
  if [[ -n "$found" ]]; then
    rm -rf "${target_dir}/${name}"
    cp -R "$found" "${target_dir}/${name}"
    xattr -cr "${target_dir}/${name}" 2>/dev/null || true
    echo "  Installed: ${target_dir}/${name}"
  fi
}

install_bundle "Rare Meter.vst3" "$VST3_DIR"
install_bundle "Rare Meter.component" "$AU_DIR"
install_bundle "Rare Meter.clap" "$CLAP_DIR"
install_bundle "Rare Meter.app" "$APP_DIR"

# Refresh macOS Audio Unit cache so Logic Pro & Ableton see the new build immediately
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo "$REMOTE_VER" > "$VERSION_FILE"
echo "Rare Meter updated to $REMOTE_VER! Open your DAW and you're ready to go."
