#!/usr/bin/env bash
#----------------------------------------------------------------------
# Validation gates for mwmd (see docs/VALIDATION.md).
#   bash tests/run_gates.sh            # all implemented gates
#   bash tests/run_gates.sh G2 G4      # a subset
# Environment:
#   MPIRUN   launcher (default: "mpirun --oversubscribe"; on CARC: "srun")
#----------------------------------------------------------------------
set -u
cd "$(dirname "$0")/.."
ROOT=$PWD
MPIRUN=${MPIRUN:-mpirun --oversubscribe}
WORK=$ROOT/tests/_work
mkdir -p "$WORK"
GATES=${*:-G1 G2 G3 G4 G5}
RESULTS=()
NFAIL=0

pass() { RESULTS+=("$1|PASS|$2"); echo "[$1] PASS  $2"; }
fail() { RESULTS+=("$1|FAIL|$2"); echo "[$1] FAIL  $2"; NFAIL=$((NFAIL+1)); }

# Energy lines printed by pmd/mwmd: "%9.6f %9.6f %9.6f %9.6f"
energies() {
  grep -E '^ *-?[0-9]+\.[0-9]{6} +-?[0-9]+\.[0-9]{6} +-?[0-9]+\.[0-9]{6} +-?[0-9]+\.[0-9]{6} *$' "$1"
}

#----------------------------------------------------------------------
gate_G1() {  # Clean build of our code with -Wall -Wextra -Werror
  local log=$WORK/g1_build.log
  make -s clean >/dev/null 2>&1
  if make -s mwmd debug WERROR=-Werror >"$log" 2>&1; then
    if grep -qi "warning" "$log"; then
      fail G1 "warnings in build log ($log)"
    else
      pass G1 "mwmd and mwmd_debug: -Wall -Wextra -Werror, 0 warnings"
    fi
  else
    fail G1 "build failed ($log)"
  fi
}

#----------------------------------------------------------------------
gate_G2() {  # LB off + uniform walls + uniform density == pmd_irecv
  if ! make -s baseline >"$WORK/g2_build.log" 2>&1; then
    fail G2 "baseline build failed ($WORK/g2_build.log)"; return
  fi
  make -s mwmd >/dev/null 2>&1
  local P d nref nbad nbadref detail="" ok=1
  for P in 8 16; do
    d=$WORK/g2_$P; rm -rf "$d"; mkdir -p "$d"
    cp tests/g2/pmd.in "$d/"
    (cd "$d" && $MPIRUN -n $P "$ROOT/build/pmd_irecv_$P" >baseline.out 2>&1)
    (cd "$d" && $MPIRUN -n $P "$ROOT/build/mwmd" "$ROOT/tests/g2/mwmd$P.in" >mwmd.out 2>&1)
    energies "$d/baseline.out" >"$d/e_base"
    energies "$d/mwmd.out"     >"$d/e_mwmd"
    nref=$(wc -l <"$d/e_base" | tr -d ' ')
    if [ "$nref" -eq 0 ]; then ok=0; detail+="P=$P: baseline printed no energies; "; continue; fi
    nbad=$(diff "$d/e_base" "$d/e_mwmd" | grep -c '^<')
    if [ "$nbad" -ne 0 ] || [ "$(wc -l <"$d/e_mwmd" | tr -d ' ')" -ne "$nref" ]; then
      ok=0; detail+="P=$P: $nbad/$nref lines differ; "
    else
      detail+="P=$P: $nref/$nref energy lines identical; "
    fi
    # Informational: does today's baseline still match the stored reference?
    if [ -f "tests/reference/pmd_irecv_$P.out" ]; then
      nbadref=$(diff <(energies "tests/reference/pmd_irecv_$P.out") "$d/e_base" | grep -c '^<')
      [ "$nbadref" -ne 0 ] && detail+="(note: baseline differs from stored reference in $nbadref lines) "
    fi
  done
  if [ $ok -eq 1 ]; then pass G2 "$detail"; else fail G2 "$detail"; fi
}

#----------------------------------------------------------------------
# Helper: run mwmd on $1 ranks in a fresh dir $2 with extra args
run_mwmd() {
  local P=$1 d=$2 exe=$3; shift 3
  rm -rf "$d"; mkdir -p "$d"
  (cd "$d" && $MPIRUN -n "$P" "$ROOT/build/$exe" "$ROOT/tests/g34/slab.in" csv=out.csv "$@" >out.txt 2>&1)
}
LONG=${LONG:-10000}   # steps of the long drift runs

#----------------------------------------------------------------------
gate_G3() {  # Conservation: exact atom count every step, drift on vs off
  make -s mwmd debug >/dev/null 2>&1
  local d=$WORK/g3 detail="" ok=1 r
  # (a) debug build: count + ownership asserted after EVERY atom_move
  run_mwmd 8 "$d/debug_uniform" mwmd_debug steps=2000
  [ $? -eq 0 ] && grep -q "CPU & COMT" "$d/debug_uniform/out.txt" || { ok=0; detail+="debug uniform walls aborted; "; }
  run_mwmd 8 "$d/debug_jitter" mwmd_debug steps=2000 wall_jitter=0.2 wall_seed=7
  [ $? -eq 0 ] && grep -q "CPU & COMT" "$d/debug_jitter/out.txt" || { ok=0; detail+="debug jittered walls aborted; "; }
  [ $ok -eq 1 ] && detail+="debug: count+ownership checked every step (2x2000 steps, P=8); "
  if [ -f "$ROOT/src/balance.c" ]; then
    # (a') debug build with moving walls: min-width clamp active (16 strips of a 41-sigma box),
    #      3-axis walls with the time metric, 3-axis walls with damping
    local c
    for c in "clamp 16 vproc=16,1,1 lb_mode=count" \
             "time3d 8 vproc=2,2,2 lb_axes=xyz lb_mode=time" \
             "damp3d 16 vproc=4,2,2 lb_axes=xyz lb_mode=count lb_alpha=0.5"; do
      set -- $c
      local name=$1 np=$2; shift 2
      run_mwmd "$np" "$d/debug_$name" mwmd_debug steps=1000 lb_every=10 "$@"
      grep -q "CPU & COMT" "$d/debug_$name/out.txt" || { ok=0; detail+="debug $name aborted; "; }
    done
    [ $ok -eq 1 ] && detail+="debug with moving walls (K=10, 1000 steps): min-width clamp P=16, xyz time P=8, xyz damped P=16; "
  fi
  # (b) LB off long run: reference drift for the LB-on comparison
  run_mwmd 8 "$d/off" mwmd steps=$LONG step_avg=100
  detail+="LB off drift: $(python3 tests/gatecheck.py drift "$d/off/out.csv"); "
  if [ -f "$ROOT/src/balance.c" ]; then
    run_mwmd 8 "$d/on" mwmd steps=$LONG step_avg=100 lb_mode=count lb_every=50
    r=$(python3 tests/gatecheck.py drift-compare "$d/off/out.csv" "$d/on/out.csv" --factor 2) || ok=0
    detail+="LB on vs off: $r; "
  else
    detail+="(LB-on comparison: rebalancer not built yet); "
  fi
  if [ $ok -eq 1 ]; then pass G3 "$detail"; else fail G3 "$detail"; fi
}

#----------------------------------------------------------------------
gate_G4() {  # Arbitrary fixed walls give the same trajectory as uniform walls
  make -s mwmd >/dev/null 2>&1
  local d=$WORK/g4 detail="" ok=1 r
  run_mwmd 8  "$d/u8"  mwmd
  run_mwmd 8  "$d/j8"  mwmd wall_jitter=0.2 wall_seed=11
  run_mwmd 16 "$d/j16" mwmd vproc=4,2,2 wall_jitter=0.2 wall_seed=12
  run_mwmd 16 "$d/x16" mwmd vproc=8,2,1 walls_x=3,6,9,20,28,33,38 wall_jitter=0.2 wall_seed=13
  run_mwmd 1  "$d/s1"  mwmd vproc=1,1,1
  local cases="j8 j16 x16 s1"
  if [ -f "$ROOT/src/balance.c" ]; then
    # moving walls must not change the physics either (rebalance every 10 steps)
    run_mwmd 8  "$d/m8"  mwmd vproc=8,1,1 lb_mode=count lb_every=10
    run_mwmd 8  "$d/t8"  mwmd vproc=2,2,2 lb_axes=xyz lb_mode=time lb_every=10
    run_mwmd 16 "$d/c16" mwmd vproc=4,2,2 lb_axes=xyz lb_mode=count lb_every=10 lb_alpha=0.5
    cases+=" m8 t8 c16"
  fi
  for c in $cases; do
    r=$(python3 tests/gatecheck.py compare "$d/u8/out.csv" "$d/$c/out.csv" --rtol 1e-8) || ok=0
    detail+="$c vs u8: $r; "
  done
  run_mwmd 8 "$d/u8long" mwmd steps=$LONG step_avg=100
  run_mwmd 8 "$d/j8long" mwmd steps=$LONG step_avg=100 wall_jitter=0.2 wall_seed=11
  r=$(python3 tests/gatecheck.py drift-compare "$d/u8long/out.csv" "$d/j8long/out.csv" --factor 2) || ok=0
  detail+="long drift jitter vs uniform: $r; "
  r=$(python3 tests/gatecheck.py drift-compare "$d/j8long/out.csv" "$d/u8long/out.csv" --factor 2) || ok=0
  detail+="uniform vs jitter: $r"
  if [ $ok -eq 1 ]; then pass G4 "$detail"; else fail G4 "$detail"; fi
}

#----------------------------------------------------------------------
gate_G5() {  # Speed: LB on is not slower than off by more than its rebalance time
  make -s mwmd >/dev/null 2>&1
  local d=$WORK/g5 t r offs=() ons=()
  for t in 1 2 3; do
    run_mwmd 8 "$d/off$t" mwmd steps=3000 step_avg=100 vproc=8,1,1 slab_frac=0.25
    run_mwmd 8 "$d/on$t"  mwmd steps=3000 step_avg=100 vproc=8,1,1 slab_frac=0.25 lb_mode=count lb_every=50
    offs+=("$d/off$t/out.csv"); ons+=("$d/on$t/out.csv")
  done
  local ok=1 detail=""
  r=$(python3 tests/gatecheck.py speed --off "${offs[@]}" --on "${ons[@]}" --tol 0.05) || ok=0
  detail+="x walls, P=8: $r; "
  offs=(); ons=()
  for t in 1 2 3; do  # 3-axis walls on a 4x2x1 grid
    run_mwmd 8 "$d/off3d$t" mwmd steps=3000 step_avg=100 vproc=4,2,1 slab_frac=0.25
    run_mwmd 8 "$d/on3d$t"  mwmd steps=3000 step_avg=100 vproc=4,2,1 slab_frac=0.25 lb_mode=count lb_every=50 lb_axes=xyz
    offs+=("$d/off3d$t/out.csv"); ons+=("$d/on3d$t/out.csv")
  done
  r=$(python3 tests/gatecheck.py speed --off "${offs[@]}" --on "${ons[@]}" --tol 0.05) || ok=0
  detail+="xyz walls, P=4x2x1: $r"
  if [ $ok -eq 1 ]; then pass G5 "$detail"; else fail G5 "$detail"; fi
}

#----------------------------------------------------------------------
for g in $GATES; do
  if declare -f "gate_$g" >/dev/null; then "gate_$g"; else fail "$g" "not implemented"; fi
done

echo
echo "| Gate | Result | Detail |"
echo "|------|--------|--------|"
for r in "${RESULTS[@]}"; do
  IFS='|' read -r g s d <<<"$r"
  echo "| $g | $s | $d |"
done
exit $NFAIL
