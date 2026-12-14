#!/usr/bin/env bash
# Reproducible, offline build with Android SDK + NDK and JDK. No network or Gradle downloads.
set -euo pipefail
cd "$(dirname "$0")"
: "${ANDROID_HOME:?Set ANDROID_HOME}"
NDK="${NDK:-$ANDROID_HOME/ndk/28.2.13676358}"
ANDROID_JAR="${ANDROID_JAR:-$ANDROID_HOME/platforms/android-35/android.jar}"
BT="${BT:-$ANDROID_HOME/build-tools/35.0.0}"
BIN="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin"
MAIN=app/src/main
OUT=build
mkdir -p "$OUT/lib"
# Only this build's javac/D8 outputs are used, even after renaming inner classes.
WORK=$(mktemp -d "$OUT/intermediate-XXXXXXXX")
trap 'rm -rf -- "$WORK"' EXIT
mkdir -p "$WORK"/{generated,classes,dex}
for ABI in ${ABIS:-arm64-v8a x86_64}; do
    case "$ABI" in
        arm64-v8a) arch=aarch64 ;;
        x86_64) arch=x86_64 ;;
        *) exit 2 ;;
    esac
    mkdir -p "$OUT/lib/$ABI"
    so="$OUT/lib/$ABI/libmeadow.so"
    if [ ! -f "$so" ] || [ build.sh -nt "$so" ] || [ -n "$(find "$MAIN/cpp" vendor -type f -newer "$so" -print -quit)" ]; then
        echo "Compiling $ABI"
        "$BIN/$arch-linux-android26-clang++" -Ivendor -std=c++17 -O2 -fvisibility=hidden -fPIC \
             -shared -static-libstdc++ -Wl,-z,max-page-size=16384 -Wl,--gc-sections -ffunction-sections \
             -fdata-sections -o "$so.tmp" "$MAIN/cpp/entry.cpp" -lGLESv3 -lvulkan -landroid -llog
        "$BIN/llvm-strip" --strip-unneeded "$so.tmp"
        mv "$so.tmp" "$so"
    fi
done
"$BT/aapt2" compile --dir "$MAIN/res" -o "$WORK/res.zip"
sed 's/<manifest /<manifest package="meadow.isle" /' "$MAIN/AndroidManifest.xml" > "$WORK/AndroidManifest.xml"
"$BT/aapt2" link --min-sdk-version 26 --target-sdk-version 35 --version-code 2 --version-name 1.1 -o "$WORK/resources.apk" --manifest "$WORK/AndroidManifest.xml" \
    -I "$ANDROID_JAR" -A "$MAIN/assets" --java "$WORK/generated" "$WORK/res.zip"
javac -encoding UTF-8 -source 8 -target 8 -Xlint:-options -bootclasspath "$ANDROID_JAR:$BT/core-lambda-stubs.jar" \
    -d "$WORK/classes" $(find "$MAIN/java" "$WORK/generated" -name '*.java')
jar cf "$WORK/app.jar" -C "$WORK/classes" .
"$BT/d8" --min-api 26 --lib "$ANDROID_JAR" --output "$WORK/dex" "$WORK/app.jar"
cp "$WORK/resources.apk" "$OUT/unsigned.apk"
zip -q -j "$OUT/unsigned.apk" "$WORK"/dex/classes*.dex
(cd "$OUT" && for abi in ${ABIS:-arm64-v8a x86_64}; do zip -q unsigned.apk "lib/$abi/libmeadow.so"; done)
"$BT/zipalign" -f -P 16 4 "$OUT/unsigned.apk" "$WORK/aligned.apk"
KEY="${DEBUG_KEY:-$HOME/.android/meadow-debug.jks}"
if [ ! -f "$KEY" ]; then
    mkdir -p "$(dirname "$KEY")"
    keytool -genkeypair -storetype JKS -keystore "$KEY" -alias androiddebugkey -storepass android -keypass android \
        -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Meadow Debug,O=Local,C=CN"
fi
"$BT/apksigner" sign --v4-signing-enabled false --ks "$KEY" --ks-key-alias androiddebugkey --ks-pass pass:android --key-pass pass:android --out "$OUT/StarMeadow.apk" "$WORK/aligned.apk"
"$BT/zipalign" -c -P 16 4 "$OUT/StarMeadow.apk"
"$BT/apksigner" verify --verbose "$OUT/StarMeadow.apk"
ls -lh "$OUT/StarMeadow.apk"
