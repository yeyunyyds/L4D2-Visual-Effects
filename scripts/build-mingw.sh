#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
compiler="${CXX_X86:-i686-w64-mingw32-g++}"
if ! command -v "$compiler" >/dev/null && [[ -x /workspace/tools/mingw/usr/bin/i686-w64-mingw32-g++-posix ]]; then
  compiler=/workspace/tools/mingw/usr/bin/i686-w64-mingw32-g++-posix
fi
perf_flags=()
if [[ -n "${VISUAL_BUILD_VERSION:-}" ]]; then
  [[ "$VISUAL_BUILD_VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+-rc[0-9]+$ ]] || { echo "Invalid candidate version" >&2; exit 1; }
  perf_flags+=("-DVISUAL_BUILD_VERSION=\"$VISUAL_BUILD_VERSION\"")
fi
if [[ "${VISUAL_PERF_DIAGNOSTICS:-0}" == 1 ]]; then perf_flags+=(-DVISUAL_PERF_DIAGNOSTICS); fi
if [[ "${VISUAL_FPB_ACTION_DIAGNOSTIC:-0}" == 1 ]]; then perf_flags+=(-DVISUAL_FPB_ACTION_DIAGNOSTIC); fi
if [[ "${VISUAL_STRIP:-1}" == 1 && "${VISUAL_FPB_ACTION_DIAGNOSTIC:-0}" != 1 && "${VISUAL_PERF_DIAGNOSTICS:-0}" != 1 ]]; then perf_flags+=(-s); fi
"$compiler" "${perf_flags[@]}" -std=c++17 -O2 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-misleading-indentation -Wno-cast-function-type -shared -static -Isrc -Ivendor -Ivendor/imgui src/plugin.cpp vendor/imgui/imgui.cpp vendor/imgui/imgui_draw.cpp vendor/imgui/imgui_tables.cpp vendor/imgui/imgui_widgets.cpp vendor/imgui/backends/imgui_impl_dx9.cpp src/L4D2Visual.def -o build/L4D2Visual.dll -luser32 -ld3d9 -lcomctl32 -lgdi32 -luuid -ladvapi32
