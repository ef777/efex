#!/bin/bash
# Fetch and build libsodium 1.0.23 statically into third_party/libsodium/inst (Linux/WSL).
# The SHA-256 below is of the release tarball whose minisign signature was checked against libsodium's published key
# (RWQf6LRCGA9i53mlYecO4IzT51TGPpvWucNSCh1CBM0QTaLn73Y7GFO3) with tests/minisign_verify.c. 1.0.23 adds X-Wing (ML-KEM-768 + X25519).
set -e; cd "$(dirname "$0")/.."; mkdir -p third_party; T=third_party/libsodium-1.0.23.tar.gz
[ -f $T ] || curl -sSfL -o $T https://download.libsodium.org/libsodium/releases/libsodium-1.0.23.tar.gz
echo "7a43b97568d3a6b6dbfe1ccef8f13a7a0a04d8ec06499c0353014d5bfe47adf4  $T" | sha256sum -c --quiet
rm -rf third_party/libsodium-1.0.23 && tar xzf $T -C third_party && cd third_party/libsodium-1.0.23
./configure --disable-shared --enable-static --prefix=$PWD/../libsodium/inst >/dev/null && make -j4 >/dev/null && make install >/dev/null
