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

.PHONY: all mwmd debug baseline test figures clean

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

# Regenerate every figure in media/ from the stored results (no MPI needed,
# except media/hero.gif, which needs the XYZ dumps from results/v0.4/hero/run.sh)
figures:
	python3 scripts/plot_imbalance.py results/v0.3/slab_p8/off_t1/out.csv results/v0.3/slab_p8/count_t1/out.csv results/v0.3/slab_p8/time_t1/out.csv -o media/imbalance_p8.png
	python3 scripts/plot_walls.py results/v0.3/slab_p8/off_t1 results/v0.3/slab_p8/count_t1 results/v0.3/slab_p8/time_t1 -o media/walls_p8.png
	python3 scripts/plot_interval.py results/v0.4/interval_p8 -o media/interval_p8.png
	python3 scripts/plot_energy.py results/v0.4/validation/off/out.csv results/v0.4/validation/count/out.csv results/v0.4/validation/time/out.csv -o media/energy.png
	python3 scripts/plot_scaling.py results/v0.4.1/scaling_local -o media/scaling_local.png
	python3 scripts/make_diagram.py -o media/method.png
	python3 scripts/plot_imbalance.py results/v0.5/e2_modes_p16/off_t1/out.csv results/v0.5/e2_modes_p16/count_t1/out.csv results/v0.5/e2_modes_p16/time_t1/out.csv -o media/imbalance_p16.png
	python3 scripts/plot_walls.py results/v0.5/e2_modes_p16/off_t1 results/v0.5/e2_modes_p16/count_t1 results/v0.5/e2_modes_p16/time_t1 -o media/walls_p16.png
	python3 scripts/plot_interval.py results/v0.5/e3_interval_p16_count -o media/interval_p16.png
	python3 scripts/plot_fraction.py results/v0.5/e4_fraction_p16 -o media/fraction_p16.png --bars media/fraction_bars_p16.png
	python3 scripts/plot_scaling.py results/v0.5/e5_scaling -o media/scaling_p64.png
	if ls results/v0.4/hero/count/dump_*.xyz >/dev/null 2>&1; then \
	  python3 scripts/make_hero.py results/v0.4/hero/off results/v0.4/hero/count -o media/hero.gif; fi

clean:
	rm -rf $(BUILD)
