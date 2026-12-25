#!/usr/bin/env bash
# Alle testene på én gang (v0.98): kjernen, GDExtension, Godot-testene og balansesjekken.
#   sh tools/test_all.sh            alt (balansesjekken tar ca. 10 min)
#   sh tools/test_all.sh --quick    uten balansesjekken
#   sh tools/test_all.sh --no-build bygger ikke kjernen og extension først
#   sh tools/test_all.sh --no-core  uten kjernetestene (GitHub kjører dem i en egen jobb)
#   sh tools/test_all.sh --only-balance  bare balansesjekken og datterbygdsjekken (GitHub, om natta)
# Godot finnes via $GODOT (standard: E:/Godot/Godot_v4.6.2-stable_win64_console.exe).
# Lukk Godot-editoren før bygging: den låser game/bin/libsots…dll (se CLAUDE.md).
# Loggene havner i ${TEST_LOGS:-/tmp/sots_tests}. Avslutter med 1 når noe feiler.

cd "$(dirname "$0")/.." || exit 1
GODOT="${GODOT:-/e/Godot/Godot_v4.6.2-stable_win64_console.exe}"
LOGS="${TEST_LOGS:-/tmp/sots_tests}"
QUICK=0
BUILD=1
CORE=1
ONLY_BALANCE=0
case "$(uname -s)" in
    Linux) PLATFORM=linux ;;
    Darwin) PLATFORM=macos ;;
    *) PLATFORM=windows ;;
esac
for a in "$@"; do
    case "$a" in
        --quick) QUICK=1 ;;
        --no-build) BUILD=0 ;;
        --no-core) CORE=0 ;;
        --only-balance) ONLY_BALANCE=1 ;;
        *) echo "ukjent valg: $a"; exit 2 ;;
    esac
done
mkdir -p "$LOGS"
FAILED=()
START=$(date +%s)

step() {   # step <navn> <logg> <kommando …>: kjører, skriver OK/FEIL og husker feilene
    local name="$1" log="$2"
    shift 2
    local t0=$(date +%s)
    "$@" > "$log" 2>&1
    local rc=$?
    if [ $rc -ne 0 ] || grep -q "SCRIPT ERROR" "$log"; then
        FAILED+=("$name")
        printf "  FEIL  %-28s %4ds  (%s)\n" "$name" $(( $(date +%s) - t0 )) "$log"
    else
        printf "  OK    %-28s %4ds\n" "$name" $(( $(date +%s) - t0 ))
    fi
}

if [ $BUILD -eq 1 ]; then
    echo "Bygger"
    step "kjernen" "$LOGS/build_core.log" cmake --build core/build -j
    step "extension" "$LOGS/build_ext.log" sh -c "cd extension && python -m SCons platform=$PLATFORM target=template_debug -j4"
fi

if [ $CORE -eq 1 ] && [ $ONLY_BALANCE -eq 0 ]; then
    echo "Kjernetestene"
    step "sots_tests (kart)" "$LOGS/core.log" ./core/build/sots_tests
    step "sots_sim_tests (bygda)" "$LOGS/sim.log" ./core/build/sots_sim_tests
fi

[ $ONLY_BALANCE -eq 0 ] && echo "Godot-testene"
for t in game/tests/*_test.gd; do
    [ $ONLY_BALANCE -eq 1 ] && break
    n=$(basename "$t" .gd)
    step "$n" "$LOGS/$n.log" timeout 900 "$GODOT" --headless --path game --script "res://tests/$n.gd"
done

if [ $QUICK -eq 0 ]; then
    echo "Balansesjekken (3 seeds × 8 steder × 12 år)"
    step "balance_bot --check=1" "$LOGS/balance.log" timeout 3600 "$GODOT" --headless --path game \
        --script res://tests/balance_bot.gd -- --seeds=42,7,2026 --years=12 --check=1
    grep -E "^lever ved slutten|^døde av sult" "$LOGS/balance.log" | sed 's/^/        /'
fi
if [ $ONLY_BALANCE -eq 1 ]; then
    step "daughter_check" "$LOGS/daughter.log" timeout 3600 "$GODOT" --headless --path game --script res://tests/daughter_check.gd
fi

echo
if [ ${#FAILED[@]} -eq 0 ]; then
    echo "ALT BESTÅTT ($(( ($(date +%s) - START) / 60 )) min)"
    exit 0
fi
echo "IKKE BESTÅTT: ${FAILED[*]}"
exit 1
