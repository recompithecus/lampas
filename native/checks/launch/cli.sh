#!/bin/sh
# cli.sh BIN: player flags terminate before opening resources for help or an error.
set -eu
bin=$1
help=$("$bin" --help)
for flag in --bind-key --bind-button --full-screen --music --runahead --help; do
    printf '%s\n' "$help" | grep -Fq -- "$flag"
done
bad() {
    rc=0
    "$bin" --headless --updates 1 "$@" >/dev/null 2>&1 || rc=$?
    test "$rc" = 2 || { echo "expected usage error for $*, got $rc" >&2; exit 1; }
}
bad --full-screen
bad --full-screen yes
bad --music
bad --music yes
bad --runahead 2
bad --bind-key B=1B
bad --bind-key B=100
bad --bind-button START=0003
bad --bind-button NOPE=0001
# --help is the engine's input filename here, not the game option. The next --help is ours.
"$bin" --input --help --music off --music=on --full-screen on --runahead 1 --bind-key B=56 --bind-button X=0001 --help >/dev/null
