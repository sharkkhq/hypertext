# Hypertext — Freestanding Dual-Arch WHATWG HTML Living Standard Engine
# Written in Hydro & contract-proven portable Sapphire Assembly (x86_64 + AArch64, 6-ABI)

SAPPHIRE     ?= $(HOME)/Projects/sapphire/sapphire
HYDRO        ?= $(HOME)/Projects/sapphire/hydro
ESPRESSO_DIR ?= /home/sky/Projects/espresso
BUILD_DIR    ?= build
QEMU_A64  ?= qemu-aarch64
QEMU_X64  ?= qemu-x86_64
PYTHON    ?= python3
CC        ?= gcc
CC_A64    ?= aarch64-linux-gnu-gcc
AR        ?= ar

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
	hypertext/tree.asm \
	hypertext/serialize.asm \
	hypertext/api.asm

HT_ASM_HAND := \
	hypertext/rt.asm \
	hypertext/scan.asm \
	hypertext/tables.asm \
	hypertext/cjk_tables.asm \
	hypertext/lib.asm \
	cli/hypertext.asm

HT_ALL_ASM := $(HT_ASM_HAND) $(HT_HYDRO_ASM) hypertext/c_abi.asm

CHECK_FLAGS := --target sysv_x64,aapcs64 --check-unemitted --std-pin --pin-safe --lint --fmt

.PHONY: all tables hydro check check-hand check-cabi cli c-api test test-espresso bench clean

all: tables hydro check cli c-api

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

hypertext/encoding.asm: src/encoding.hydro hypertext/encoding_defs.asm hypertext/dom.asm hypertext/tables.asm hypertext/cjk_tables.asm hypertext/scan.asm
	$(HYDRO) compile -t portable --reproducible $< -o $@

hypertext/tokenizer.asm: src/tokenizer.hydro hypertext/atoms_defs.asm hypertext/tables.asm hypertext/scan.asm hypertext/dom.asm
	$(HYDRO) compile -t portable --reproducible $< -o $@

hypertext/tree.asm: src/tree.hydro hypertext/atoms_defs.asm hypertext/tables.asm hypertext/dom.asm hypertext/tokenizer.asm hypertext/scan.asm
	$(HYDRO) compile -t portable --reproducible $< -o $@

hypertext/serialize.asm: src/serialize.hydro hypertext/atoms_defs.asm hypertext/tables.asm hypertext/dom.asm hypertext/rt.asm hypertext/scan.asm
	$(HYDRO) compile -t portable --reproducible $< -o $@

hypertext/api.asm: src/api.hydro hypertext/dom.asm hypertext/encoding.asm hypertext/tree.asm hypertext/serialize.asm
	$(HYDRO) compile -t portable --reproducible $< -o $@

hydro: $(HT_HYDRO_ASM)

check-hand: $(HT_ASM_HAND)
	@for f in $(HT_ASM_HAND); do \
		echo "Checking $$f ..."; \
		$(SAPPHIRE) check $(CHECK_FLAGS) "$$f" || exit 1; \
	done

check-cabi: hypertext/c_abi.asm $(HT_HYDRO_ASM) hypertext/lib.asm
	@echo "Checking hypertext/c_abi.asm ..."
	@$(SAPPHIRE) check --emit obj $(CHECK_FLAGS) hypertext/c_abi.asm

check: $(HT_ALL_ASM)
	@$(MAKE) check-hand
	@for f in $(HT_HYDRO_ASM); do \
		echo "Checking $$f ..."; \
		$(SAPPHIRE) check --target sysv_x64,aapcs64 --check-unemitted --std-pin --pin-safe "$$f" || exit 1; \
	done
	@$(MAKE) check-cabi

# ---- Standalone freestanding CLI (x86_64 + AArch64) ----

cli: $(BUILD_DIR)/hypertext_x64 $(BUILD_DIR)/hypertext_a64

$(BUILD_DIR)/hypertext_x64: cli/hypertext.asm $(HT_HYDRO_ASM) hypertext/lib.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --target sysv_x64 cli/hypertext.asm -o $@
	@chmod +x $@

$(BUILD_DIR)/hypertext_a64: cli/hypertext.asm $(HT_HYDRO_ASM) hypertext/lib.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --target aapcs64 cli/hypertext.asm -o $@
	@chmod +x $@

# ---- Freestanding C ABI library (libhypertext.a / libhypertext.so) ----

$(BUILD_DIR)/c_abi_x64.o: hypertext/c_abi.asm $(HT_HYDRO_ASM) hypertext/lib.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --emit obj --prune --target sysv_x64 hypertext/c_abi.asm -o $@
	@test -z "$$(nm -u $@)" || (echo "[FAIL] undefined symbols in $@" >&2; nm -u $@ >&2; exit 1)

$(BUILD_DIR)/c_abi_a64.o: hypertext/c_abi.asm $(HT_HYDRO_ASM) hypertext/lib.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --emit obj --prune --target aapcs64 hypertext/c_abi.asm -o $@
	@test -z "$$(nm -u $@)" || (echo "[FAIL] undefined symbols in $@" >&2; nm -u $@ >&2; exit 1)

$(BUILD_DIR)/libhypertext.a: $(BUILD_DIR)/c_abi_x64.o
	$(AR) rcs $@ $<

$(BUILD_DIR)/libhypertext.so: $(BUILD_DIR)/c_abi_x64.o
	$(CC) -shared -o $@ $<

c-api: $(BUILD_DIR)/libhypertext.a $(BUILD_DIR)/libhypertext.so $(BUILD_DIR)/c_abi_a64.o include/hypertext.h

# ---- Test drivers ----

$(BUILD_DIR)/ht_test_x64.o: tests/ht_test_abi.asm $(HT_HYDRO_ASM) hypertext/lib.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --emit obj --target sysv_x64 tests/ht_test_abi.asm -o $@

$(BUILD_DIR)/ht_test_a64.o: tests/ht_test_abi.asm $(HT_HYDRO_ASM) hypertext/lib.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --emit obj --target aapcs64 tests/ht_test_abi.asm -o $@

$(BUILD_DIR)/tok_driver_x64: tests/tok_driver.c $(BUILD_DIR)/ht_test_x64.o
	$(CC) -O2 $< $(BUILD_DIR)/ht_test_x64.o -o $@

$(BUILD_DIR)/tok_driver_a64: tests/tok_driver.c $(BUILD_DIR)/ht_test_a64.o
	$(CC_A64) -O2 -static $< $(BUILD_DIR)/ht_test_a64.o -o $@

$(BUILD_DIR)/tree_driver_x64: tests/tree_driver.c $(BUILD_DIR)/ht_test_x64.o
	$(CC) -O2 $< $(BUILD_DIR)/ht_test_x64.o -o $@

$(BUILD_DIR)/tree_driver_a64: tests/tree_driver.c $(BUILD_DIR)/ht_test_a64.o
	$(CC_A64) -O2 -static $< $(BUILD_DIR)/ht_test_a64.o -o $@

$(BUILD_DIR)/test_dom_x64: tests/test_dom.asm $(HT_HYDRO_ASM) hypertext/lib.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --target sysv_x64 tests/test_dom.asm -o $@
	@chmod +x $@

$(BUILD_DIR)/test_dom_a64: tests/test_dom.asm $(HT_HYDRO_ASM) hypertext/lib.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --target aapcs64 tests/test_dom.asm -o $@
	@chmod +x $@

$(BUILD_DIR)/enc_cli_x64: tests/enc_cli.asm $(HT_HYDRO_ASM) hypertext/lib.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --target sysv_x64 tests/enc_cli.asm -o $@
	@chmod +x $@

$(BUILD_DIR)/enc_cli_a64: tests/enc_cli.asm $(HT_HYDRO_ASM) hypertext/lib.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --target aapcs64 tests/enc_cli.asm -o $@
	@chmod +x $@

$(BUILD_DIR)/test_c_api_x64: tests/test_c_api.c $(BUILD_DIR)/libhypertext.a include/hypertext.h
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include $< $(BUILD_DIR)/libhypertext.a -o $@

$(BUILD_DIR)/test_c_api_a64: tests/test_c_api.c $(BUILD_DIR)/c_abi_a64.o include/hypertext.h
	$(CC_A64) -std=c99 -O2 -Wall -Wextra -Werror -static -I include $< $(BUILD_DIR)/c_abi_a64.o -o $@

$(BUILD_DIR)/test_c_api_shared: tests/test_c_api.c $(BUILD_DIR)/libhypertext.so include/hypertext.h
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include $< -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lhypertext -o $@

$(BUILD_DIR)/test_fuzz_stress_x64: tests/test_fuzz_stress.c $(BUILD_DIR)/libhypertext.a include/hypertext.h
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include $< $(BUILD_DIR)/libhypertext.a -o $@

$(BUILD_DIR)/test_fuzz_stress_a64: tests/test_fuzz_stress.c $(BUILD_DIR)/c_abi_a64.o include/hypertext.h
	$(CC_A64) -std=c99 -O2 -Wall -Wextra -Werror -static -I include $< $(BUILD_DIR)/c_abi_a64.o -o $@

# ---- Live Espresso JS + Hypertext DOM integration test (x86_64 + AArch64) ----

$(BUILD_DIR)/espresso_x64.o: tests/espresso_c_abi.asm $(ESPRESSO_DIR)/espresso/lib.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --emit obj --prune --target sysv_x64 -I $(ESPRESSO_DIR) tests/espresso_c_abi.asm -o $@
	@test -z "$$(nm -u $@)" || (echo "[FAIL] undefined symbols in $@" >&2; nm -u $@ >&2; exit 1)

$(BUILD_DIR)/espresso_a64.o: tests/espresso_c_abi.asm $(ESPRESSO_DIR)/espresso/lib.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --emit obj --prune --target aapcs64 -I $(ESPRESSO_DIR) tests/espresso_c_abi.asm -o $@
	@test -z "$$(nm -u $@)" || (echo "[FAIL] undefined symbols in $@" >&2; nm -u $@ >&2; exit 1)

$(BUILD_DIR)/libhypertext_a64.so: $(BUILD_DIR)/c_abi_a64.o
	$(CC_A64) -shared -o $@ $<

$(BUILD_DIR)/libespresso_a64.so: $(BUILD_DIR)/espresso_a64.o
	$(CC_A64) -shared -o $@ $<

$(BUILD_DIR)/test_espresso_dom_x64: tests/test_espresso_dom.c $(BUILD_DIR)/libhypertext.a $(BUILD_DIR)/espresso_x64.o include/hypertext.h
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include $< $(BUILD_DIR)/libhypertext.a $(BUILD_DIR)/espresso_x64.o -o $@

$(BUILD_DIR)/test_espresso_dom_a64: tests/test_espresso_dom.c $(BUILD_DIR)/libhypertext_a64.so $(BUILD_DIR)/libespresso_a64.so include/hypertext.h
	$(CC_A64) -std=c99 -O2 -Wall -Wextra -Werror -I include $< -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lhypertext_a64 -lespresso_a64 -o $@

ifneq ($(wildcard $(ESPRESSO_DIR)/espresso/lib.asm),)
test-espresso: $(BUILD_DIR)/test_espresso_dom_x64 $(BUILD_DIR)/test_espresso_dom_a64
	@echo "== Live Espresso JS + Hypertext DOM (x64 + a64) =="
	@$(BUILD_DIR)/test_espresso_dom_x64
	@$(QEMU_A64) -L /usr/aarch64-linux-gnu $(BUILD_DIR)/test_espresso_dom_a64
else
test-espresso:
	@echo "== Live Espresso JS + Hypertext DOM (skip: $(ESPRESSO_DIR)/espresso/lib.asm not found) =="
endif

test: $(BUILD_DIR)/test_dom_x64 $(BUILD_DIR)/test_dom_a64 \
      $(BUILD_DIR)/enc_cli_x64 $(BUILD_DIR)/enc_cli_a64 \
      $(BUILD_DIR)/tok_driver_x64 $(BUILD_DIR)/tok_driver_a64 \
      $(BUILD_DIR)/tree_driver_x64 $(BUILD_DIR)/tree_driver_a64 \
      $(BUILD_DIR)/test_c_api_x64 $(BUILD_DIR)/test_c_api_a64 $(BUILD_DIR)/test_c_api_shared \
      $(BUILD_DIR)/test_fuzz_stress_x64 $(BUILD_DIR)/test_fuzz_stress_a64 \
      $(BUILD_DIR)/hypertext_x64 $(BUILD_DIR)/hypertext_a64
	@echo "== test_dom (x64 + a64) =="
	@$(BUILD_DIR)/test_dom_x64
	@$(QEMU_A64) $(BUILD_DIR)/test_dom_a64
	@echo "== C ABI (x64 static + x64 shared + a64 static) =="
	@$(BUILD_DIR)/test_c_api_x64
	@$(BUILD_DIR)/test_c_api_shared
	@$(QEMU_A64) $(BUILD_DIR)/test_c_api_a64
	@echo "== Streaming diff, deep-nesting & PRNG fuzz (x64 == a64) =="
	@$(BUILD_DIR)/test_fuzz_stress_x64 > $(BUILD_DIR)/fuzz_x64.out
	@$(QEMU_A64) $(BUILD_DIR)/test_fuzz_stress_a64 > $(BUILD_DIR)/fuzz_a64.out
	@cmp $(BUILD_DIR)/fuzz_x64.out $(BUILD_DIR)/fuzz_a64.out
	@cat $(BUILD_DIR)/fuzz_x64.out
	@echo "== CLI smoke (x64 + a64) =="
	@printf '<!doctype html><p id=x>hi &amp; bye<br></p>' > $(BUILD_DIR)/cli_smoke.html
	@$(BUILD_DIR)/hypertext_x64 parse $(BUILD_DIR)/cli_smoke.html > $(BUILD_DIR)/cli_x64.out
	@$(QEMU_A64) $(BUILD_DIR)/hypertext_a64 parse $(BUILD_DIR)/cli_smoke.html > $(BUILD_DIR)/cli_a64.out
	@cmp $(BUILD_DIR)/cli_x64.out $(BUILD_DIR)/cli_a64.out
	@echo "== html5lib encoding + tokenizer suites =="
	@if [ -f /tmp/opencode/html5lib-tests/encoding/tests1.dat ]; then $(PYTHON) tools/run_encoding_tests.py; else echo "  (skip: /tmp/opencode/html5lib-tests/encoding missing)"; fi
	@if [ -d /tmp/opencode/html5lib-tests/tokenizer ]; then $(PYTHON) tools/run_tokenizer_tests.py; else echo "  (skip: /tmp/opencode/html5lib-tests/tokenizer missing)"; fi
	@echo "== WPT tree-construction suite =="
	@if [ -d /tmp/opencode/wpt-html/html/syntax/parsing/resources ]; then $(PYTHON) tools/run_tree_tests.py; else echo "  (skip: /tmp/opencode/wpt-html missing)"; fi
	@$(MAKE) test-espresso
	@echo "ALL TESTS PASSED"

bench: $(BUILD_DIR)/hypertext_x64
	@$(BUILD_DIR)/hypertext_x64 bench AGENTS.md

clean:
	rm -rf $(BUILD_DIR)
