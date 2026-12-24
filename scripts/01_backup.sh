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

# Dispositivos reales montados en escritura (las gafas los montan a través de varios enlaces).
rw_devs=" $(dsh 'while read -r s m t o r; do case "$s $o" in /dev/block/*" rw,"*) readlink -f "$s";; esac; done < /proc/mounts' | tr '\n' ' ') "
is_mounted_rw() { [[ "$rw_devs" == *" $1 "* ]]; }  # is_mounted_rw <dispositivo>
log "Montadas en escritura:$rw_devs"

# Las zonas de arranque de la eMMC (boot0/boot1) no aparecen en by-name.
names="$(dsh "ls $byname") $(dsh 'cd /sys/class/block && ls -d mmcblk*boot[0-9] 2>/dev/null' || true)"

fail=0
for name in $names; do
    if [[ " $EXCLUDE " == *" $name "* ]]; then warn "Omitida: $name"; continue; fi
    if [[ "$name" == mmcblk*boot[0-9] ]]; then dev="/dev/block/$name"; else dev="$(dsh "readlink -f $byname/$name")"; fi
    blk="$(basename "$dev")"
    expected_size=$(( $(dsh "cat /sys/class/block/$blk/size") * 512 ))
    log "Leyendo $name ($dev, $expected_size bytes)"

    ok=0
    for try in 1 2; do
        "$ADB" exec-out "dd if=$dev bs=1048576 2>/dev/null" > "$out/$name.img" || true
        got_size="$(stat -c %s "$out/$name.img")"
        if [[ "$got_size" -ne "$expected_size" ]]; then
            warn "  Intento $try: tamaño incorrecto en $name: $got_size != $expected_size"; continue
        fi
        if [[ -z "$hash_cmd" ]]; then ok=1; break; fi
        remote="$(dsh "$hash_cmd $dev" | awk '{print $1}')"
        local_h="$($host_hash "$out/$name.img" | awk '{print $1}')"
        if [[ "$remote" == "$local_h" ]]; then ok=1; break; fi
        warn "  Intento $try: hash distinto en $name"
        is_mounted_rw "$dev" && break   # cambia sola: repetir no serviría
    done

    if [[ "$ok" -ne 1 ]]; then
        # Una partición montada en escritura cambia mientras se lee: su hash nunca coincidirá.
        # Se guarda igualmente, pero queda anotada como NO verificada.
        if [[ "$got_size" -eq "$expected_size" ]] && is_mounted_rw "$dev"; then
            warn "  $name está montada en escritura: copia guardada SIN verificar por hash"
            echo "$name" >> "$out/NO_VERIFICADAS.txt"
        else
            warn "  $name: no se pudo copiar correctamente"; fail=1; continue
        fi
    fi
    [[ -z "$hash_cmd" ]] || echo "$local_h  $name.img" >> "$out/CHECKSUMS.$host_hash"
    log "  OK"
done

[[ "$fail" -eq 0 ]] || die "Backup INCOMPLETO en $out. No continúes con el despliegue; repite el backup."
date > "$out/BACKUP_OK"
if [[ -f "$out/NO_VERIFICADAS.txt" ]]; then
    warn "Copiadas sin verificar por estar en uso: $(tr '\n' ' ' < "$out/NO_VERIFICADAS.txt")"
fi
log "Backup terminado en $out"
log "Guarda una copia de esta carpeta fuera de este ordenador."
