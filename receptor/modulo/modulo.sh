#!/system/bin/sh
# Carga y descarga de sdrring en las gafas. Solo RAM: al apagarlas desaparece.
#   /tmp/modulo.sh cargar | quitar | estado
KO=/tmp/sdrring.ko
KERNEL=4.9.130-rt125-gd0ff6e0ec4f2
DEV=/dev/sdrring
cargado() { grep -q '^sdrring ' /proc/modules; }

case "$1" in
cargar)
    cargado && { echo "ya estaba cargado"; exit 0; }
    [ "$(uname -r)" = "$KERNEL" ] || { echo "NO se carga: este kernel es $(uname -r), el modulo es para $KERNEL"; exit 1; }
    [ -f "$KO" ] || { echo "falta $KO"; exit 1; }
    insmod "$KO" || { echo "el kernel lo ha rechazado; todo sigue como estaba"; exit 1; }
    n=0; while [ ! -c "$DEV" ] && [ $n -lt 3 ]; do sleep 1; n=$((n + 1)); done
    if [ ! -c "$DEV" ]; then
        while read -r m nombre; do [ "$nombre" = sdrring ] && mknod "$DEV" c 10 "$m"; done </proc/misc
    fi
    chmod 400 "$DEV" 2>/dev/null
    [ -c "$DEV" ] || { rmmod sdrring; echo "sin $DEV; modulo retirado"; exit 1; }
    echo "cargado" ;;
quitar)
    cargado || { echo "no estaba cargado"; exit 0; }
    rmmod sdrring || { echo "en uso: sal antes del modo analogico"; exit 1; }
    rm -f "$DEV"
    echo "retirado" ;;
estado)
    cargado && echo "cargado" || echo "no cargado" ;;
*) echo "uso: $0 cargar|quitar|estado"; exit 1 ;;
esac
