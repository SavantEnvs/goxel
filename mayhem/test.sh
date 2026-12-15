#!/usr/bin/env bash
#
# mayhem/test.sh — run goxel's functional self-test (built by mayhem/build.sh with
# normal flags; this script never compiles).
#
# mayhem/build/selftest runs upstream's own src/tests.c suite (embedded .gox
# files, volume CRC32s), a known-answer .txt import and export/import round
# trips through vox/qb/kvx/txt. Each check prints PASS/FAIL; a check that never
# reports (crash, early exit) counts as failed. Emits a CTRF report.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

EXPECTED=21
BIN="$SRC/mayhem/build/selftest"
if [ ! -x "$BIN" ]; then
  echo "missing $BIN — run mayhem/build.sh first" >&2
  emit_ctrf "goxel-selftest" 0 "$EXPECTED" 0
  exit 1
fi
out="$("$BIN" 2>/dev/null)"; rc=$?
echo "$out"
passed=$(grep -c '^PASS ' <<<"$out" || true)
failed=$(grep -c '^FAIL ' <<<"$out" || true)
missing=$(( EXPECTED - passed - failed ))
[ "$missing" -gt 0 ] && failed=$(( failed + missing ))
if [ "$rc" -ne 0 ] && [ "$failed" -eq 0 ]; then failed=1; fi
if ! grep -q '^SELFTEST OK' <<<"$out" && [ "$failed" -eq 0 ]; then failed=1; fi
emit_ctrf "goxel-selftest" "$passed" "$failed" 0
