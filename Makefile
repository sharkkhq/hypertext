# Hypertext — Freestanding Dual-Arch WHATWG HTML Living Standard Engine
# Written in Hydro & contract-proven portable Sapphire Assembly (x86_64 + AArch64, 6-ABI)

SAPPHIRE  ?= $(HOME)/Projects/sapphire/sapphire
HYDRO     ?= $(HOME)/Projects/sapphire/hydro
BUILD_DIR ?= build
QEMU_A64  ?= qemu-aarch64
QEMU_X64  ?= qemu-x86_64
PYTHON    ?= python3

UNAME_S := $(shell uname -s)
UNAME_M := $(shell uname -m)
ifeq ($(UNAME_S),Darwin)
  HOST_ABI := darwin_a64
else ifeq ($(UNAME_M),aarch64)
  HOST_ABI := aapcs64
else ifeq ($(UNAME_M),arm64)
  HOST_ABI := aapcs64
else
  HOST_ABI := sysv_x64
endif

HT_HYDRO_ASM := \
	hypertext/atoms_defs.asm \
	hypertext/encoding_defs.asm \
	hypertext/dom.asm \
	hypertext/encoding.asm \
	hypertext/tokenizer.asm \
	hypertext/tree.asm

HT_ASM_HAND := \
	hypertext/rt.asm \
	hypertext/scan.asm \
	hypertext/tables.asm

HT_ALL_ASM := $(HT_ASM_HAND) $(HT_HYDRO_ASM) hypertext/lib.asm

.PHONY: all tables hydro check check-hand cli c-api test bench clean

all: tables hydro check

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

tables: hypertext/tables.asm src/atoms_defs.hydro src/encoding_defs.hydro

hypertext/tables.asm src/atoms_defs.hydro src/encoding_defs.hydro: tools/gen_tables.py tools/single_byte_tables.py tools/encoding_meta.py
	$(PYTHON) tools/gen_tables.py

hypertext/atoms_defs.asm: src/atoms_defs.hydro
	$(HYDRO) compile -t portable --reproducible $< -o $@

hypertext/encoding_defs.asm: src/encoding_defs.hydro
	$(HYDRO) compile -t portable --reproducible $< -o $@

hypertext/dom.asm: src/dom.hydro hypertext/atoms_defs.asm hypertext/tables.asm hypertext/rt.asm
	$(HYDRO) compile -t portable --reproducible $< -o $@

hypertext/encoding.asm: src/encoding.hydro hypertext/encoding_defs.asm hypertext/dom.asm hypertext/tables.asm
	$(HYDRO) compile -t portable --reproducible $< -o $@

hypertext/tokenizer.asm: src/tokenizer.hydro hypertext/atoms_defs.asm hypertext/tables.asm hypertext/scan.asm hypertext/dom.asm
	$(HYDRO) compile -t portable --reproducible $< -o $@

hypertext/tree.asm: src/tree.hydro hypertext/atoms_defs.asm hypertext/tables.asm hypertext/dom.asm hypertext/tokenizer.asm hypertext/scan.asm
	$(HYDRO) compile -t portable --reproducible $< -o $@

hypertext/serialize.asm: src/serialize.hydro hypertext/atoms_defs.asm hypertext/tables.asm hypertext/dom.asm hypertext/rt.asm
	$(HYDRO) compile -t portable --reproducible $< -o $@

hydro: $(HT_HYDRO_ASM)

check-hand: $(HT_ASM_HAND)
	@for f in $(HT_ASM_HAND); do \
		echo "Checking $$f ..."; \
		$(SAPPHIRE) check --target sysv_x64,aapcs64 --check-unemitted --std-pin --pin-safe --lint --fmt "$$f" || exit 1; \
	done

check: $(HT_ALL_ASM)
	@for f in $(HT_ASM_HAND); do \
		echo "Checking $$f ..."; \
		$(SAPPHIRE) check --target sysv_x64,aapcs64 --check-unemitted --std-pin --pin-safe --lint --fmt "$$f" || exit 1; \
	done
	@for f in $(HT_HYDRO_ASM); do \
		echo "Checking $$f ..."; \
		$(SAPPHIRE) check --target sysv_x64,aapcs64 --check-unemitted --std-pin --pin-safe "$$f" || exit 1; \
	done

clean:
	rm -rf $(BUILD_DIR)
