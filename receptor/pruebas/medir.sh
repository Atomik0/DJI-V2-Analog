#!/usr/bin/env bash
# Mide 5 s de recepción en las gafas (solo RAM). Interrumpe la interfaz de DJI durante la prueba.
# Uso: medir.sh [canal] [opciones del receptor]     Ej.: medir.sh R8
set -euo pipefail
export MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
ADB="${ADB:-adb}"; ch="${1:-R5}"; [[ $# -gt 0 ]] && shift
timeout 20 "$ADB" shell "MAXSEC=11 KEEP=1 /tmp/run_analog.sh -ui -W -c $ch $* -t 5 -Fdbg" </dev/null >/dev/null 2>&1 || true
"$ADB" shell 'grep -E "^(AUTO|AFC|ANT|UI|FAST run|FAST per line)" /tmp/sdr_analog.log; getprop dji.glasses_wm150_service' </dev/null | tr -d '\r'
