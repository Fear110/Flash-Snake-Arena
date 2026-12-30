#!/bin/sh
set -eu
base=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
exec "${ARENA_PYTHON:-python3}" -B -X utf8 "$base/start.py" "$@"
