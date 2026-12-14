#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Compare deterministic audio renders from Boy's preserved local DSP and pinned SDK.
# Run after the SDK regression target has been built:
#   tests/engine/compare_backends.sh [SDK_BUILD_DIR]
set -eu
cd "$(dirname "$0")/../.."
SDK_BUILD_DIR="${1:-build/sdk-regression}"
SDK_TEST="$SDK_BUILD_DIR/choppah_sdk_engine_regression"
OUT="build/backend-parity"
LOCAL_OUT="$OUT/local"
SDK_OUT="$OUT/sdk"

if [ ! -x "$SDK_TEST" ]; then
    echo "Missing SDK regression executable: $SDK_TEST" >&2
    echo "Build it with: cmake -S sdk -B $SDK_BUILD_DIR && cmake --build $SDK_BUILD_DIR" >&2
    exit 2
fi

rm -rf "$OUT"
mkdir -p "$LOCAL_OUT" "$SDK_OUT"

# Existing host acceptance suite, first against Boy's original sources.
tests/engine/run.sh "$LOCAL_OUT"

# The same harness and synthetic source material against the pinned SDK library.
"$SDK_TEST" "$SDK_OUT"

count=0
mismatches=0
for local_wav in "$LOCAL_OUT"/*.wav; do
    [ -f "$local_wav" ] || continue
    name=${local_wav##*/}
    sdk_wav="$SDK_OUT/$name"
    if [ ! -f "$sdk_wav" ]; then
        echo "SDK render missing: $name" >&2
        mismatches=$((mismatches + 1))
        continue
    fi
    count=$((count + 1))
    if ! cmp -s "$local_wav" "$sdk_wav"; then
        echo "Audio parity mismatch: $name" >&2
        if command -v sha256sum >/dev/null 2>&1; then
            sha256sum "$local_wav" "$sdk_wav"
        fi
        mismatches=$((mismatches + 1))
        continue
    fi
    echo "PASS identical render: $name"
done

if [ "$count" -eq 0 ]; then
    echo "No WAV renders were produced by the parity harness" >&2
    exit 1
fi

if [ "$mismatches" -ne 0 ]; then
    echo "FAIL: $mismatches of $count deterministic WAV renders differ (local DSP vs pinned SDK)" >&2
    exit 1
fi

echo "PASS: $count deterministic WAV renders are byte-identical (local DSP vs pinned SDK)"
