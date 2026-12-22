#!/usr/bin/env bash
# Usage: ./benchmark.sh <build_dir> <csv_path>
# Needs bash 5.1+ (for wait -n -p) and ss.
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "usage: $0 <build_dir> <csv_path>" >&2
    exit 2
fi

build_dir=$1
csv_path=$2

RUNS=5
SPEED=60
HOST=127.0.0.1
MD_PORT=9001
OE_PORT=9002
READY_TIMEOUT_S=10
RESULTS=results

die() { echo "error: $*" >&2; exit 1; }

for bin in slipstream md_client oe_client; do
    path=$build_dir/$bin/$bin                      # CMake gives each target its own subfolder
    [[ -f $path && -x $path ]] || die "$path not found or not executable"
done
[[ -r $csv_path ]] || die "cannot read $csv_path"
command -v ss >/dev/null || die "ss not found (install iproute2)"

declare -A procs=()   # pid -> name, only for processes we started and have not reaped

cleanup() {
    trap '' INT TERM
    if (( ${#procs[@]} > 0 )); then
        kill "${!procs[@]}" 2>/dev/null || true
        for _ in {1..20}; do                       # up to 2 s to exit cleanly
            kill -0 "${!procs[@]}" 2>/dev/null || break
            sleep 0.1
        done
        kill -KILL "${!procs[@]}" 2>/dev/null || true
    fi
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

listening() {  # listening <port>
    ss -ltn | awk -v port=":$1" '$4 ~ port "$" { found = 1 } END { exit !found }'
}

# A FIFO opened read-write never reaches EOF, so the server's stdin stays open.
fifo_dir=$(mktemp -d)
mkfifo "$fifo_dir/stdin"
exec 3<>"$fifo_dir/stdin"
rm -r "$fifo_dir"

mkdir -p "$RESULTS"

for (( run = 1; run <= RUNS; run++ )); do
    echo "run $run/$RUNS"

    # Otherwise a leftover server would look like ours being ready.
    for port in "$MD_PORT" "$OE_PORT"; do
        ! listening "$port" || die "port $port is already in use"
    done

    "$build_dir/slipstream/slipstream" --symbol SYNTH1 --max-quantity 100 \
        --participation-cap 0.15 --vwap-window-ms 500 --band-bps 1 \
        --md-host "$HOST" --md-port "$MD_PORT" \
        --oe-host "$HOST" --oe-port "$OE_PORT" \
        <&3 >"$RESULTS/run_$run.txt" 2>&1 &
    server=$!
    procs[$server]=slipstream

    deadline=$(( SECONDS + READY_TIMEOUT_S ))
    until listening "$MD_PORT" && listening "$OE_PORT"; do
        kill -0 "$server" 2>/dev/null || die "server exited early, see $RESULTS/run_$run.txt"
        (( SECONDS < deadline )) || die "server not listening after ${READY_TIMEOUT_S}s"
        sleep 0.1
    done

    "$build_dir/md_client/md_client" --host "$HOST" --port "$MD_PORT" --csv_path "$csv_path" --speed "$SPEED" &
    procs[$!]=md_client
    "$build_dir/oe_client/oe_client" --host "$HOST" --port "$OE_PORT" --csv_path "$csv_path" --speed "$SPEED" \
        >"$RESULTS/run_${run}_oe.txt" 2>&1 &
    procs[$!]=oe_client

    # Reap in whatever order they finish, so one failure can't leave us hanging on the others.
    while (( ${#procs[@]} > 0 )); do
        status=0
        wait -n -p pid "${!procs[@]}" || status=$?
        name=${procs[$pid]}
        unset "procs[$pid]"
        (( status == 0 )) || die "$name exited with code $status in run $run"
    done
done

echo
for (( run = 1; run <= RUNS; run++ )); do
    echo "run $run"
    grep -E 'tick-to-order p(50|99|99\.9)[[:space:]]' "$RESULTS/run_$run.txt" \
        || die "no tick-to-order lines in $RESULTS/run_$run.txt"
done
