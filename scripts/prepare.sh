#!/usr/bin/env bash
set -euo pipefail
SOURCE_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RUNTIME="$(realpath "$1")"
JAR="$SOURCE_ROOT/game/NinjaSchool3.jar"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
echo '692def81e454aa89a129df3a621fb95ee61c614dbf66fecefb347320e68993c7  '"$JAR" | sha256sum -c -
# Upstream class instrumentation, used by the normal J2ME Loader itself.
curl -fsSL --retry 3 'https://repo.maven.apache.org/maven2/org/ow2/asm/asm/9.7.1/asm-9.7.1.jar' -o "$TMP/asm.jar"
mkdir -p "$TMP/classes"
javac -cp "$TMP/asm.jar" -d "$TMP/classes" "$RUNTIME"/dexlib/src/main/java/org/microemu/android/asm/*.java "$SOURCE_ROOT/scripts/PrepareMidlet.java"
java -cp "$TMP/classes:$TMP/asm.jar" PrepareMidlet "$JAR" "$RUNTIME"
python3 - "$RUNTIME" <<'PY'
from pathlib import Path
import sys
root=Path(sys.argv[1])
# Local library dependency: only the MIDlet flavor includes the game.
gradle=root/'app/build.gradle.kts'
s=gradle.read_text()
marker='dependencies {'
assert marker in s
s=s.replace(marker, marker+'\n    add("midletImplementation", files("libs/ninja-game.jar"))\n', 1)
gradle.write_text(s)
# Preserve the original game's icon and only override the Android launcher icon.
res=root/'app/src/midlet/resources'
icon=res/'icon.png'
if icon.is_file():
    target=root/'app/src/midlet/res/drawable/ns3_launcher.png'
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(icon.read_bytes())
    manifest=root/'app/src/midlet/AndroidManifest.xml'
    s=manifest.read_text()
    assert '<application>' in s
    s=s.replace('<application>', '<application android:icon="@drawable/ns3_launcher" android:roundIcon="@drawable/ns3_launcher" tools:replace="android:icon,android:roundIcon">', 1)
    manifest.write_text(s)
# Include the runtime's open-source license.
for name in ('LICENSE', 'NOTICE'):
    f=root/name
    if f.is_file():
        dest=root/'app/src/midlet/assets/runtime-license'/name
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(f.read_bytes())
PY
