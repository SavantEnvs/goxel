#!/usr/bin/env bash
#
# mayhem/build.sh — build goxel's fuzz harnesses and its functional self-test.
#
# Upstream builds the whole GUI application with SCons (GLFW + GTK + GL). The
# file importers and palette loaders we fuzz live in the same sources but need
# no window, so mayhem/Makefile compiles every src/**/*.c|cpp except src/main.c
# (the GLFW/GTK main + native file dialog) into a static archive, and the
# harnesses link it with --whole-archive (formats self-register through
# constructor functions, so lazily-pulled archive members would be lost).
#
#   mayhem/build/fuzz  ASan+UBSan+SanCov objects (fuzz targets, -standalone)
#   mayhem/build/test  normal-flag objects (mayhem/selftest, run by test.sh)
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

INC=(-include src/config.h -Isrc -I. -Iext_src -Iext_src/uthash)
LIBS=(-lGL -lm -ldl -lpthread)
# Quiet the per-file INFO logs in the fuzz build (errors and warnings stay).
FUZZ_CFLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link -DLOG_LEVEL=GOX_LOG_WARN"
FUZZ_LINK=(-Wl,--whole-archive mayhem/build/fuzz/libgoxel.a -Wl,--no-whole-archive)

# 1) Sanitized + coverage-instrumented project objects.
make -f mayhem/Makefile -j"$MAYHEM_JOBS" OBJDIR=mayhem/build/fuzz \
    EXTRA_FLAGS="$FUZZ_CFLAGS"

# 2) Harnesses: libFuzzer binary + run-once standalone reproducer each.
O=mayhem/build/fuzz/harness
mkdir -p "$O"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$O/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$O/standalone_main.o"

link_target() { # name object
    $CXX $FUZZ_CFLAGS $LIB_FUZZING_ENGINE "$2" "$O/lsan_off.o" "${FUZZ_LINK[@]}" \
        "${LIBS[@]}" -o "/mayhem/$1"
    $CXX $FUZZ_CFLAGS "$O/standalone_main.o" "$2" "$O/lsan_off.o" "${FUZZ_LINK[@]}" \
        "${LIBS[@]}" -o "/mayhem/$1-standalone"
}

for ext in gox vox txt qb kv6 kvx mts obj; do
    $CC -std=gnu99 -w $FUZZ_CFLAGS "${INC[@]}" -DFUZZ_EXT="\"$ext\"" \
        -c mayhem/fuzz_import.c -o "$O/fuzz_import_$ext.o"
    link_target "fuzz_import_$ext" "$O/fuzz_import_$ext.o"
done

$CC -std=gnu99 -w $FUZZ_CFLAGS "${INC[@]}" -c mayhem/fuzz_palette.c -o "$O/fuzz_palette.o"
link_target fuzz_palette "$O/fuzz_palette.o"

# 3) Functional self-test (upstream's tests_run + known-answer/round-trip
#    checks) with the project's normal flags, for mayhem/test.sh.
make -f mayhem/Makefile -j"$MAYHEM_JOBS" OBJDIR=mayhem/build/test \
    EXTRA_FLAGS="-O1 $COVERAGE_FLAGS"
$CC -std=gnu99 -w -O1 $COVERAGE_FLAGS "${INC[@]}" -c mayhem/selftest.c \
    -o mayhem/build/test/selftest.o
$CXX $COVERAGE_FLAGS mayhem/build/test/selftest.o -Wl,--whole-archive \
    mayhem/build/test/libgoxel.a -Wl,--no-whole-archive "${LIBS[@]}" \
    -o mayhem/build/selftest
