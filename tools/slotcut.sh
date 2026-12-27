#!/bin/sh
# slotcut.sh RUN DONEFILE OUTDIR [INSTANCE]: while a TS2_SLOTTRACE=1 scenario runs, copy the growing slot trace (and
# its map) to OUTDIR/RUN-NN-X.txt/.map at each "control: mark phase-X (" line of the instance's new host log, then
# OUTDIR/RUN-99-end.txt once DONEFILE has a line starting "done". The cuts are tools/slotnew.py's --cuts
# (docs/coverage.md, "Coverage per scenario phase"). Start it just before the scenario, in the background:
#   rm -f DONE; (sh tools/slotcut.sh wide1 DONE local/slottrace/NAME 19 > cut.log 2>&1 &)
#   TS2_SLOTTRACE=1 TS2HOST_SLOTTRACE=1 powershell ... tools/scenario.ps1 @tour-wide -Quiet -ResetUserData -Instance 19
#   echo done >> DONE
run=$1; donef=$2; out=$3; inst=${4:-0}
root=$(cd "$(dirname "$0")/.." && pwd)
main=$(git -C "$root" worktree list --porcelain | sed -n '1s/^worktree //p')
game=$main/local/game; [ "$inst" != 0 ] && game=$main/local/game-$inst
bin=$game/EP9/TSBin
mkdir -p "$out"
start=$(date +%s)
seen=""
n=0
newest() { ls -t "$bin"/ts2slottrace-*.txt 2>/dev/null | head -1; }
while :; do
  trace=$(newest)
  if [ -n "$trace" ] && [ "$(stat -c %Y "$trace")" -ge "$start" ] && [ -f "$bin/ts2host.log" ]; then
    for m in $(grep -a -o "control: mark phase-[A-Za-z0-9-]* (" "$bin/ts2host.log" | sed 's/control: mark //; s/ (//'); do
      case " $seen " in *" $m "*) continue;; esac
      sleep 1                                   # the recorder's next flush
      n=$((n+1)); nn=$(printf %02d $n)
      cp "$trace" "$out/$run-$nn-$m.txt"
      map="${trace%.txt}.map"; [ -f "$map" ] && cp "$map" "$out/$run-$nn-$m.map"
      seen="$seen $m"
      echo "cut $nn $m $(date +%T)"
    done
  fi
  if grep -q "^done" "$donef" 2>/dev/null; then
    trace=$(newest)
    if [ -n "$trace" ] && [ "$(stat -c %Y "$trace")" -ge "$start" ]; then
      cp "$trace" "$out/$run-99-end.txt"; map="${trace%.txt}.map"; [ -f "$map" ] && cp "$map" "$out/$run-99-end.map"
    fi
    echo "slotcut end"; exit 0
  fi
  sleep 1
done
