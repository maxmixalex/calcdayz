#!/usr/bin/env bash
# Install pinned SDKs in a caller-chosen directory; never change system packages.
set -euo pipefail
mode=${1:?Usage: tools/install_sdk.sh ce|nspire|classpad DESTINATION}
destination=${2:?Choose an SDK directory}
mkdir -p "$destination"
destination=$(cd "$destination" && pwd)

fetch() {
    local url=$1 output=$2 digest=$3
    if ! test -f "$output" || ! printf '%s  %s\n' "$digest" "$output" | sha256sum --check --status; then
        curl --fail --location --retry 3 --output "$output.part" "$url"
        printf '%s  %s\n' "$digest" "$output.part" | sha256sum --check
        mv "$output.part" "$output"
    fi
}
checkout() {
    local url=$1 directory=$2 revision=$3
    if ! test -d "$directory/.git"; then
        git init "$directory"
        git -C "$directory" remote add origin "$url"
        git -C "$directory" fetch --depth 1 origin "$revision"
        git -C "$directory" checkout --detach FETCH_HEAD
    fi
    test "$(git -C "$directory" rev-parse HEAD)" = "$revision" || {
        echo "SDK checkout has another revision: $directory" >&2; exit 1;
    }
}

case "$mode" in
ce)
    fetch https://github.com/CE-Programming/toolchain/releases/download/v15.0/CEdev-Linux.tar.gz \
        "$destination/CEdev-Linux.tar.gz" 85f4794a617b134249a9cba8a084414e86e16d2a68377b1d72ace30c636dbdf9
    tar -xzf "$destination/CEdev-Linux.tar.gz" -C "$destination"
    mkdir -p "$destination/CEdev/runtime"
    fetch https://github.com/CE-Programming/libraries/releases/download/v15.0/clibs.8xg \
        "$destination/CEdev/runtime/clibs.8xg" 450bdefb41fe263f8d2d161b7cf431bbf99711f2ef78f02f796d530ed12dfbf0
    "$destination/CEdev/bin/cedev-config" --version
    ;;
nspire)
    # Prerequisites: GCC/newlib for arm-none-eabi, make, g++, zlib development
    # headers, Boost.Program_options development headers, and git.
    command -v arm-none-eabi-gcc >/dev/null
    checkout https://github.com/ndless-nspire/Ndless.git "$destination/Ndless" \
        37d61aa22762171ffc9b0abf2565f13d09aec70f
    git -C "$destination/Ndless" submodule update --init --depth 1 \
        ndless-sdk/thirdparty/nspire-io ndless-sdk/thirdparty/zlib ndless-sdk/tools/luna
    ndless_sdk="$destination/Ndless/ndless-sdk"
    export PATH="$ndless_sdk/bin:$PATH"
    # PATH_MAX is absent in some stock embedded newlib distributions.
    make -C "$ndless_sdk/libsyscalls" -j2 \
        CFLAGS='-mcpu=arm926ej-s -std=c11 -nostdlib -O3 -fPIE -mlong-calls -Wall -Werror -I ../include/ -I ../thirdparty/nspire-io/include/ -D_TINSPIRE -DPATH_MAX=1024 -ffunction-sections -fdata-sections' \
        CXXFLAGS='-mcpu=arm926ej-s -std=c++11 -nostdlib -O3 -fPIE -fno-exceptions -fno-rtti -mlong-calls -Wall -Werror -I ../include/ -I ../thirdparty/nspire-io/include/ -D_TINSPIRE -DPATH_MAX=1024 -ffunction-sections -fdata-sections'
    make -C "$ndless_sdk/libndls" -j2
    make -C "$ndless_sdk/thirdparty" nspireio zlib
    make -C "$ndless_sdk/system"
    make -C "$ndless_sdk/tools/genzehn"
    make -C "$ndless_sdk/tools/zehn_loader" -j2
    test -s "$ndless_sdk/tools/zehn_loader/zehn_loader_compressed.tns"
    ;;
classpad)
    # The pinned fxSDK image supplies an ABI-compatible, big-endian SH compiler.
    cross=${CROSS:-sh-elf-}
    command -v "${cross}gcc" >/dev/null
    checkout https://github.com/SnailMath/hollyhock-2.git "$destination/hollyhock-2" \
        19429c6a17039d7f9d2ea52ca6653e25ac59569b
    make -C "$destination/hollyhock-2/sdk" -j2 \
        AS="${cross}as" CC="${cross}g++" LD="${cross}ld" \
        AS_FLAGS=-big LD_FLAGS='-EB -nostdlib -r' \
        CC_FLAGS='-ffreestanding -fno-exceptions -fno-rtti -fshort-wchar -m4-nofpu -mb -Wall -Wextra -O2 -I include/'
    ;;
*) echo "Unknown SDK: $mode" >&2; exit 2;;
esac
