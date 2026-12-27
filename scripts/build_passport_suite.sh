#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
RUNTIME="$HOME/.local/share/esp32-agent"
PROJECT="$ROOT/firmware/passport_suite"
if [[ "${1:-}" == connectivity ]]; then PROJECT="$ROOT/firmware/passport_connectivity"; fi
if [[ "${1:-}" == device ]]; then PROJECT="$ROOT/firmware/passport_device"; fi
# This machine's own ESP-IDF 6.1 install; elsewhere, run ESP-IDF 6.1's export.sh first.
if [[ -d "$RUNTIME/esp-idf-v6.1" ]]; then
  export IDF_PATH="$RUNTIME/esp-idf-v6.1"
  export IDF_TOOLS_PATH="$RUNTIME/idf-tools"
  export IDF_PYTHON_ENV_PATH="$IDF_TOOLS_PATH/python_env/idf6.1_py3.12_env"
  export ESP_IDF_VERSION=6.1
  export ESP_ROM_ELF_DIR="$IDF_TOOLS_PATH/tools/esp-rom-elfs/20241011"
  export PATH="$IDF_PYTHON_ENV_PATH/bin:$IDF_TOOLS_PATH/tools/riscv32-esp-elf/esp-15.2.0_20251204/riscv32-esp-elf/bin:/opt/homebrew/bin:/opt/homebrew/sbin:$PATH"
fi
# Every component is local (components/, deps/): no registry lookups.
export IDF_COMPONENT_CHECK_NEW_VERSION=0 IDF_COMPONENT_MANAGER=0
[[ -n "${IDF_PATH:-}" ]] || { echo "ESP-IDF 6.1 not found: source its export.sh first" >&2; exit 1; }
[[ -d "$ROOT/deps/lvgl__lvgl" ]] || bash "$ROOT/scripts/fetch_deps.sh"

# Keep public feature-count copy (web meta.json / index.html) in sync with the
# firmware's single source of truth apps.hpp. The backend lives one level up;
# skip if this checkout has no backend (standalone firmware build).
SYNC_COUNTS="$ROOT/../aipassport-backend/scripts/sync_feature_counts.py"
if [[ -f "$SYNC_COUNTS" ]]; then
  # Best-effort only: a website-copy problem must never block the firmware build.
  python3 "$SYNC_COUNTS" --root "$ROOT/.." || echo "Warning: feature-count sync failed; continuing firmware build."
else
  echo "Note: feature-count sync script not found ($SYNC_COUNTS); skipping — standalone firmware build."
fi

if [[ "${1:-}" == connectivity || "${1:-}" == device ]]; then
  HELPER="$ROOT/experiments/passport-connectivity-tools/bin/passport-dictation"
  mkdir -p "${HELPER%/*}"
  if [[ -f "$ROOT/scripts/mac_dictation_bridge.cpp" && ( ! -x "$HELPER" || "$ROOT/scripts/mac_dictation_bridge.cpp" -nt "$HELPER" ) ]]; then
    /usr/bin/clang++ -std=c++20 "$ROOT/scripts/mac_dictation_bridge.cpp" -framework CoreFoundation -framework ApplicationServices -o "$HELPER"
  fi
  PPP_HELPER="$ROOT/experiments/passport-connectivity-tools/bin/passport-ppp"
  if [[ -f "$ROOT/scripts/passport_ppp_gateway.cpp" && ( ! -x "$PPP_HELPER" || "$ROOT/scripts/passport_ppp_gateway.cpp" -nt "$PPP_HELPER" ) ]]; then
    /usr/bin/clang++ -std=c++20 -Wall -Wextra "$ROOT/scripts/passport_ppp_gateway.cpp" -I/opt/homebrew/include -L/opt/homebrew/lib -lslirp -o "$PPP_HELPER"
  fi
fi

cd "$PROJECT"
FONT_PYTHON="$HOME/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/bin/python3"
[[ -x "$FONT_PYTHON" ]] || FONT_PYTHON=python3
# The generated fonts are committed: without Pillow the build uses them as they are.
if "$FONT_PYTHON" -c "import PIL" 2>/dev/null; then "$FONT_PYTHON" "$ROOT/scripts/generate_passport_font.py"; else echo "Pillow missing: using the committed fonts"; fi
# SIM_ENGLISH=1: the simulator in English, built apart in build-en (scripts/test_passport_menu_sim.py --english).
BUILD_DIR="${PASSPORT_BUILD_DIR:-build}";BUILD_ARGS=(-B "$BUILD_DIR")
if [[ "${SIM_ENGLISH:-}" == 1 ]]; then BUILD_DIR=build-en;BUILD_ARGS=(-B build-en -DPASSPORT_SIM_ENGLISH=1); fi
# PASSPORT_DEFAULT_ENGLISH=1 builds an isolated English-default device image in build-en-default.
if [[ "${PASSPORT_DEFAULT_ENGLISH:-}" == 1 ]]; then BUILD_DIR=build-en-default;BUILD_ARGS=(-B build-en-default -DPASSPORT_DEFAULT_ENGLISH=1); fi
# Repo may have been moved since the last build; CMakeCache then holds the old
# absolute project path and idf.py refuses to build. Detect and auto-recover by
# moving the stale build aside (kept as *.oldpath-*, never deleted).
CACHE_FILE="$BUILD_DIR/CMakeCache.txt"
if [[ -f "$CACHE_FILE" ]]; then
  CACHED_HOME="$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$CACHE_FILE" | head -1)"
  CURRENT_HOME="$(pwd -P)"
  if [[ -n "$CACHED_HOME" && "$CACHED_HOME" != "$CURRENT_HOME" ]]; then
    STAMP="$(date +%Y%m%d_%H%M%S)"
    echo "Project path changed: cached=$CACHED_HOME current=$CURRENT_HOME"
    echo "Moving stale build '$BUILD_DIR' -> '${BUILD_DIR}.oldpath-$STAMP'"
    mv "$BUILD_DIR" "${BUILD_DIR}.oldpath-$STAMP"
  fi
fi
# PASSPORT_APP_SET picks the compile-time app catalogue (two options):
#   full / all     every app (default)
#   custom        per-app on/off from PASSPORT_APPS_FILE (default config/apps/custom.txt)
# passport_app_config.py resolves the set into: MASK LITE_FONT STUB_AUDIO NO_WALKIE SINGLE_PAGE.
# The four source-level trims default to 0; custom can enable them via env vars.
APP_SET="${PASSPORT_APP_SET:-full}"
RESOLVED="$(python3 "$ROOT/scripts/passport_app_config.py" resolve "$APP_SET" "${PASSPORT_APPS_FILE:-}")" || exit 2
read -r APP_MASK LITE_FONT STUB_AUDIO NO_WALKIE SINGLE_PAGE <<<"$RESOLVED"
BUILD_ARGS+=(-DPASSPORT_APP_MASK="$APP_MASK"
  -DPASSPORT_LITE_FONT="$LITE_FONT"
  -DPASSPORT_STUB_AUDIO="$STUB_AUDIO"
  -DPASSPORT_NO_WALKIE="$NO_WALKIE"
  -DPASSPORT_SINGLE_PAGE="$SINGLE_PAGE")
echo "App set: $APP_SET  mask=$APP_MASK  font=lite:$LITE_FONT audio-stub:$STUB_AUDIO walkie-off:$NO_WALKIE single-page:$SINGLE_PAGE"
python "$IDF_PATH/tools/idf.py" ${BUILD_ARGS[@]+"${BUILD_ARGS[@]}"} -DIDF_TARGET=esp32c3 build
# merge-bin runs inside the build directory, so this lands in $BUILD_DIR/merged_flash.bin.
python "$IDF_PATH/tools/idf.py" ${BUILD_ARGS[@]+"${BUILD_ARGS[@]}"} merge-bin -o merged_flash.bin
# 语音唤醒's model, written by flash_passport_device.py to the free flash after the identity card.
if [[ -d components/espressif__esp-sr ]]; then python -I components/espressif__esp-sr/model/pack_model.py -m components/espressif__esp-sr/model/wakenet_model -o "$PWD/$BUILD_DIR/srmodels.bin" >/dev/null; fi
BUILD_DIR="$BUILD_DIR" python - <<'PY'
import json, os
from pathlib import Path
c = json.loads(Path(os.environ['BUILD_DIR'],'config/sdkconfig.json').read_text())
assert c['IDF_TARGET'] == 'esp32c3'
assert c['ESPTOOLPY_FLASHSIZE'] == '8MB' and not c.get('SPIRAM')
assert c['ESP_WIFI_ENABLED']
assert not c.get('COMPILER_CXX_EXCEPTIONS') and not c.get('COMPILER_CXX_RTTI')
name = json.loads(Path(os.environ['BUILD_DIR'],'project_description.json').read_text())['project_name']
assert Path(os.environ['BUILD_DIR'], name + '.bin').stat().st_size <= (0x400000 if name=='passport_device' else 0x340000)
print('SUITE_BUILD_OK C++ C3 8MB PSRAM=0 physical_build='+str(name=='passport_device'))
PY
