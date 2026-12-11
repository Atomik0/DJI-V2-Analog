#!/usr/bin/env bash
# Prueba de extremo a extremo: genera I/Q sintético, lo decodifica y comprueba las 8 barras.
set -euo pipefail
cd "$(dirname "$0")"

check() {  # check <nombre> <args para gen_test>
    local name="$1"; shift
    rm -rf test_out && mkdir -p test_out
    ./gen_test -r 20e6 -d 8e6 -c 4 "$@" > test_out/in.f32
    ./fm_cvbs -r 20e6 -d 8e6 -o test_out test_out/in.f32
    python3 - test_out/campo_0001.pgm "$name" <<'EOF'
import sys
data = open(sys.argv[1], 'rb').read()
hdr = data.split(b'\n', 3); w, h = map(int, hdr[1].split()); px = hdr[3]
row = px[(h // 2) * w:(h // 2 + 1) * w]
ok = True
for b in range(8):
    x0 = int((b + 0.25) * w / 8); x1 = int((b + 0.75) * w / 8)
    mean = sum(row[x0:x1]) / (x1 - x0) / 255
    exp = b / 7
    bad = abs(mean - exp) > 0.05
    ok &= not bad
    print(f"  barra {b}: medido {mean:.3f} esperado {exp:.3f} {'FALLO' if bad else 'ok'}")
print(f"{sys.argv[2]}: {'PASA' if ok else 'FALLA'}")
sys.exit(0 if ok else 1)
EOF
}

check "señal limpia"
check "SNR 25 dB"               -s 25
check "offset de portadora 1 MHz" -o 1e6
