#!/bin/bash
# Runs fuzzers side by side. Usage: [FORK=workers] ./run.sh SECONDS name [name ...]
# The corpus grows in corpus/<name>/, crashes go to crashes/<name>/, output to logs/<name>.log. Ctrl-C stops all.
F="$(cd "$(dirname "$0")" && pwd)"
[ $# -ge 2 ] || { echo "usage: [FORK=workers] $0 SECONDS name [name ...]" >&2; exit 2; }
T="$1"; shift
for n in "$@"; do [ -x "$F/out/$n" ] || { echo "$n is not built: ./build.sh $n" >&2; exit 1; }; done
# ASan leaves leak detection off on macOS.
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=1}"
export LSAN_OPTIONS="${LSAN_OPTIONS:-suppressions=$F/lsan.supp}"
mkdir -p "$F/logs"
trap 'kill $(jobs -p) 2>/dev/null; wait' INT TERM
for n in "$@"; do
    mkdir -p "$F/crashes/$n" "$F/corpus/$n"
    "$F/out/$n" "$F/corpus/$n" -fork="${FORK:-2}" -ignore_crashes=1 -ignore_timeouts=1 -ignore_ooms=1 \
        -max_total_time="$T" -timeout=5 -rss_limit_mb=2048 -max_len=65536 \
        -artifact_prefix="$F/crashes/$n/" >"$F/logs/$n.log" 2>&1 &
done
wait
for n in "$@"; do
    echo "== $n: $(ls "$F/crashes/$n" | wc -l | tr -d ' ') artifacts, corpus $(ls "$F/corpus/$n" | wc -l | tr -d ' ') files"
    grep -E "^#[0-9]+.*(DONE|cov:)" "$F/logs/$n.log" | tail -1
done
