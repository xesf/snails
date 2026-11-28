#!/bin/sh
# One-time audio migration (docs/PLAN.md 5.1): legacy mp3 -> 16-bit PCM WAV masters in assets/src.
# This is the only step that uses an external tool (ffmpeg); the build itself never does.
# Files ffmpeg cannot decode (sfx/caption-show.mp3 is truncated) are recovered from the compiled
# XNA SoundEffect (.xnb) of the original build, which holds uncompressed PCM.
#
# Usage: tools/scripts/import_audio.sh <legacy-dir> <src-dir> <xnb-content-dir> <snailsc>
#   e.g. tools/scripts/import_audio.sh assets/legacy assets/src ../SnailsGame/Snails/Snails/Content build/tools/snailsc/snailsc
set -eu
LEGACY="$1"; SRC="$2"; XNB="$3"; SNAILSC="$4"
command -v ffmpeg >/dev/null || { echo "ffmpeg not found" >&2; exit 1; }
ok=0; recovered=0; failed=0
cd "$LEGACY"
for f in $(find sfx musics -name '*.mp3' | LC_ALL=C sort); do
  out="$SRC/${f%.mp3}.wav"
  case "$out" in /*) ;; *) out="$OLDPWD/$out" ;; esac
  mkdir -p "$(dirname "$out")"
  # Keep the original sample rate and channel count; decode to 16-bit PCM.
  if ffmpeg -v error -y -i "$f" -map_metadata -1 -c:a pcm_s16le "$out" 2>/dev/null; then
    ok=$((ok + 1))
  else
    xnb="$XNB/${f%.mp3}.xnb"
    case "$xnb" in /*) ;; *) xnb="$OLDPWD/$xnb" ;; esac
    s="$SNAILSC"; case "$s" in /*) ;; *) s="$OLDPWD/$s" ;; esac
    if [ -f "$xnb" ] && "$s" xnb-sound "$xnb" "$out" >/dev/null; then
      echo "recovered from XNB: $f"
      recovered=$((recovered + 1))
    else
      echo "FAILED: $f" >&2
      failed=$((failed + 1))
    fi
  fi
done
echo "import_audio: $ok converted, $recovered recovered from XNB, $failed failed"
[ "$failed" -eq 0 ]
