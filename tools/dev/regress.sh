#!/usr/bin/env bash
# The game-level regression check (TECHNICAL 15o): scripted runs with the
# player's ROMs, each compared with the same run recorded before on this
# machine. Needs data/ (the ROMs unpacked) and the build current (ninja -C
# build). The recordings come from the ROMs, so they live in ref/regress/
# (never committed). The ROM-free tests are build/core603_tests.
#   tools/dev/regress.sh              every run and the exactness checks
#   tools/dev/regress.sh arcade clear only those runs (no exactness checks)
#   tools/dev/regress.sh --accept [NAME...]   take this machine's new results as the recording
#   tools/dev/regress.sh --list       the runs
# A run passes when the RAM at its end is the same and its pictures differ in
# under 0.1% of their pixels. The pictures that changed: out/regress/changes.png.
# REGRESS_BUILD: another build folder than build/. REGRESS_REF: the recordings'
# folder. REGRESS_JOBS: programs at once (default 3). REGRESS_EN_NV: an
# EEPROM of the English set (an eeprom.bin of the window's save/getbassur/).
set -uo pipefail
cd "$(dirname "$0")/../.."
. ./core603.conf

export REGRESS_BUILD=${REGRESS_BUILD:-build}
REF=${REGRESS_REF:-ref/regress}
JOBS=${REGRESS_JOBS:-3}
EN_NV=${REGRESS_EN_NV:-ref/nv/getbassur-english.bin}
OUT=out/regress
H=$REGRESS_BUILD/$HEADLESS
EXACT_FRAMES=3600   # the lure under water, being reeled in
# LODGE: the area, the lure, the shore, the cast, under water, reeling in, the shore again
FISH="--frames 4100 --shot 1700,2400,2800,3000,3300,3700,4100 --press $JIT_RACE"
# name | EEPROM (none: a new one, the Japanese set) | arguments
# (--bloom: said here, so that a new default does not hide what else changed)
RUNS=(
  "attract||--frames 8500 --shot 1500,3200,4170,4300,4420,4700,8500 --gpu 640x360 --wide --water arcade"
  "arcade||$FISH --gpu 496x384 --water arcade"
  "clear||$FISH --gpu 640x360 --wide --water clear"
  "enhanced||$FISH --gpu 640x360 --wide --water enhanced"
  "title_en|$EN_NV|--frames 4100 --shot 3300,4100 --gpu 640x360 --wide --water arcade"
)

accept=0; exact=1; want=()
for a in "$@"; do
  case "$a" in
    --accept) accept=1; exact=0 ;;
    --list) for r in "${RUNS[@]}"; do echo "${r%%|*}"; done; exit 0 ;;
    -h|--help) sed -n '2,17p' "$0"; exit 0 ;;
    *) want+=("$a"); exact=0 ;;
  esac
done
[ -x "$H" ] || { echo "$H missing: ninja -C $REGRESS_BUILD"; exit 2; }

names=(); todo=()
for r in "${RUNS[@]}"; do
  if [ ${#want[@]} -gt 0 ] && [[ " ${want[*]} " != *" ${r%%|*} "* ]]; then continue; fi
  names+=("${r%%|*}"); todo+=("$r")
done
known=" $("$0" --list | tr '\n' ' ')"
for w in ${want[@]+"${want[@]}"}; do
  [[ "$known" == *" $w "* ]] || { echo "no run named $w (--list)"; exit 2; }
done

# one check at a time in this folder (out/check.lock; a second waits: it would
# clear the first's runs). As core603's tools/dev/check_lock.sh
if [ "${CHECK_LOCK_HELD:-}" != "$PWD" ]; then
  mkdir -p out
  exec 9>>out/check.lock
  if ! flock -n 9; then
    echo "another check runs in this folder, waiting for it: $(cat out/check.lock)" >&2
    flock -w 3600 9 || { echo "still running after an hour: given up" >&2; exit 3; }
  fi
  echo "$0 $*, pid $$, since $(date '+%F %T')" > out/check.lock
  export CHECK_LOCK_HELD=$PWD
fi

mkdir -p "$OUT"
start=$(date +%s)
jit_pid=
slot() {   # wait until fewer than JOBS programs run (jit_exact.sh is two)
  local n
  while :; do
    n=$(jobs -rp | wc -l)
    if [ -n "$jit_pid" ] && kill -0 "$jit_pid" 2>/dev/null; then n=$((n + 1)); fi
    [ "$n" -ge "$JOBS" ] || return 0
    wait -n
  done
}

run_one() {   # name eeprom args...
  local name=$1 nv=$2 d=$OUT/$1; shift 2
  rm -rf "$d"; mkdir -p "$d/save"
  if [ -n "$nv" ]; then
    [ -f "$nv" ] || { echo "no EEPROM $nv (REGRESS_EN_NV)" > "$d/error"; return; }
    cp "$nv" "$d/save/eeprom.bin"
  fi
  "$H" --dump-ram "$d/ram.bin" --out "$d" --save "$d/save" --no-sound --bloom "$@" > "$d/log.txt" 2>&1 \
    || echo "$HEADLESS failed (exit $?), see $d/log.txt" > "$d/error"
}

if [ $exact = 1 ]; then   # the slowest first
  mkdir -p "$OUT/exact"
  core/tools/dev/jit_exact.sh $EXACT_FRAMES > "$OUT/exact/jit.txt" 2>&1 &
  jit_pid=$!
  # the same run as jit_exact.sh's interpreter (out/x_nojit), but no loop skipped
  { d=$OUT/noskip; rm -rf "$d"; mkdir -p "$d"
    M3_NO_POLL_SKIP=1 M3_NO_JIT=1 M3_PC_FILE=$d/pc.bin "$H" --frames $EXACT_FRAMES --pc-hist 0 \
      --dump-ram "$d/ram.bin" --out "$d" --save "$d" --no-sound --press "$JIT_RACE" > "$d/log.txt" 2>&1; } &
fi
for r in "${todo[@]}"; do
  IFS='|' read -r name nv args <<< "$r"
  slot
  # shellcheck disable=SC2086
  run_one "$name" "$nv" $args &
done
wait

status=0
python3 core/tools/dev/regress_compare.py "$OUT" "$REF" $([ $accept = 1 ] && echo --accept) "${names[@]}" || status=1
if [ $exact = 1 ]; then
  echo "exactness (TECHNICAL 15d), $EXACT_FRAMES frames:"
  if tail -1 "$OUT/exact/jit.txt" | grep -q EXACT; then echo "  recompiler = interpreter: ok"
  else echo "  recompiler = interpreter: FAILED ($OUT/exact/jit.txt)"; status=1; fi
  if cmp "$OUT/noskip/pc.bin" out/x_nojit/pc.bin > "$OUT/exact/skip.txt" 2>&1 \
     && cmp "$OUT/noskip/ram.bin" out/x_nojit/ram.bin >> "$OUT/exact/skip.txt" 2>&1; then echo "  poll-loop skip = none: ok"
  else echo "  poll-loop skip = none: FAILED ($(head -1 "$OUT/exact/skip.txt"))"; status=1; fi
fi
echo "$(( $(date +%s) - start )) s; $([ $status = 0 ] && echo PASSED || echo FAILED)"
exit $status
