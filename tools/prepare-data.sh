#!/bin/bash
# Generate the CoMaps data files the app needs (map styles, strings, search
# categories) and download the base World maps, using CoMaps' own generators.
# Needs jq, python3 and protobuf 3.20, so run it through tools/host/run.sh.
# Symbols need a compiled tool: see tools/prepare-symbols.sh.
set -euo pipefail
COMAPS=${1:-$(cd "$(dirname "$0")/../../comaps" && pwd)}
cd "$COMAPS"
export SKIP_PYTHON_VENV=1 PYTHONUTF8=1

./tools/unix/generate_json_strings.sh
./tools/unix/generate_categories.sh
./tools/unix/generate_desktop_ui_strings.sh
bash ./tools/unix/generate_drules.sh

# World.mwm and WorldCoasts.mwm must match the version in countries.txt.
version=$(jq -r .v data/countries.txt)
series=$(jq -r .map_series data/countries.txt)
for f in World.mwm WorldCoasts.mwm; do
	dir=data/world_mwm/$version
	mkdir -p "$dir"
	[ -s "$dir/$f" ] || { curl -fL --retry 5 -C - -o "$dir/$f.part" \
		"https://mapgen-fi-1.comaps.app/maps/$series/$version/$f" && mv "$dir/$f.part" "$dir/$f"; }
	ln -sfn "world_mwm/$version/$f" "data/$f"
done
ls -lL data/World*.mwm
