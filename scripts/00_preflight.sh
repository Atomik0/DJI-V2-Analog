#!/usr/bin/env bash
# Fase 0: comprobaciones previas. Solo lectura, no modifica nada en las gafas.
source "$(dirname "$0")/common.sh"

require_adb
require_one_device
require_root
check_device_model 0

log "Propiedades del sistema:"
for p in ro.product.device ro.product.name ro.build.display.id ro.build.version.release ro.build.date; do
    printf '    %-28s %s\n' "$p" "$(dsh getprop "$p" 2>/dev/null || true)"
done

log "Kernel: $(dsh uname -a)"

if vol="$(volatile_dir)"; then
    log "Directorio volátil (RAM) disponible: $vol"
    dsh df "$vol" 2>/dev/null || true
else
    warn "No se encontró ningún tmpfs. 03_deploy.sh se negará a desplegar."
fi

log "Particiones con nombre:"
dsh 'ls -l $(find /dev/block -type d -name by-name 2>/dev/null | head -n1) 2>/dev/null' || warn "No se encontró /dev/block/**/by-name"

warn "Usa alimentación estable (batería cargada). Un corte durante pruebas en RAM no daña nada, pero conviene evitarlo."
log "Preflight terminado. Siguiente paso: scripts/01_backup.sh"
