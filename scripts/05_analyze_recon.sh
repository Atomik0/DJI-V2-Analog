#!/usr/bin/env bash
# Analiza los volcados de 02_recon.sh y da un veredicto sobre si la ruta I/Q cruda
# (núcleo de radio -> núcleo Linux) es plausible en estas gafas. Solo lee archivos locales.
#
# Uso: scripts/05_analyze_recon.sh [recon/<fecha>]   (por defecto: el más reciente)
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"

dir="${1:-$(ls -1d "$ROOT_DIR"/recon/*/ 2>/dev/null | tail -n1 || true)}"
[[ -n "$dir" && -d "$dir" ]] || { echo "No encuentro una carpeta recon/. Ejecuta antes scripts/02_recon.sh en las gafas."; exit 1; }
cd "$dir"
echo "== Analizando $dir =="

g() { grep -i -E "$1" "$2" 2>/dev/null || true; }
score=0   # puntos a favor de que exista una ruta de muestras crudas

echo; echo "--- 1. Nodos de comunicación con la banda base (pigeon_modem / dmi / ICC)"
dmi="$(g 'dmi|pigeon|icc|modem|sdr' dev_tree.txt)"
if [[ -n "$dmi" ]]; then echo "$dmi" | sed 's/^/   /'; else echo "   (ninguno visible: mala señal para capturar I/Q por aquí)"; fi

echo; echo "--- 2. ¿El núcleo Linux puede mapear memoria compartida con la radio? (/dev/mem)"
if g 'mem' dev_tree.txt | grep -q -E '[[:space:]]k?mem$'; then
    echo "   /dev/mem presente: el camino de memoria compartida existe (lo usa el propio software DJI)."
    score=$((score+1))
else
    echo "   /dev/mem no visible en el volcado."
fi

echo; echo "--- 3. ¿Qué proceso abre los nodos de radio? (quién tiene la tubería de muestras)"
g 'dmi|modem|sdr|pigeon' open_devs.txt | sed 's/^/   /' | head -n 20
[[ -s open_devs.txt ]] || echo "   (open_devs.txt vacío)"

echo; echo "--- 4. Modos de diagnóstico / calibración / captura cruda en el log de arranque"
hits="$(g 'raw[_ -]?iq|\biq[_ -]?(dump|ring|data|capture|sample)|i/q|(sample|adc|rf)[_ -]?(dump|capture)|sniffer|spectrum' dmesg.txt | head -n 25)"
if [[ -n "$hits" ]]; then echo "$hits" | sed 's/^/   /'; score=$((score+1)); else echo "   (sin palabras clave de captura cruda; no concluyente)"; fi

echo; echo "--- 5. Firmware que el SoC carga hacia la radio al arrancar (¿se podría sustituir solo en RAM?)"
fw="$(g 'pigeon|modem|sdr|\.bin|firmware|request_firmware' dmesg.txt; cat firmware_dirs.txt 2>/dev/null)"
if echo "$fw" | grep -i -E 'firmware|\.bin' | grep -qi -E 'pigeon|modem|sdr|ceva|dsp'; then
    echo "$fw" | grep -i -E 'firmware|\.bin' | sed 's/^/   /' | head -n 15
    echo "   -> Si el firmware de radio se carga desde un archivo al arrancar, en teoría se podría"
    echo "      probar una versión modificada SOLO en RAM (reversible reiniciando). Por confirmar."
    score=$((score+1))
else
    echo "   (no se ve carga de firmware externa; la radio podría arrancar de su propia memoria)"
fi

echo; echo "--- 6. Ancho de banda del enlace: ¿muestras crudas o vídeo ya comprimido?"
echo "   (Pista: I/Q a ~20 Msps son cientos de Mbit/s; el vídeo comprimido son decenas.)"
g 'XC4500|X1643|ceva|dsp|40M|20M|bandwidth' iomem.txt interrupts.txt dmesg.txt | sed 's/^/   /' | head -n 15

echo; echo "============================================================"
echo "VEREDICTO PRELIMINAR (puntos a favor de ruta I/Q: $score de 3)"
if   [[ $score -ge 2 ]]; then
    echo "  PLAUSIBLE. Hay indicios de un camino hacia muestras crudas. Siguiente paso: identificar"
    echo "  el nodo /dev concreto y volcar un poco de su tráfico (en RAM) para ver si son muestras."
elif [[ $score -eq 1 ]]; then
    echo "  INCIERTO. Falta evidencia. Revisa manualmente open_devs.txt y dmesg.txt."
else
    echo "  POCO PROBABLE con lo visto. Puede que la radio entregue solo vídeo decodificado."
    echo "  En ese caso NO hay solución por software y la vía práctica sigue siendo el AV-in."
fi
echo "============================================================"
echo "Recuerda: esto es orientativo. El veredicto firme necesita inspeccionar el nodo en vivo."
