# Snails native port: convenience targets around CMake and snailsc. `make help` lists them.
#
# Variables (override on the command line, e.g. `make BUILD_TYPE=Release`):
#   BUILD_TYPE  Debug or Release (default Debug)
#   BUILD_DIR   build directory (default build, or build-release for Release)
#   ORIGINAL    compiled content of the original game, used once by `make import`
#               (sprite fonts and the one sound that only exists compiled)

BUILD_TYPE ?= Debug
ifeq ($(BUILD_TYPE),Release)
BUILD_DIR ?= build-release
else
BUILD_DIR ?= build
endif
ORIGINAL   ?= ../SnailsGame/Snails/Snails/Content
SNAILSGAME ?= ../SnailsGame
REF_DIR    := $(BUILD_DIR)/reference
REF_SHOTS  ?= 60,180,300
LEGACY     := assets/legacy
SRC        := assets/src
# PACKS: where `make packs` writes (needs assets/src). CONTENT: the packs the game runs on: those, if built, else the
# compiled packs committed in content/.
PACKS      := $(BUILD_DIR)/content
CONTENT    := $(if $(wildcard $(PACKS)/core.spk),$(PACKS),content)
SNAILSC    := $(BUILD_DIR)/tools/snailsc/snailsc
VIEWER     := $(BUILD_DIR)/apps/snails-viewer
JOBS       ?= $(shell sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)

GENERATOR := $(shell command -v ninja >/dev/null 2>&1 && echo "-G Ninja")

.PHONY: all build configure test unit content dist-content import verify packs play shots run run-soft compare golden \
        reference reference-shots release clean distclean help

all: build

help:
	@echo "Build"
	@echo "  make [build]        configure and build everything ($(BUILD_TYPE), in $(BUILD_DIR))"
	@echo "  make release        optimized build in build-release"
	@echo "  make test           build, then run all tests (unit + content tests when assets exist)"
	@echo "  make unit           build, then run only the unit tests"
	@echo "Content"
	@echo "  make import         one-time: assets/legacy -> assets/src (refuses if assets/src exists; FORCE=1)"
	@echo "  make verify         integrity checks on assets/src"
	@echo "  make packs          assets/src -> $(PACKS)/*.spk"
	@echo "  make content        verify + packs"
	@echo "  make dist-content   rebuild the committed packs and Vita art in content/ (needs assets/src)"
	@echo "Run"
	@echo "  make play           the game in a window (Metal)"
	@echo "  make shots          the game headless on the software renderer; PNGs in $(BUILD_DIR)/shots"
	@echo "                      (FRAMES=n, SHOT_EVERY=k, CLICKS='frame,x,y ...')"
	@echo "  make run            viewer with the Metal renderer"
	@echo "  make run-soft       viewer with the software renderer"
	@echo "  make compare        render one frame with both renderers and diff them"
	@echo "  make golden         rewrite tests/golden after an intended rendering change"
	@echo "Original game (needs mono, x86_64)"
	@echo "  make reference      export $(SNAILSGAME) (branch next), add the harness, build it"
	@echo "  make reference-shots  run it deterministically, save frames $(REF_SHOTS) to $(REF_DIR)/shots"
	@echo "Clean"
	@echo "  make clean          remove build outputs (keeps the configured build directory)"
	@echo "  make distclean      remove $(BUILD_DIR) entirely"

$(BUILD_DIR)/CMakeCache.txt:
	cmake -S . -B $(BUILD_DIR) $(GENERATOR) -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)

configure: $(BUILD_DIR)/CMakeCache.txt

build: configure
	cmake --build $(BUILD_DIR) --parallel $(JOBS)

release:
	$(MAKE) build BUILD_TYPE=Release

test: build
	ctest --test-dir $(BUILD_DIR) --output-on-failure

unit: build
	$(BUILD_DIR)/tests/snails_tests

# --- Content -------------------------------------------------------------------------------------

import: build
	@if [ -d "$(SRC)" ] && [ -z "$(FORCE)" ]; then \
	  echo "$(SRC) already exists and may hold edits; run 'make import FORCE=1' to rebuild it from $(LEGACY)"; \
	  exit 1; fi
	@test -d "$(LEGACY)" || { echo "$(LEGACY) is missing (see docs/ASSETS.md)"; exit 1; }
	rm -rf $(SRC)
	$(SNAILSC) import-legacy $(LEGACY) $(SRC)
	tools/scripts/import_audio.sh $(LEGACY) $(SRC) $(ORIGINAL) $(SNAILSC)
	$(SNAILSC) import-fonts $(ORIGINAL)/fonts $(SRC)

verify: build
	$(SNAILSC) verify $(SRC)

packs: build
	$(SNAILSC) build $(SRC) $(PACKS)

content: verify packs

# The compiled packs and the Vita's art are committed in content/ (the releases are built from them). Refresh them
# after the assets change, from a checkout that has assets/src.
dist-content: build verify
	$(SNAILSC) build $(SRC) content
	python3 tools/scripts/make_vita_livearea.py --out content/vita/livearea
	SNAILS_CONTENT=content python3 tools/scripts/make_vita_manual.py --snails $(GAME) --out content/vita/manual

# --- Run -----------------------------------------------------------------------------------------

$(CONTENT)/core.spk:
	$(MAKE) packs  # only when neither build/content nor content/ has packs

GAME       := $(BUILD_DIR)/apps/snails
FRAMES     ?= 600
SHOT_EVERY ?= 60
CLICKS     ?=

play: build $(CONTENT)/core.spk
	SNAILS_CONTENT=$(CONTENT) $(GAME)

shots: build $(CONTENT)/core.spk
	SNAILS_CONTENT=$(CONTENT) $(GAME) --headless --frames $(FRAMES) --shot-every $(SHOT_EVERY) \
		$(foreach c,$(CLICKS),--click $(c)) --out $(BUILD_DIR)/shots

run: build $(CONTENT)/core.spk
	SNAILS_CONTENT=$(CONTENT) $(VIEWER)

run-soft: build $(CONTENT)/core.spk
	SNAILS_CONTENT=$(CONTENT) $(VIEWER) --soft

compare: build $(CONTENT)/core.spk
	SNAILS_CONTENT=$(CONTENT) $(VIEWER) --compare $(BUILD_DIR)/compare

golden: build
	SNAILS_UPDATE_GOLDEN=1 $(BUILD_DIR)/tests/snails_tests golden
	@echo "Check the images in tests/golden before committing them."

# --- Original game (reference for parity checks) ---------------------------------------------------

reference:
	tools/reference/setup.sh $(SNAILSGAME) $(REF_DIR)

reference-shots:
	tools/reference/run.sh $(REF_DIR) $(REF_DIR)/shots $(REF_SHOTS)

# --- Clean ---------------------------------------------------------------------------------------

clean:
	@if [ -f $(BUILD_DIR)/CMakeCache.txt ]; then cmake --build $(BUILD_DIR) --target clean; fi
	rm -rf $(PACKS) $(BUILD_DIR)/compare $(BUILD_DIR)/import-test $(BUILD_DIR)/packs-test

distclean:
	rm -rf $(BUILD_DIR)
