#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${TMPDIR:-/tmp}/build_40hi_fix1"
mkdir -p "$BUILD_DIR"

COMMON_SRCS=(
  "$ROOT_DIR/Native/cpp/unified/unified_save_types.cpp"
  "$ROOT_DIR/Native/cpp/unified/journey_identity_manager.cpp"
  "$ROOT_DIR/Native/cpp/unified/resource_sync_ledger.cpp"
  "$ROOT_DIR/Native/cpp/unified/progress_reward_ledger.cpp"
  "$ROOT_DIR/Native/cpp/unified/save_transaction_manager.cpp"
  "$ROOT_DIR/Native/cpp/unified/save_recovery_manager.cpp"
  "$ROOT_DIR/Native/cpp/unified/save_snapshot_manager.cpp"
  "$ROOT_DIR/Native/cpp/unified/post_mumutaro_handler.cpp"
  "$ROOT_DIR/Native/cpp/unified_economy/unified_economy_types.cpp"
  "$ROOT_DIR/Native/cpp/unified_economy/unified_economy_catalog.cpp"
  "$ROOT_DIR/Native/cpp/unified_economy/unified_economy_ledger.cpp"
  "$ROOT_DIR/Native/cpp/unified_economy/unified_economy_engine.cpp"
  "$ROOT_DIR/Native/cpp/fg/fg_storage_adapter.cpp"
  "$ROOT_DIR/Native/cpp/fg/fg_story_engine.cpp"
  "$ROOT_DIR/Native/cpp/fg/fg_portal_engine.cpp"
  "$ROOT_DIR/Native/cpp/fg/fg_runtime_manager.cpp"
  "$ROOT_DIR/Native/cpp/expansion/item_database.cpp"
  "$ROOT_DIR/tests/test_40hi_fix1.cpp"
)

INCLUDES=(
  "-I$ROOT_DIR/Native/cpp"
  "-I$ROOT_DIR/Native/cpp/unified"
  "-I$ROOT_DIR/Native/cpp/unified_economy"
  "-I$ROOT_DIR/Native/cpp/fg"
  "-I$ROOT_DIR/Native/cpp/expansion"
)

echo "=== [1/4] Compile & Run 4.0HI Fix1 (Flags OFF, -O2) ==="
g++ -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function \
  "${INCLUDES[@]}" "${COMMON_SRCS[@]}" \
  -o "$BUILD_DIR/test_40hi_fix1_off"
"$BUILD_DIR/test_40hi_fix1_off"

echo "=== [2/4] Compile & Run 4.0HI Fix1 (Flags ON, -O2) ==="
g++ -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function \
  -DNS3_UNIFIED_UI_QA=1 -DNS3_UNIFIED_ECONOMY_QA=1 -DNS3_FG_WORLD_LINK=1 \
  "${INCLUDES[@]}" "${COMMON_SRCS[@]}" \
  -o "$BUILD_DIR/test_40hi_fix1_on"
"$BUILD_DIR/test_40hi_fix1_on"

echo "=== [3/4] Compile & Run 4.0HI Fix1 (Flags ON, ASan+UBSan) ==="
g++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer \
  -Wall -Wextra -Wno-unused-parameter -Wno-unused-function \
  -DNS3_UNIFIED_UI_QA=1 -DNS3_UNIFIED_ECONOMY_QA=1 -DNS3_FG_WORLD_LINK=1 \
  "${INCLUDES[@]}" "${COMMON_SRCS[@]}" \
  -o "$BUILD_DIR/test_40hi_fix1_asan"
ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
  "$BUILD_DIR/test_40hi_fix1_asan"

echo "=== [4/4] Static JNI, Java 8 Syntax, Flags & Geometry Verification ==="
python3 "$ROOT_DIR/tests/verify_40hi_fix1.py" "$ROOT_DIR"

echo "=== ALL 4.0HI FIX1 HOST CHECKS PASSED ==="
