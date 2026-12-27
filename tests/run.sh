#!/bin/bash
# Self test in independent shards, plain and with sanitizers.
cd "$(dirname "$0")/.."; Z=third_party/zstd-1.5.7/lib; F="-std=c++20 -w -pthread -I$Z tests/selftest.cpp $Z/libzstd.a"
g++ -O3 -mavx2 $F -o build/selftest & g++ -O2 -g -mavx2 -fsanitize=address,undefined -fno-sanitize-recover=all $F -o build/selftest_asan & wait
rc=0; pids=(); for a in "selftest 2500 1" "selftest 2500 2" "selftest_asan 250 3"; do (build/$a > build/$(echo $a | tr ' ' _).txt 2>&1) & pids+=($!); done; for p in ${pids[@]}; do wait $p || rc=1; done
grep -l "runtime error\|ERROR: AddressSanitizer" build/selftest_*.txt && rc=1
tail -qn 3 build/selftest_*.txt; exit $rc
