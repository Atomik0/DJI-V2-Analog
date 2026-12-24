#!/usr/bin/env bash
# "Flasheo" SEGURO: copia el payload a la RAM de las gafas (tmpfs) y lo ejecuta.
# No toca ninguna partición: al reiniciar las gafas todo desaparece y vuelven al estado original.
#
# Uso: scripts/03_deploy.sh <payload_dir> [--apply] [--timeout SEG] [--allow-devmem]
#   Sin --apply solo muestra lo que haría (simulación).
#   El payload debe contener un ejecutable 'run.sh' como punto de entrada.
source "$(dirname "$0")/common.sh"

payload=""; apply=0; timeout_s=60; lint_flag=""
while [[ $# -gt 0 ]]; do
    case "$1" in
        --apply)        apply=1 ;;
        --timeout)      timeout_s="${2:?}"; shift ;;
        --allow-devmem) lint_flag="--allow-devmem" ;;
        -*)             die "Opción desconocida: $1" ;;
        *)              payload="$1" ;;
    esac
    shift
done
[[ -d "$payload" ]] || die "Uso: $0 <payload_dir> [--apply] [--timeout SEG] [--allow-devmem]"
[[ -f "$payload/run.sh" ]] || die "El payload debe contener run.sh"
[[ "$timeout_s" =~ ^[0-9]+$ && "$timeout_s" -ge 1 && "$timeout_s" -le 3600 ]] || die "--timeout debe estar entre 1 y 3600"

# 1. Revisión estática del payload (en el host, antes de tocar nada).
"$ROOT_DIR/scripts/safety_lint.sh" "$payload" $lint_flag || die "El payload no pasó safety_lint."

# 2. Comprobaciones del dispositivo.
require_adb
require_one_device
require_root
check_device_model 1
require_backup

vol="$(volatile_dir)" || die "No hay ningún tmpfs en las gafas; me niego a escribir fuera de RAM."
remote="$vol/$REMOTE_NAME"
# Defensa extra: la ruta remota debe estar bajo el tmpfs y no ser la raíz.
[[ "$remote" == "$vol/$REMOTE_NAME" && "$remote" != "/" ]] || die "Ruta remota inválida: $remote"

size_kb="$(du -sk "$payload" | awk '{print $1}')"
free_kb="$(dsh "df -k $vol" | awk 'NR==2{print $4}')"
log "Payload: ${size_kb} KiB; libre en $vol: ${free_kb:-?} KiB"
if [[ "$free_kb" =~ ^[0-9]+$ ]] && (( size_kb * 2 > free_kb )); then
    die "Poca RAM libre en $vol para este payload."
fi

log "Plan:"
echo "    - adb push $payload -> $remote (RAM, volátil)"
echo "    - ejecutar $remote/run.sh durante máx. ${timeout_s}s, salida en $remote/log.txt"
echo "    - recuperar el log a $ROOT_DIR/logs/"
echo "    - para volver al estado original: scripts/04_rollback.sh  (o simplemente reiniciar las gafas)"

if [[ "$apply" -ne 1 ]]; then
    warn "Simulación: no se ha hecho nada. Repite con --apply para ejecutar."
    exit 0
fi
confirm "Se copiará y ejecutará el payload en RAM de las gafas."

dsh "rm -rf '$remote' && mkdir -p '$remote'"
"$ADB" push "$(host_path "$payload")/." "$remote/" >/dev/null
dsh "chmod -R 755 '$remote'"

# Ejecuta en segundo plano y guarda el PID para el rollback.
dsh "cd '$remote' && (sh ./run.sh > log.txt 2>&1 & echo \$! > pid)"
pid="$(dsh "cat '$remote/pid'")"
log "Payload en ejecución (PID $pid). Ctrl+C detiene y hace rollback."

trap '"$ROOT_DIR/scripts/04_rollback.sh"; exit 130' INT TERM
for ((t = 0; t < timeout_s; t++)); do
    dsh "kill -0 $pid 2>/dev/null && echo vivo" | grep -q vivo || break
    sleep 1
done
trap - INT TERM

mkdir -p "$ROOT_DIR/logs"
logfile="$ROOT_DIR/logs/run-$(date +%Y%m%d-%H%M%S).txt"
"$ADB" pull "$remote/log.txt" "$(host_path "$logfile")" >/dev/null 2>&1 || true
log "Log guardado en $logfile"

"$ROOT_DIR/scripts/04_rollback.sh"
