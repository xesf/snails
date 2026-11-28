#!/bin/sh
# Runs the reference build of the original game with the harness on (see ReferenceHarness.cs).
# Usage: tools/reference/run.sh <work dir> <screenshot dir> <frames, e.g. 60,120,300> [exit after frame]
set -eu
WORK="$(cd "$1" && pwd)"
OUT="$2"
SHOTS="$3"
EXIT_AFTER="${4:-}"
EXE="$(cat "$WORK/exe-path" 2>/dev/null || true)"
[ -n "$EXE" ] && [ -f "$EXE" ] || { echo "no reference build in $WORK: run 'make reference' first" >&2; exit 1; }
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
if [ -z "$EXIT_AFTER" ]; then
  EXIT_AFTER=$(echo "$SHOTS" | tr ',' '\n' | sort -n | tail -1)
fi
case "$(uname -s)" in
  Darwin) LIBS="$WORK/src/Snails/Libs/fnalibs/osx"; export DYLD_LIBRARY_PATH="$LIBS${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}" ;;
  *)      LIBS="$WORK/src/Snails/Libs/fnalibs/lib64"; export LD_LIBRARY_PATH="$LIBS${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ;;
esac
cd "$(dirname "$EXE")"
SNAILS_REF=1 SNAILS_REF_SEED="${SNAILS_REF_SEED:-1}" SNAILS_REF_DIR="$OUT" SNAILS_REF_SHOTS="$SHOTS" \
  SNAILS_REF_EXIT_AFTER="$EXIT_AFTER" mono "$EXE"
