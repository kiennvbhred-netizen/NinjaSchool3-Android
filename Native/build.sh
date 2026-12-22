#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
unset ZIP ZIPOPT
if [[ "${HN_HD:-1}" = 1 ]]; then source ./on.sh; fi
if [[ ! -d expansion_assets ]]; then
  pack=HuyetNguyet-4.0HI-assets.zip
  if [[ ! -f "$pack" ]]; then
    curl -fL --retry 3 -o "$pack.tmp" "https://github.com/kiennvbhred-netizen/NinjaSchool3-Android/releases/download/v4.0HI-Fix1/$pack"
    mv "$pack.tmp" "$pack"
  fi
  echo "049b2b36b5e7e9cb8f177f152245c08526fbb4632785cf6a3aa948950795e12f  $pack" | shasum -a 256 -c -
  tmp="$(mktemp -d ./hn.XXXXXXXX)"
  unzip -q "$pack" -d "$tmp"
  mv "$tmp/expansion_assets" .
  rmdir "$tmp"
fi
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
# Copy Git-tracked expansion assets (sprites, animations, config) into build-time assets/
rm -rf assets/expansion
mkdir -p assets/expansion
cp -r expansion_assets/* assets/expansion/
KEY="$HOME/.android/debug.keystore"
if [ ! -f "$KEY" ]; then
  KEY="$PWD/build/debug.keystore"
  mkdir -p build
  if [ ! -f "$KEY" ]; then
    keytool -genkeypair -keystore "$KEY" -storepass android -alias androiddebugkey -keypass android -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US"
  fi
fi
mkdir -p build/{classes,res/drawable,lib/arm64-v8a}
UNIFIED_QA_FLAG=""
if [ "${UNIFIED_JOURNEY_QA:-0}" = "1" ]; then UNIFIED_QA_FLAG="-DNS3_UNIFIED_JOURNEY_QA=1"; fi
cp assets/icon.png build/res/drawable/
"$C" --target=aarch64-linux-android24 -std=c++17 -O0 -Wno-deprecated-declarations -Wno-trigraphs -fwrapv -fPIC -Icpp -DNS3_UNIFIED_COMBAT_QA=${UNIFIED_COMBAT_QA:-0} -DNS3_UNIFIED_FG_QA=${UNIFIED_FG_QA:-0} -DNS3_UNIFIED_ECONOMY_QA=${UNIFIED_ECONOMY_QA:-0} -DNS3_UNIFIED_DIFFICULTY_QA=${UNIFIED_DIFFICULTY_QA:-0} $UNIFIED_QA_FLAG -DNS3_UNIFIED_POSTGAME_QA=${UNIFIED_POSTGAME_QA:-0} -DNS3_UNIFIED_UI_QA=${UNIFIED_UI_QA:-0} -DNS3_UNIFIED_AUDIO_QA=${UNIFIED_AUDIO_QA:-0} -c cpp/game.cpp -o build/game.o
"$C" --target=aarch64-linux-android24 -std=c++17 -O2 -Wno-deprecated-declarations -Wno-trigraphs -fwrapv -fPIC -shared -static-libstdc++ -Wl,-z,max-page-size=16384 -Wl,-s -Wl,--no-undefined \
  build/game.o \
  cpp/expansion/status_effects.cpp \
  cpp/expansion/combat_system.cpp \
  cpp/expansion/skill_system.cpp \
  cpp/expansion/boss_ai.cpp \
  cpp/expansion/item_database.cpp \
  cpp/expansion/inventory_system.cpp \
  cpp/expansion/equipment_system.cpp \
  cpp/expansion/character_stats.cpp \
  cpp/expansion/loot_system.cpp \
  cpp/expansion/enhancement_system.cpp \
  cpp/expansion/map_loader.cpp \
  cpp/expansion/portal_system.cpp \
  cpp/expansion/world_progress.cpp \
  cpp/expansion/spawn_manager.cpp \
  cpp/expansion/map_transition.cpp \
  cpp/expansion/world_manager.cpp \
  cpp/expansion/vertical_camera.cpp \
  cpp/expansion/terrain_collision.cpp \
  cpp/expansion/platform_system.cpp \
  cpp/expansion/hazard_system.cpp \
  cpp/expansion/map_mechanism.cpp \
  cpp/expansion/spider_queen_ai.cpp \
  cpp/expansion/expansion_engine.cpp \
  cpp/expansion/expansion_jni.cpp \
  -DNS3_UNIFIED_COMBAT_QA=${UNIFIED_COMBAT_QA:-0} \
  cpp/unified_combat/unified_combat_types.cpp \
  cpp/unified_combat/unified_persistence_bridge.cpp \
  cpp/unified_combat/shared_combat_controller.cpp \
  cpp/unified_combat/unified_combat_runtime.cpp \
  cpp/unified_combat/unified_combat_jni.cpp \
  cpp/sword_trials/sword_trial_system.cpp \
  cpp/skill_progression/skill_progression_system.cpp \
  cpp/unified/*.cpp -Icpp cpp/fg/*.cpp cpp/unified_economy/*.cpp cpp/unified_ui/unified_ui_flag.cpp cpp/difficulty/*.cpp cpp/postgame/*.cpp cpp/audio40k2/*.cpp -DNS3_UNIFIED_AUDIO_QA=${UNIFIED_AUDIO_QA:-0} -DNS3_UNIFIED_POSTGAME_QA=${UNIFIED_POSTGAME_QA:-0} -DNS3_UNIFIED_FG_QA=${UNIFIED_FG_QA:-0} -DNS3_UNIFIED_ECONOMY_QA=${UNIFIED_ECONOMY_QA:-0} -DNS3_UNIFIED_UI_QA=${UNIFIED_UI_QA:-0} -DNS3_UNIFIED_DIFFICULTY_QA=${UNIFIED_DIFFICULTY_QA:-0} \
  $UNIFIED_QA_FLAG -llog \
  -o build/lib/arm64-v8a/libgame.so
javac -encoding UTF-8 --release 8 -cp "$A" -d build/classes \
  Game.java FgRuntimeBridge.java Controls.java Overlay.java Remaster.java Winter.java Hero.java Landscape.java Palette.java InterfaceArt.java ExpansionHost.java OriginalHeroArt.java \
  expansion/*.java
"$B/d8" --min-api 24 --lib "$A" --output build \
  build/classes/local/ns3/*.class build/classes/local/ns3/expansion/*.class
"$B/aapt" package -f -M AndroidManifest.xml -I "$A" -A assets -S build/res -0 mid -0 ogg -0 wav -F build/base.apk
cd build
zip -q base.apk classes.dex lib/arm64-v8a/libgame.so
"$B/zipalign" -f -P 16 4 base.apk aligned.apk
"$B/apksigner" sign --ks "$KEY" --ks-key-alias androiddebugkey --ks-pass pass:android --key-pass pass:android --out NinjaSchool3-arm64.apk aligned.apk
"$B/apksigner" verify NinjaSchool3-arm64.apk
