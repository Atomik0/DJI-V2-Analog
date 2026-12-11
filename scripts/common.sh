#!/usr/bin/env bash
# Funciones comunes y comprobaciones de seguridad para todos los scripts.
# Regla de oro: NINGÚN script de este kit escribe en la flash de las gafas.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BACKUP_DIR="$ROOT_DIR/backups"
ADB="${ADB:-adb}"
# Codename de las DJI FPV Goggles V2. Añade otros separados por espacio si tu unidad reporta otro.
ALLOWED_DEVICES="${ALLOWED_DEVICES:-gl170}"
# Nombre del directorio de trabajo en RAM dentro de las gafas.
REMOTE_NAME="analog-rx"

c_red=$'\e[31m'; c_yel=$'\e[33m'; c_grn=$'\e[32m'; c_off=$'\e[0m'
log()  { printf '%s[*]%s %s\n' "$c_grn" "$c_off" "$*"; }
warn() { printf '%s[!]%s %s\n' "$c_yel" "$c_off" "$*" >&2; }
die()  { printf '%s[X]%s %s\n' "$c_red" "$c_off" "$*" >&2; exit 1; }

confirm() {
    local answer
    read -r -p "$1 Escribe 'SI' para continuar: " answer
    [[ "$answer" == "SI" ]] || die "Cancelado por el usuario."
}

# Shell remota sin los \r que añade adb.
dsh() { "$ADB" shell "$@" | tr -d '\r'; }

require_adb() {
    command -v "$ADB" >/dev/null 2>&1 || die "No se encontró adb. Instálalo: sudo apt install adb"
}

require_one_device() {
    local n
    n="$("$ADB" devices | awk 'NR>1 && $2=="device"' | wc -l)"
    [[ "$n" -eq 1 ]] || die "Se esperaba exactamente 1 dispositivo adb conectado y autorizado (hay $n)."
}

require_root() {
    [[ "$(dsh id -u)" == "0" ]] || die "adb no tiene root. Aplica root con WTFOS (https://fpv.wtf) primero."
}

device_codename() {
    local p v
    for p in ro.product.device ro.product.name ro.product.board; do
        v="$(dsh getprop "$p" 2>/dev/null || true)"
        [[ -n "$v" ]] && { echo "$v"; return; }
    done
    echo "desconocido"
}

# strict=1 aborta si el modelo no está en la lista; strict=0 solo avisa (scripts de solo lectura).
check_device_model() {
    local strict="${1:-1}" model
    model="$(device_codename)"
    if [[ " $ALLOWED_DEVICES " == *" $model "* ]]; then
        log "Dispositivo reconocido: $model"
    elif [[ "$strict" == 1 && "${FORCE_UNKNOWN_DEVICE:-0}" != 1 ]]; then
        die "Modelo '$model' no está en ALLOWED_DEVICES ($ALLOWED_DEVICES). Si estás seguro de que son unas Goggles V2: ALLOWED_DEVICES=$model $0 ..."
    else
        warn "Modelo '$model' no reconocido; continuando porque esta operación es de solo lectura."
    fi
}

# Devuelve un directorio montado en RAM (tmpfs): todo lo que se ponga ahí desaparece al reiniciar.
volatile_dir() {
    local d
    for d in /tmp /dev/shm /run /dev; do
        if dsh "grep -q ' $d tmpfs ' /proc/mounts && echo ok" 2>/dev/null | grep -q ok; then
            echo "$d"; return
        fi
    done
    return 1
}

require_backup() {
    local last
    last="$(ls -1d "$BACKUP_DIR"/*/ 2>/dev/null | tail -n1 || true)"
    [[ -n "$last" && -f "$last/BACKUP_OK" ]] || \
        die "No hay un backup completo y verificado en $BACKUP_DIR. Ejecuta primero scripts/01_backup.sh"
    log "Backup verificado encontrado: $last"
}
