#!/usr/bin/env bash
# cache.sh - valgrind cachegrind로 캐시 미스를 시뮬레이션해 report/cache.csv에 쓴다.
#   make cache   (valgrind가 있어야 한다: sudo apt-get install valgrind)
# 캐시 모양은 실험한 기계(Xeon 2.1 GHz)에 맞춰 고정: L1d 32 KiB 8-way, 마지막 캐시 = L2 2 MiB 16-way.
# 지도만 만드는 none을 같이 재서 탐색 몫만 보려면 빼면 된다. 시뮬레이션이라 몇 분 걸린다.
set -euo pipefail
cd "$(dirname "$0")/.."
BIN=./src/main.out
OUT=report/cache.csv
N=${N:-1025}
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
echo "map,n,algo,padding,instructions,dataRefs,l1dMisses,llMisses" > "$OUT"
for spec in "city none 0" "city dijkstra 0" "city dijkstra 1000000" "city astar 0" \
            "terrain none 0" "terrain dijkstra 0" "terrain astar 0"; do
    set -- $spec
    valgrind --tool=cachegrind --cache-sim=yes --D1=32768,8,64 --LL=2097152,16,64 \
        --cachegrind-out-file=/dev/null "$BIN" --one "$2" "$1" "$N" "$3" \
        > /dev/null 2> "$TMP/err"
    num() { grep -E "$1" "$TMP/err" | head -1 | awk -F: '{print $2}' | awk '{gsub(",","",$1); print $1}'; }
    echo "$1,$N,$2,$3,$(num 'I *refs'),$(num 'D *refs'),$(num 'D1 *misses'),$(num 'LLd *misses')" >> "$OUT"
    echo "  $1 $2 padding=$3 done"
done
echo "wrote $OUT"
