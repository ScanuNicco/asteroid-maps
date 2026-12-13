#!/bin/bash
# Pack the map icons into textures with CoMaps' skin generator, for the screen
# densities of watches. Needs the skin_generator_tool target of a host build.
# Usage: tools/host/run.sh tools/prepare-symbols.sh [COMAPS_DIR]
set -euo pipefail
APP=$(cd "$(dirname "$0")/.." && pwd)
DATA=${1:-$(cd "$APP/../comaps" && pwd)}/data
TOOL=$APP/build/host/skin_generator_tool
export QT_QPA_PLATFORM=offscreen

# Sizes are the ones in CoMaps' tools/unix/generate_symbols.sh.
for spec in mdpi:18 hdpi:27 xhdpi:36 6plus:43; do
	density=${spec%:*} size=${spec#*:}
	for look in light dark; do
		style=$DATA/styles/default/$look
		mkdir -p "$DATA/symbols/$density/$look"
		rm -rf "$style/symbols/png"
		ln -s "$style/$density" "$style/symbols/png"
		"$TOOL" --symbolWidth "$size" --symbolHeight "$size" --symbolsDir "$style/symbols" \
			--skinName "$DATA/symbols/$density/$look/basic" --skinSuffix=""
		rm "$style/symbols/png"
		optipng -quiet -o2 "$DATA/symbols/$density/$look/symbols.png"
	done
done
ls -l "$DATA"/symbols/*/*/symbols.*
