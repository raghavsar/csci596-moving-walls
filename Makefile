# Moving Walls MD -- build and test.
#   make            build/mwmd          (optimized)
#   make debug      build/mwmd_debug    (-O0 -g, -DMWMD_DEBUG run-time checks)
#   make baseline   build/pmd_irecv_16, build/pmd_irecv_8 (Assignment 4 code)
#   make test       validation gates (tests/run_gates.sh)
# Override the compiler/launcher, e.g. on CARC:  make MPICC=mpicc
MPICC   ?= mpicc
CFLAGS  ?= -O2
WARN     = -Wall -Wextra
STD      = -std=gnu11
LDLIBS   = -lm
BUILD    = build
SRC      = src/mwmd.c src/geom.c src/io.c src/balance.c
HDR      = src/mwmd.h

.PHONY: all mwmd debug baseline test clean

all: mwmd

mwmd: $(BUILD)/mwmd
debug: $(BUILD)/mwmd_debug

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/mwmd: $(SRC) $(HDR) | $(BUILD)
	$(MPICC) $(STD) $(CFLAGS) $(WARN) $(WERROR) -o $@ $(SRC) $(LDLIBS)

$(BUILD)/mwmd_debug: $(SRC) $(HDR) | $(BUILD)
	$(MPICC) $(STD) -O0 -g $(WARN) $(WERROR) -DMWMD_DEBUG -o $@ $(SRC) $(LDLIBS)

# Baseline = Assignment-4 pmd_irecv.c compiled UNCHANGED (same CFLAGS as
# mwmd, so G2 compares like with like).  pmd.h hard-codes vproc={2,2,4};
# the 8-rank variant is a generated copy of pmd.h with vproc={2,2,2}.
baseline: $(BUILD)/pmd_irecv_16 $(BUILD)/pmd_irecv_8

$(BUILD)/pmd_irecv_16: baseline/pmd_irecv.c baseline/pmd.h | $(BUILD)
	$(MPICC) $(CFLAGS) -o $@ baseline/pmd_irecv.c $(LDLIBS)

$(BUILD)/pmd_irecv_8: baseline/pmd_irecv.c baseline/pmd.h | $(BUILD)
	mkdir -p $(BUILD)/baseline8
	cp baseline/pmd_irecv.c $(BUILD)/baseline8/pmd_irecv.c
	sed -e 's/int vproc\[3\] = {2,2,4}, nproc = 16;/int vproc[3] = {2,2,2}, nproc = 8;/' \
	    baseline/pmd.h > $(BUILD)/baseline8/pmd.h
	grep -q 'vproc\[3\] = {2,2,2}, nproc = 8;' $(BUILD)/baseline8/pmd.h
	$(MPICC) $(CFLAGS) -o $@ $(BUILD)/baseline8/pmd_irecv.c $(LDLIBS)

test:
	bash tests/run_gates.sh

clean:
	rm -rf $(BUILD)
