#!/system/bin/sh
# HD <-> analog with the goggles' own Back button. RAM only: gone after a power cycle.
#   /tmp/dual.sh start    HD as usual; hold Back 3 s -> analog; Back twice -> HD
#   /tmp/dual.sh stop     leave everything in stock HD mode
#   /tmp/dual.sh status
# While waiting in HD it only reads the key device; the DJI interface is untouched.
BIN=/tmp/sdr_analog_live
PIDF=/tmp/dual.pid
alive() { p=$(cat "$PIDF" 2>/dev/null); [ -n "$p" ] && kill -0 "$p" 2>/dev/null; }

case "$1" in
start)
    alive && { echo "ya activo"; exit 0; }
    [ -x "$BIN" ] && [ -x /tmp/run_analog.sh ] || { echo "faltan archivos en /tmp"; exit 1; }
    setsid /system/bin/sh "$0" loop </dev/null >/dev/null 2>&1 &
    sleep 1
    alive && echo "activo" || { echo "no arranca"; exit 1; } ;;
stop)
    p=$(cat "$PIDF" 2>/dev/null)
    rm -f "$PIDF"                       # the loop ends as soon as its current step does
    [ -n "$p" ] && kill "$p" 2>/dev/null
    w=$(cat /tmp/dual.wait 2>/dev/null); [ -n "$w" ] && kill "$w" 2>/dev/null
    rm -f /tmp/dual.wait
    a=$(cat /tmp/sdr_analog.lock 2>/dev/null)
    [ -n "$a" ] && kill -TERM "$a" 2>/dev/null
    n=0; while [ -f /tmp/sdr_analog.lock ] && [ $n -lt 8 ]; do sleep 1; n=$((n + 1)); done
    [ "$(getprop dji.glasses_wm150_service)" = 1 ] || setprop dji.glasses_wm150_service 1
    echo "parado; interfaz DJI=$(getprop dji.glasses_wm150_service)" ;;
loop)
    echo $$ >"$PIDF"
    while [ "$(cat "$PIDF" 2>/dev/null)" = "$$" ]; do
        "$BIN" -waitback & w=$!
        echo $w >/tmp/dual.wait
        wait $w || break
        KEEP=1 /system/bin/sh /tmp/run_analog.sh -W -ui -Fdbg
        sleep 1
    done
    rm -f /tmp/dual.wait ;;
status)
    alive && echo "activo" || echo "inactivo"
    [ -f /tmp/sdr_analog.lock ] && echo "modo: analogico" || echo "modo: HD" ;;
*) echo "uso: $0 start|stop|status" ;;
esac
