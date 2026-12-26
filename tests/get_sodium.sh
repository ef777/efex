#!/bin/bash
# Fetch and build libsodium 1.0.20 statically into third_party/libsodium-stable/inst (Linux/WSL).
set -e; cd "$(dirname "$0")/.."; mkdir -p third_party
curl -sSL -o third_party/sodium.tgz https://download.libsodium.org/libsodium/releases/libsodium-1.0.20-stable.tar.gz
tar xzf third_party/sodium.tgz -C third_party; cd third_party/libsodium-stable
./configure --disable-shared --enable-static --prefix=$PWD/inst >/dev/null && make -j4 >/dev/null && make install >/dev/null
