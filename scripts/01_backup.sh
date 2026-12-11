#!/usr/bin/env bash
# Fase 1a: copia de seguridad completa y verificada de todas las particiones.
# SOLO LECTURA: usa dd con if= (lectura). Nunca escribe en el dispositivo.
# Uso: scripts/01_backup.sh            (todas las particiones)
#      EXCLUDE="userdata cache" scripts/01_backup.sh
source "$(dirname "$0")/common.sh"

require_adb
require_one_device
require_root
check_device_model 0

EXCLUDE="${EXCLUDE:-}"
stamp="$(date +%Y%m%d-%H%M%S)"
out="$BACKUP_DIR/$stamp"
mkdir -p "$out"

byname="$(dsh 'find /dev/block -type d -name by-name 2>/dev/null | head -n1')"
[[ -n "$byname" ]] || die "No se encontró el directorio by-name de particiones."
log "Particiones en $byname -> $out"

# Herramienta de hash en el dispositivo (WTFOS suele traer busybox).
hash_cmd=""
for c in sha256sum "busybox sha256sum" md5sum "busybox md5sum"; do
    if dsh "echo x | $c >/dev/null 2>&1 && echo ok" | grep -q ok; then hash_cmd="$c"; break; fi
done
case "$hash_cmd" in
    *sha256sum) host_hash=sha256sum ;;
    *md5sum)    host_hash=md5sum ;;
    *) host_hash=""; warn "Sin herramienta de hash en las gafas: solo se verificará el tamaño." ;;
esac

{ dsh getprop; } > "$out/getprop.txt" 2>/dev/null || true
dsh "ls -l $byname" > "$out/partitions.txt"

fail=0
for name in $(dsh "ls $byname"); do
    if [[ " $EXCLUDE " == *" $name "* ]]; then warn "Omitida: $name"; continue; fi
    dev="$(dsh "readlink -f $byname/$name")"
    blk="$(basename "$dev")"
    expected_size=$(( $(dsh "cat /sys/class/block/$blk/size") * 512 ))
    log "Leyendo $name ($dev, $expected_size bytes)"

    "$ADB" exec-out "dd if=$dev bs=1048576 2>/dev/null" > "$out/$name.img"

    got_size="$(stat -c %s "$out/$name.img")"
    if [[ "$got_size" -ne "$expected_size" ]]; then
        warn "  Tamaño incorrecto en $name: $got_size != $expected_size"; fail=1; continue
    fi
    if [[ -n "$hash_cmd" ]]; then
        remote="$(dsh "$hash_cmd $dev" | awk '{print $1}')"
        local_h="$($host_hash "$out/$name.img" | awk '{print $1}')"
        if [[ "$remote" != "$local_h" ]]; then
            warn "  Hash distinto en $name"; fail=1; continue
        fi
        echo "$local_h  $name.img" >> "$out/CHECKSUMS.$host_hash"
    fi
    log "  OK"
done

[[ "$fail" -eq 0 ]] || die "Backup INCOMPLETO en $out. No continúes con el despliegue; repite el backup."
date > "$out/BACKUP_OK"
log "Backup completo y verificado en $out"
log "Guarda una copia de esta carpeta fuera de este ordenador."
