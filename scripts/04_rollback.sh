#!/usr/bin/env bash
# Detiene el payload y borra su directorio en RAM. Con --reboot reinicia las gafas
# (estado 100% original, porque nada se escribió en flash).
source "$(dirname "$0")/common.sh"

require_adb
require_one_device
require_root

vol="$(volatile_dir)" || die "No se encontró el tmpfs."
remote="$vol/$REMOTE_NAME"

pid="$(dsh "cat '$remote/pid' 2>/dev/null" || true)"
if [[ "$pid" =~ ^[0-9]+$ ]]; then
    log "Deteniendo PID $pid y sus hijos"
    dsh "for c in \$(cat /proc/*/stat 2>/dev/null | awk '\$4==$pid{print \$1}'); do kill \$c; done; kill $pid" 2>/dev/null || true
    sleep 1
    dsh "kill -9 $pid" 2>/dev/null || true
fi

dsh "rm -rf '$remote'"
log "Directorio $remote eliminado."

if [[ "${1:-}" == "--reboot" ]]; then
    log "Reiniciando las gafas (reinicio normal, no al bootloader)."
    "$ADB" reboot
else
    log "Si el vídeo DJI o algún servicio quedó detenido, reinicia: scripts/04_rollback.sh --reboot"
fi
