#!/bin/bash
# Run a command in the host development container, with the source trees at
# the same path as outside. Usage: tools/host/run.sh COMMAND [ARGS...]
set -e
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
mkdir -p "$ROOT/asteroid-maps/build/ccache"
exec podman run --rm --userns=keep-id --security-opt label=disable \
	-v "$ROOT:$ROOT" -w "$PWD" -e HOME=/tmp -e QT_QPA_PLATFORM -e SKIP_PYTHON_VENV=1 \
	-e CCACHE_DIR="$ROOT/asteroid-maps/build/ccache" ${PODMAN_ARGS:-} \
	asteroid-maps-host "$@"
