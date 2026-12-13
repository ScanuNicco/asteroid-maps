#!/bin/bash
# Save the changes in the CoMaps working tree as patches/comaps.patch.
set -e
cd "$(dirname "$0")/.."
BASE=$(cat patches/COMAPS_REVISION)
git -C "${COMAPS:-../comaps}" diff "$BASE" -- . ':!data' > patches/comaps.patch
git -C "${COMAPS:-../comaps}" diff --stat "$BASE" -- . ':!data' | tail -1
