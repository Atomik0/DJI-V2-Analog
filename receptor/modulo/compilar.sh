#!/usr/bin/env bash
# Compila sdrring.ko con el NDK. Uso: ANDROID_NDK_HOME=... modulo/compilar.sh
set -euo pipefail
cd "$(dirname "$0")"
: "${ANDROID_NDK_HOME:?Indica ANDROID_NDK_HOME}"
bin="$(ls -d "$ANDROID_NDK_HOME"/toolchains/llvm/prebuilt/*/bin | head -n1)"
"$bin/clang" --target=armv7a-linux-gnueabi -mcpu=cortex-a7 -marm -mfloat-abi=soft -mfpu=none \
    -mno-unaligned-access -mno-movt -fno-optimize-sibling-calls -O2 -Wall -Wextra -Werror -std=gnu11 -ffreestanding -fno-builtin -fno-pic -fno-common \
    -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-addrsig -fno-ident \
    -c sdrring.c -o sdrring.ko
echo "compilado: sdrring.ko $(wc -c < sdrring.ko) bytes"
