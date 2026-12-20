#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
S="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
B="$S/build-tools/35.0.0"
A="$S/platforms/android-34/android.jar"
case "$(uname -s)" in
  Darwin) HOST=darwin-x86_64 ;;
  Linux) HOST=linux-x86_64 ;;
  *) echo "Build on macOS or Linux x86_64" >&2; exit 1 ;;
esac
C="${ANDROID_NDK_HOME:-$S/ndk/30.0.14904198}/toolchains/llvm/prebuilt/$HOST/bin/clang++"
if [ ! -d assets ]; then unzip -q assets.zip; fi
KEY="$HOME/.android/debug.keystore"
if [ ! -f "$KEY" ]; then
  KEY="$PWD/build/debug.keystore"
  mkdir -p build
  if [ ! -f "$KEY" ]; then
    keytool -genkeypair -keystore "$KEY" -storepass android -alias androiddebugkey -keypass android -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US"
  fi
fi
mkdir -p build/{classes,res/drawable,lib/arm64-v8a}
cp assets/icon.png build/res/drawable/
"$C" --target=aarch64-linux-android24 -std=c++17 -Wno-deprecated-declarations -Wno-trigraphs -fwrapv -fPIC -shared -static-libstdc++ -Wl,-z,max-page-size=16384 -Wl,-s cpp/game.cpp -o build/lib/arm64-v8a/libgame.so
javac -encoding UTF-8 --release 8 -cp "$A" -d build/classes Game.java Controls.java Overlay.java Remaster.java Winter.java Hero.java Landscape.java Palette.java InterfaceArt.java
"$B/d8" --min-api 24 --lib "$A" --output build build/classes/local/ns3/*.class
"$B/aapt" package -f -M AndroidManifest.xml -I "$A" -A assets -S build/res -0 mid -F build/base.apk
cd build
zip -q base.apk classes.dex lib/arm64-v8a/libgame.so
"$B/zipalign" -f -P 16 4 base.apk aligned.apk
"$B/apksigner" sign --ks "$KEY" --ks-key-alias androiddebugkey --ks-pass pass:android --key-pass pass:android --out NinjaSchool3-arm64.apk aligned.apk
"$B/apksigner" verify NinjaSchool3-arm64.apk
