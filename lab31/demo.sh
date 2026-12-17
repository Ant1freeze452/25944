#!/bin/bash

# bash demo.sh [31|32|both|local]
# M=10000 bash demo.sh both

M=${M:-100}
case "$M" in
    ''|*[!0-9]*) echo "M must be a positive integer"; exit 1 ;;
esac
M=$((10#$M))
if [ "$M" -le 0 ]; then
    echo "M must be a positive integer"
    exit 1
fi

MODE=${1:-both}
N=$((2 * M))
DIR=$(mktemp -d ./demo-output.XXXXXX) || exit 1

i=1
while [ "$i" -le "$M" ]; do
    echo "xxxx message $i" >> "$DIR/x.txt"
    echo "yyyy message $i" >> "$DIR/y.txt"
    i=$((i + 1))
done

SP=
C1=
C2=

cleanup() {
    for pid in "$C1" "$C2" "$SP"; do
        if [ -n "$pid" ]; then
            kill "$pid" 2>/dev/null
            wait "$pid" 2>/dev/null
        fi
    done
}

trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

# Fall back to whole seconds on systems without fractional sleep.
POLL=0.01
sleep "$POLL" 2>/dev/null || POLL=1

TIMEFORMAT='real: %3R s | user: %3U s | sys: %3S s'

run_demo() {
    local task="$1" server="$2" client="$3"
    local OUT="$DIR/out_$task.txt" LOG="$DIR/server_$task.log"
    local END

    echo
    echo "========== TASK $task =========="

    if [ "$task" != local ] && [ -f "Makefile_$task" ]; then
        make -f "Makefile_$task" || return 1
    fi

    if [ ! -x "$server" ] || [ ! -x "$client" ]; then
        echo "Executables not found: $server $client" >&2
        return 1
    fi

    "$server" > "$OUT" 2> "$LOG" &
    SP=$!
    sleep 1

    if ! kill -0 "$SP" 2>/dev/null; then
        cat "$LOG" >&2
        return 1
    fi

    time {
        "$client" < "$DIR/x.txt" &
        C1=$!
        "$client" < "$DIR/y.txt" &
        C2=$!

        wait "$C1" || return 1
        C1=
        wait "$C2" || return 1
        C2=

        END=$((SECONDS + 10))

        while [ "$(wc -l < "$OUT")" -lt "$N" ]; do
            if [ "$SECONDS" -ge "$END" ] || ! kill -0 "$SP" 2>/dev/null; then
                echo "Timeout or server stopped" >&2
                cat "$LOG" >&2
                return 1
            fi
            sleep "$POLL"
        done
    }

    kill "$SP" 2>/dev/null
    wait "$SP" 2>/dev/null
    SP=

    echo
    echo "Server output (first 20 lines):"
    head -n 20 "$OUT"
    echo
    echo "Server log (first 12 lines):"
    head -n 12 "$LOG"
    echo
    echo "Expected lines: $N"
    echo "Received lines: $(wc -l < "$OUT")"
    echo "Full output: $OUT"
    echo "Full log: $LOG"

    [ "$(wc -l < "$OUT")" -eq "$N" ]
}

case "$MODE" in
    31) run_demo 31 ./31_server ./31_client || exit 1 ;;
    32) run_demo 32 ./32_server ./32_client || exit 1 ;;
    both)
        run_demo 31 ./31_server ./31_client || exit 1
        run_demo 32 ./32_server ./32_client || exit 1
        ;;
    local) run_demo local ./server ./client || exit 1 ;;
    *) echo "Usage: $0 [31|32|both|local]"; exit 1 ;;
esac

echo
echo "Results: $DIR"
