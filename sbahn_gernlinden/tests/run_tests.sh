#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
APP_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
ARDUINO_JSON_INC="${ARDUINO_JSON_INC:-$HOME/Documents/Arduino/libraries/ArduinoJson/src}"
TEST_BIN="$(mktemp -t test_sbahn_logic.XXXXXX)"
trap 'rm -f "$TEST_BIN"' EXIT

echo "=== 1. Compile host C++ tests (with ArduinoJson v7 + -Wall -Wextra -Werror) ==="
clang++ -std=c++17 -Wall -Wextra -Werror -DHAS_ARDUINO_JSON \
  -I"$ARDUINO_JSON_INC" \
  "$SCRIPT_DIR/test_sbahn_logic.cpp" \
  -o "$TEST_BIN"

echo "=== 2. Run unit tests ==="
"$TEST_BIN"

echo "=== 3. Live MVG API integration test (rolling pagination through exact C++ parser) ==="
python3 - "$TEST_BIN" "$APP_DIR" <<'PY'
import json, subprocess, sys, time
from datetime import datetime
from zoneinfo import ZoneInfo

test_bin, app_dir = sys.argv[1], sys.argv[2]
tz = ZoneInfo("Europe/Berlin")
now_sec = int(time.time())
now_str = datetime.fromtimestamp(now_sec, tz).strftime("%H:%M")

def fetch_dir(dir_idx, base_url):
    pages = []
    offset = 0
    result = None
    for page in range(6):
        url = f"{base_url}{offset}"
        body = subprocess.check_output(
            ["curl", "-sS", "--http1.0", "--max-time", "10", "-H", "User-Agent: ESP32-S3-Gernlinden/1.1", url],
            text=True,
        ).strip()
        pages.append(body)
        out = subprocess.check_output([test_bin, "--parse", str(dir_idx), str(now_sec)], input="\n".join(pages) + "\n", text=True)
        result = json.loads(out)
        if result["count"] >= 4:
            break
        max_plan = result["maxPlanSec"]
        step = offset + 15
        if max_plan > now_sec:
            span = int((max_plan - now_sec) // 60) - 2
            if span > step:
                step = span
        offset = step
    return result, len(pages)

r0, p0 = fetch_dir(0, "https://www.mvg.de/api/bgw-pt/v3/departures?globalId=de:09179:6130&transportTypes=SBAHN&limit=20&offsetInMinutes=")
r1, p1 = fetch_dir(1, "https://www.mvg.de/api/bgw-pt/v3/departures?globalId=de:09162:8&transportTypes=SBAHN&limit=60&offsetInMinutes=")

print(f"Dir 0 (Gernlinden -> München): {r0['count']} departures in {p0} page(s) (raw={r0['rawTotal']}):")
for d in r0["departures"]:
    print(f"  S3 {d['planStr']} -> {d['dest']:16s} +{d['delayMin']}' ({d['eta']}) cancel={d['cancelled']}")

print(f"Dir 1 (Donnersb. -> Gernlinden): {r1['count']} departures in {p1} page(s) (raw={r1['rawTotal']}):")
for d in r1["departures"]:
    print(f"  S3 {d['planStr']} -> {d['dest']:16s} +{d['delayMin']}' ({d['eta']}) cancel={d['cancelled']}")

assert r0["count"] == 4, f"Expected 4 Gernlinden departures, got {r0['count']}"
assert r1["count"] == 4, f"Expected 4 Donnersbergerbrücke departures, got {r1['count']}"

# Verify zero short-turns leaked into Dir 1 and zero westbound into Dir 0
for d in r0["departures"]:
    assert all(k not in d["dest"] for k in ("Mammendorf", "Maisach", "Gernlinden")), f"Westbound leaked into Dir 0: {d}"
for d in r1["departures"]:
    assert any(k in d["dest"] for k in ("Mammendorf", "Maisach", "Gernlinden", "Malching")), f"Non-Gernlinden train leaked into Dir 1: {d}"

print(f"Live API integration test PASSED at {now_str} CET!")

# Save live snapshot JSON for optional inspection/rendering
with open(f"{app_dir}/tests/last_live_snapshot.json", "w") as f:
    json.dump({"nowStr": now_str, "nowSec": now_sec, "dir0": r0, "dir1": r1}, f, ensure_ascii=False, indent=2)
PY
