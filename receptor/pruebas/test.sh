#!/usr/bin/env bash
# Pruebas que no necesitan las gafas. CC=... para elegir compilador.
set -euo pipefail
cd "$(dirname "$0")"
CC="${CC:-$(command -v cc || command -v gcc || command -v clang)}" || { echo "Falta un compilador de C"; exit 1; }
out="$(mktemp -d)"; trap 'rm -rf "$out"' EXIT
awk '/^typedef struct \{$/{buf=$0; next} buf!=""&&!on{ if ($0 ~ /const char \*name;$/ && !done) {hold=buf"\n"$0; buf=""; getline; if ($0 ~ /int freq_mhz/) {print hold; on=1} else next} else {buf=""; next} } on{print} on&&/^static int chan_parse/{last=1} on&&last&&/^}/{done=1; exit}' ../sdr_analog_live.c > "$out/canales.inc"
"$CC" -O2 -Wall ${CFLAGS:-} -I"$out" -o "$out/canales" test_canales.c
"$CC" -O2 ${CFLAGS:-} -o "$out/gen_iq" gen_iq.c -lm
"$out/canales"
for t in "pal 2457600" "ntsc 2050048"; do
    set -- $t
    n=$("$out/gen_iq" "$1" | wc -c)
    [[ "$n" -eq "$2" ]] || { echo "FALLA: señal $1 mide $n bytes, esperaba $2"; exit 1; }
    echo "señal $1: un cuadro exacto -> PASA"
done
