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
GATES=${*:-G1 G2}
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
