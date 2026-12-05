#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Cavanshirpro
# SPDX-License-Identifier: LGPL-3.0-only
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
prefix="$root/_deps/crypto-install"
mkdir -p "$prefix"
(
  cd "$root/_deps/openssl"
  ./Configure --prefix="$prefix" --libdir=lib no-shared no-tests -fPIC
  make -j4 build_libs
  make install_dev
)
(
  cd "$root/_deps/libsodium"
  ./autogen.sh
  ./configure --prefix="$prefix" --disable-shared --enable-static --with-pic
  make -j4
  make install
)
test -f "$prefix/lib/libcrypto.a"
test -f "$prefix/lib/libsodium.a"
