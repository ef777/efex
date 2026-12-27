#!/bin/bash
# Linux/WSL build. Needs only g++ and third_party/zstd-1.5.7.
set -e; cd "$(dirname "$0")"; mkdir -p build; Z=third_party/zstd-1.5.7/lib
F="-std=c++20 -O3 -mavx2 -Wall -Wextra -Wno-misleading-indentation -Wno-missing-field-initializers -pthread"
if [ ! -d third_party/zstd-1.5.7 ]; then   # fetch and verify zstd 1.5.7 (BSD)
  mkdir -p third_party && curl -sSL -o third_party/zstd.tgz https://github.com/facebook/zstd/releases/download/v1.5.7/zstd-1.5.7.tar.gz
  echo "eb33e51f49a15e023950cd7825ca74a4a2b43db8354825ac24fc1b7ee09e6fa3  third_party/zstd.tgz" | sha256sum -c - && tar xzf third_party/zstd.tgz -C third_party 2>/dev/null || true
fi
# multithreaded libzstd (the -turbo profile uses zstd workers); the single-threaded paths give the same bytes
[ -f $Z/libzstd.a ] && [ -f $Z/.mt ] || { make -s -C $Z clean; make -s -j4 -C $Z lib-mt >/dev/null && touch $Z/.mt; }
g++ $F src/lab.cpp -o build/lab &
S=third_party/libsodium/inst; AGE=""
[ -f $S/lib/libsodium.a ] && AGE="-DEFEX_AGE -I$S/include $S/lib/libsodium.a" || echo "libsodium yok: sifreleme olmadan derleniyor (bash tests/get_sodium.sh)"
g++ $F -I$Z src/efex.cpp $Z/libzstd.a $AGE -o build/efex &
g++ $F -I$Z src/rivals.cpp $Z/libzstd.a -o build/rivals &
g++ $F -I$Z src/msgbench.cpp $Z/libzstd.a -o build/msgbench &
wait
