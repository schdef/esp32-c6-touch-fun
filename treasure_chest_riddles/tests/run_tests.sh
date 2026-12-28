#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
APP_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
TMP_DIR="$(mktemp -d -t chest_riddles_test.XXXXXX)"
trap 'rm -rf "$TMP_DIR"' EXIT

CXX="${CXX:-clang++}"

echo "=== 1. Compile host C++ unit tests (-Wall -Wextra -Werror) ==="
"$CXX" -std=c++17 -Wall -Wextra -Werror \
  "$SCRIPT_DIR/test_chest_logic.cpp" \
  -o "$TMP_DIR/test_chest_logic"

echo "=== 2. Run unit tests ==="
"$TMP_DIR/test_chest_logic"

if [[ "${RENDER_PREVIEWS:-0}" == "1" ]]; then
  echo "=== 3. Render pixel-exact PNG screenshots ==="
  "$CXX" -std=c++17 -O2 -Wall -Wextra -Werror \
    "$SCRIPT_DIR/render_previews.cpp" \
    -o "$TMP_DIR/render_previews"
  "$TMP_DIR/render_previews" "$TMP_DIR"
  mkdir -p "$APP_DIR/screenshots"
  python3 - "$TMP_DIR" "$APP_DIR/screenshots" <<'PY'
import glob, os, sys
from PIL import Image

src, dst = sys.argv[1], sys.argv[2]
for ppm in sorted(glob.glob(os.path.join(src, "*.ppm"))):
    name = os.path.splitext(os.path.basename(ppm))[0] + ".png"
    Image.open(ppm).save(os.path.join(dst, name))
print(f"Saved PNG screenshots to {dst}")
PY
fi
