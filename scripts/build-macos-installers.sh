#!/usr/bin/env bash
set -euo pipefail

ROOT="$(pwd)"
ART_ROOT="$ROOT/downloaded-artifacts"
OUT_DIR="$ROOT/dist-installers-macos"
WORK_DIR="$ROOT/pkg-work"
COMP_DIR="$WORK_DIR/components"
RES_DIR="$WORK_DIR/resources"

rm -rf "$OUT_DIR" "$WORK_DIR"
mkdir -p "$OUT_DIR" "$COMP_DIR" "$RES_DIR"

# Format: id|prefix|display_name|source_dir|flat|desc
PLUGINS=(
  "raremeter|Rare-Meter|Rare Meter|rare-meter-macOS|1|All-in-one ITU-R BS.1770-4 / EBU R128 loudness, stereo field, FFT spectrum, streaming preview, and playhead-synced Reference A/B."
  "rarevinyl|Rare-Vinyl|Rare Vinyl|rare-suite-macOS-batch1|0|Lo-fi vinyl noise (crackle, hiss, rumble) and wow/flutter with deterministic seeded renders."
  "raretape|Rare-Tape|Rare Tape|rare-suite-macOS-batch1|0|Multi-character tape saturator (Studio 15, Studio 30, Cassette, Worn) with oversampling."
  "rarecrunch|Rare-Crunch|Rare Crunch|rare-suite-macOS-batch1|0|Sampler-style bit and sample-rate crusher with Clean, Old Sampler, and Console converter modes."
  "rarestop|Rare-Stop|Rare Stop|rare-suite-macOS-batch1|0|Tempo-synced tape stop, spin-up, rewind, backspin, and vinyl scratch performance effect."
  "rareduck|Rare-Duck|Rare Duck|rare-suite-macOS-batch2|0|Tempo-synced sidechain / ducker with drawable pump curve, external sidechain, and internal low-end detect."
  "raredrive|Rare-Drive|Rare Drive|rare-suite-macOS-batch2|0|Fast, punchy FET-style character compressor with 4/8/12/20/All ratios and original Rare UI."
  "rareeq|Rare-EQ|Rare EQ|rare-suite-macOS-batch2|0|Up to 24-band parametric EQ with live pre/post spectrum, per-band M/S/L/R routing, and original Rare UI."
  "rarewobble|Rare-Wobble|Rare Wobble|rare-suite-macOS-batch2|0|Pitch drift and tape wobble with stereo spread and randomness for keys, samples, and beats."
)

write_readme() {
  local file="$1"
  local title="$2"
  local desc="$3"
  cat > "$file" <<EOF
$title — Rare Music / 8 Bit Engineering
$desc

INSTALLED LOCATIONS (macOS)
- VST3:        /Library/Audio/Plug-Ins/VST3/
- CLAP:        /Library/Audio/Plug-Ins/CLAP/
- AU:          /Library/Audio/Plug-Ins/Components/
- Standalone:  /Applications/

RESCAN IN YOUR DAW
- FL Studio: Options > Manage Plugins > Find installed plugins
- Ableton:   Settings > Plug-Ins > Rescan

UNSIGNED BUILD NOTE
These are new, unsigned builds. On macOS, right-click the installer or app > Open,
or allow it in System Settings > Privacy & Security > Open Anyway.
EOF
}

OUTLINE_LINES=""
CHOICE_DEFS=""
PKGREF_DEFS=""

UPDATER_APP="$ART_ROOT/rare-suite-macOS-batch1/Standalone/Rare Updater.app"

for entry in "${PLUGINS[@]}"; do
  IFS='|' read -r pid prefix name src flat desc <<< "$entry"
  base="$ART_ROOT/$src"

  if [ "$flat" = "1" ]; then
    vst3="$base/$name.vst3"
    clap="$base/$name.clap"
    au="$base/$name.component"
    app="$base/$name.app"
  else
    vst3="$base/VST3/$name.vst3"
    clap="$base/CLAP/$name.clap"
    au="$base/AU/$name.component"
    app="$base/Standalone/$name.app"
  fi

  for item in "$vst3" "$clap" "$au" "$app"; do
    if [ ! -e "$item" ]; then
      echo "ERROR: Missing $item" >&2
      exit 1
    fi
  done

  payload="$WORK_DIR/payload-$pid"
  mkdir -p \
    "$payload/Library/Audio/Plug-Ins/VST3" \
    "$payload/Library/Audio/Plug-Ins/CLAP" \
    "$payload/Library/Audio/Plug-Ins/Components" \
    "$payload/Applications"

  cp -R "$vst3" "$payload/Library/Audio/Plug-Ins/VST3/"
  cp -R "$clap" "$payload/Library/Audio/Plug-Ins/CLAP/"
  cp -R "$au"   "$payload/Library/Audio/Plug-Ins/Components/"
  cp -R "$app"  "$payload/Applications/"
  if [ -e "$UPDATER_APP" ]; then
    cp -R "$UPDATER_APP" "$payload/Applications/"
  fi

  comp_pkg="$COMP_DIR/$prefix-component.pkg"
  pkgbuild \
    --root "$payload" \
    --identifier "com.raremusic.$pid" \
    --version "0.3.0" \
    --install-location "/" \
    --min-os-version "12.0" \
    --compression latest \
    "$comp_pkg"

  readme_file="$RES_DIR/$prefix-README.txt"
  write_readme "$readme_file" "$name" "$desc"

  single_dist="$WORK_DIR/$prefix-dist.xml"
  cat > "$single_dist" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>$name</title>
  <readme file="$prefix-README.txt" mime-type="text/plain"/>
  <options customize="never" require-scripts="false"/>
  <domains enable_localSystem="true"/>
  <choices-outline>
    <line choice="choice_$pid"/>
  </choices-outline>
  <choice id="choice_$pid" title="$name" description="$desc">
    <pkg-ref id="com.raremusic.$pid"/>
  </choice>
  <pkg-ref id="com.raremusic.$pid" version="0.3.0">$prefix-component.pkg</pkg-ref>
</installer-gui-script>
EOF

  productbuild \
    --distribution "$single_dist" \
    --resources "$RES_DIR" \
    --package-path "$COMP_DIR" \
    "$OUT_DIR/$prefix-macOS.pkg"

  OUTLINE_LINES+="    <line choice=\"choice_$pid\"/>"$'\n'
  CHOICE_DEFS+="  <choice id=\"choice_$pid\" title=\"$name\" description=\"$desc\" selected=\"true\">"$'\n'
  CHOICE_DEFS+="    <pkg-ref id=\"com.raremusic.$pid\"/>"$'\n'
  CHOICE_DEFS+="  </choice>"$'\n'
  PKGREF_DEFS+="  <pkg-ref id=\"com.raremusic.$pid\" version=\"0.3.0\">$prefix-component.pkg</pkg-ref>"$'\n'
done

bundle_readme="$RES_DIR/Rare-Bundle-README.txt"
write_readme "$bundle_readme" "Rare Music Plugin Bundle (All 9 Plugins)" "Includes Rare Meter, Rare Vinyl, Rare Tape, Rare Crunch, Rare Stop, Rare Duck, Rare Drive, Rare EQ, and Rare Wobble (VST3, CLAP, AU, and Standalone)."

bundle_dist="$WORK_DIR/Rare-Bundle-dist.xml"
cat > "$bundle_dist" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>Rare Music Plugin Bundle</title>
  <readme file="Rare-Bundle-README.txt" mime-type="text/plain"/>
  <options customize="always" require-scripts="false"/>
  <domains enable_localSystem="true"/>
  <choices-outline>
$OUTLINE_LINES  </choices-outline>
$CHOICE_DEFS$PKGREF_DEFS</installer-gui-script>
EOF

productbuild \
  --distribution "$bundle_dist" \
  --resources "$RES_DIR" \
  --package-path "$COMP_DIR" \
  "$OUT_DIR/Rare-Bundle.pkg"

echo "=== macOS Installers Built ==="
for f in "$OUT_DIR"/*.pkg; do
  bytes=$(stat -f%z "$f")
  mb=$(awk "BEGIN {printf \"%.2f\", $bytes / 1048576}")
  sha=$(shasum -a 256 "$f" | awk '{print $1}')
  echo "$(basename "$f")  ${mb}MB  ($bytes bytes)  $sha"
done
