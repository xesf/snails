#!/bin/sh
# Builds the original game (SnailsGame, FNA build) with the reference harness, for pixel and trace
# parity checks (docs/PLAN.md section 8). Needs mono (msbuild) and runs on x86_64 macOS or Linux.
#
# The original repository is not modified: the chosen revision is exported with `git archive`.
#
# Usage: tools/reference/setup.sh <SnailsGame repo> <work dir>
#   e.g. tools/reference/setup.sh ../SnailsGame build/reference
set -eu
REPO="$(cd "$1" && pwd)"
WORK="$2"
HERE="$(cd "$(dirname "$0")" && pwd)"
REV="${SNAILS_REF_REV:-next}"

mkdir -p "$WORK"
WORK="$(cd "$WORK" && pwd)"
SRC="$WORK/src"
if [ ! -d "$SRC" ]; then
  mkdir -p "$SRC"
  git -C "$REPO" archive "$REV" | tar -x -C "$SRC"
  echo "exported $REV to $SRC"
fi

# --- Patch (idempotent; every substitution must apply exactly once) ---------------------------------
G="$SRC/Snails"
cp "$HERE/ReferenceHarness.cs" "$G/BrainEngine/ReferenceHarness.cs"

apply() {  # file marker perl-substitution
  file="$1"; marker="$2"; subst="$3"
  if grep -q "$marker" "$file"; then return; fi
  perl -0pi -e "$subst" "$file"
  grep -q "$marker" "$file" || { echo "patch failed: $file ($marker)" >&2; exit 1; }
}

apply "$G/BrainEngine/BrainEngine.FNA.csproj" "ReferenceHarness.cs" \
  's|(<Compile Include="BrainGame.cs" />)|$1\r\n    <Compile Include="ReferenceHarness.cs" />|'
apply "$G/BrainEngine/BrainGame.cs" "ReferenceHarness.Seed" \
  's|this\._rand = new Random\(DateTime\.Now\.Millisecond\);|this._rand = new Random(ReferenceHarness.Enabled ? ReferenceHarness.Seed : DateTime.Now.Millisecond);|'
apply "$G/BrainEngine/BrainGame.cs" "ReferenceHarness.FixedTime" \
  's|this\._gameTime\.Update\(gameTime\);|this._gameTime.Update(ReferenceHarness.FixedTime(gameTime));|'
apply "$G/BrainEngine/BrainGame.cs" "ReferenceHarness.AfterDraw" \
  's|(this\._screenNavigator\.Draw\(\);\s*base\.Draw\(gameTime\);)|$1\r\n            ReferenceHarness.AfterDraw(this, this.GraphicsDevice);|'
apply "$G/SnailsEngine/SnailsGame.cs" "ReferenceHarness.Enabled" \
  's|(_graphicsManager\.SynchronizeWithVerticalRetrace = SnailsGame\.GameSettings\.UseVSync;)|if (TwoBrainsGames.BrainEngine.ReferenceHarness.Enabled) _graphicsManager.IsFullScreen = false;\r\n            $1|'

echo "harness patched into $G"
[ "${SNAILS_REF_PATCH_ONLY:-}" = 1 ] && exit 0

# --- Build -----------------------------------------------------------------------------------------
command -v msbuild >/dev/null || { echo "msbuild not found: install mono (brew install mono)" >&2; exit 1; }
command -v mono >/dev/null || { echo "mono not found" >&2; exit 1; }
cd "$G"
msbuild Snails.FNA.sln /p:Configuration=Debug /v:minimal /nologo
EXE="$(find "$G/Snails/bin" -name 'Snails.exe' | head -1)"
[ -n "$EXE" ] || { echo "build produced no Snails.exe" >&2; exit 1; }
echo "$EXE" > "$WORK/exe-path"
echo "reference build ready: $EXE"
