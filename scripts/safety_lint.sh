#!/usr/bin/env bash
# Revisa un payload antes de desplegarlo y bloquea cualquier cosa que pueda escribir en flash
# o dejar cambios persistentes. Devuelve 1 si encuentra algo peligroso.
# Uso: scripts/safety_lint.sh <directorio_payload> [--allow-devmem]
set -euo pipefail

dir="${1:?Uso: $0 <directorio_payload> [--allow-devmem]}"
allow_devmem=0
[[ "${2:-}" == "--allow-devmem" ]] && allow_devmem=1

# Patrones prohibidos (escritura en flash, particiones, arranque, persistencia, actualizaciones).
forbidden=(
    'of=/dev/'                       # dd escribiendo a un dispositivo
    '>[[:space:]]*/dev/block'        # redirección a bloque
    '/dev/mtd'                       # NAND/NOR cruda
    'flash_erase|nandwrite|mtd_debug|flashcp'
    'mkfs|fdisk|parted|sgdisk|blkdiscard|mmc[[:space:]]+(write|erase|bootpart)'
    'remount|mount[^|;]*rw'          # volver escribible /system, /vendor...
    'setprop[[:space:]]+persist\.'   # propiedades persistentes
    '(cp|mv|rm|ln|tee|install|>)[^|;]*[[:space:]](/system|/vendor|/amt|/cache|/data|/blackbox|/opt)/'
    'reboot[[:space:]]+(bootloader|recovery|download|edl)'
    'fastboot'
    'upgrade|dji_update|ota_|fw_upg|firmware_update'
    '/sys/class/block/.*/(ro|force_ro)'
    'rm[[:space:]]+-rf[[:space:]]+/[[:space:]]*$'
)

hits=0
scan_text() {  # scan_text <archivo> <contenido>
    local f="$1" content="$2" pat
    for pat in "${forbidden[@]}"; do
        if grep -n -E -- "$pat" <<<"$content" >/dev/null; then
            echo "[PROHIBIDO] $f :: patrón '$pat'"
            grep -n -E -- "$pat" <<<"$content" | head -n3 | sed 's/^/      /'
            hits=$((hits+1))
        fi
    done
    if [[ "$allow_devmem" -eq 0 ]] && grep -q -E '/dev/(k?mem)' <<<"$content"; then
        echo "[BLOQUEADO] $f usa /dev/mem: requiere --allow-devmem (puede colgar las gafas; se recupera reiniciando)."
        hits=$((hits+1))
    fi
}

while IFS= read -r -d '' f; do
    if file -b "$f" 2>/dev/null | grep -q ELF; then
        # Equivale a `strings -n 6`, que no existe en Git Bash (si faltara, el binario pasaría sin revisar).
        text="$(LC_ALL=C tr -c '[:print:]\t' '\n' < "$f" | LC_ALL=C grep -E '.{6,}')" \
            || { echo "[ERROR] no se pudo leer el texto de $f"; exit 1; }
        scan_text "$f" "$text"
    else
        scan_text "$f" "$(cat "$f")"
    fi
done < <(find "$dir" -type f -print0)

if [[ "$hits" -gt 0 ]]; then
    echo "safety_lint: $hits problema(s). Despliegue bloqueado."
    exit 1
fi
echo "safety_lint: OK, no se detectaron operaciones persistentes ni escrituras a flash."
