#!/usr/bin/env bash
set -euo pipefail
app=$(cd "$(dirname "$0")" && pwd)
: "${ANDROID_HOME:?Set ANDROID_HOME to the Android SDK path}"
tools="${PANEL_BUILD_TOOLS:-$ANDROID_HOME/build-tools/36.0.0}"
platform="${PANEL_ANDROID_JAR:-$ANDROID_HOME/platforms/android-36/android.jar}"
output=${1:-"$PWD/GyverPanelControl-v1.16.apk"}
: "${PANEL_KEYSTORE:?Set PANEL_KEYSTORE to the path of the signing keystore}"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/classes" "$work/dex"
source="$app/src/ru/gyver/panelcontrol/PanelActivity.java"
if [[ -n ${PANEL_ECJ_JAR:-} ]]; then
    java -jar "$PANEL_ECJ_JAR" -1.8 -nowarn -bootclasspath "$platform" -d "$work/classes" "$source"
else
    javac --release 8 -classpath "$platform" -d "$work/classes" "$source"
fi
"$tools/d8" --min-api 26 --lib "$platform" --output "$work/dex" "$work"/classes/ru/gyver/panelcontrol/*.class
"$tools/aapt2" link -I "$platform" --manifest "$app/AndroidManifest.xml" -o "$work/base.apk"
(cd "$work/dex" && zip -q "$work/base.apk" classes.dex)
"$tools/zipalign" -f 4 "$work/base.apk" "$work/aligned.apk"
"$tools/apksigner" sign --ks "$PANEL_KEYSTORE" --ks-pass ${PANEL_KEYSTORE_PASS:-pass:android} --out "$output" "$work/aligned.apk"
"$tools/apksigner" verify "$output"
