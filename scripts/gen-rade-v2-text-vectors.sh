#!/usr/bin/env bash
# Regenerate tests/data/rade_text/freedv_backend_v2_vectors.h from a local
# freedv-backend clone at 0612054 or later (nothing downloads): what FreeDV's
# own code sends beside the voice in RADE V2 for a callsign, and what its
# receiver makes of it with noise. gen-rade-text-vectors.sh does the same for
# RADE V1, whose format that version of freedv-backend no longer has.
#
#   FREEDV_BACKEND_DIR=/path/to/freedv-backend scripts/gen-rade-v2-text-vectors.sh
set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
FB="${FREEDV_BACKEND_DIR:-$REPO/../freedv-backend}"
if [[ ! -f "$FB/src/pipeline/ldpc_code.h" ]]; then
    echo "freedv-backend clone not found; set FREEDV_BACKEND_DIR" >&2
    exit 2
fi
SHA="$(git -C "$FB" rev-parse --short HEAD)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

"${CC:-cc}" -O1 -c "$FB/src/util/logging/ulog.c" -o "$WORK/ulog.o"
"${CXX:-c++}" -std=c++20 -O1 -I "$FB/src/pipeline" -I "$FB/src/util" \
    "$REPO/tests/tools/rade_text_vectors/gen_rade_v2_text_vectors.cpp" \
    "$FB/src/pipeline/rade_text.cpp" \
    "$WORK/ulog.o" -o "$WORK/gen"
"$WORK/gen" "$WORK/vectors.h" "$SHA" 2>/dev/null
# No trailing blanks in the committed header.
sed -e 's/[[:space:]]*$//' "$WORK/vectors.h" > "$REPO/tests/data/rade_text/freedv_backend_v2_vectors.h"
echo "wrote tests/data/rade_text/freedv_backend_v2_vectors.h from freedv-backend @$SHA"
