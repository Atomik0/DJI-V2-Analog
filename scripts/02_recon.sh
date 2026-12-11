#!/usr/bin/env bash
# Fase 1b: reconocimiento en vivo del enlace SoC <-> chip de radio P1. Solo lectura.
source "$(dirname "$0")/common.sh"

require_adb
require_one_device
require_root
check_device_model 0

out="$ROOT_DIR/recon/$(date +%Y%m%d-%H%M%S)"
mkdir -p "$out"

grab() {  # grab <archivo> <comando remoto>
    log "$1"
    dsh "$2" > "$out/$1" 2>&1 || true
}

grab uname.txt          'uname -a'
grab cpuinfo.txt        'cat /proc/cpuinfo'
grab cmdline.txt        'cat /proc/cmdline'
grab mounts.txt         'cat /proc/mounts'
grab lsmod.txt          'lsmod 2>/dev/null || cat /proc/modules'
grab iomem.txt          'cat /proc/iomem'
grab interrupts.txt     'cat /proc/interrupts'
grab devices.txt        'cat /proc/devices'
grab dev_tree.txt       'ls -lR /dev'
grab sys_bus.txt        'ls -lR /sys/bus/spi /sys/bus/sdio /sys/bus/usb /sys/bus/platform/devices 2>/dev/null'
grab misc.txt           'ls -l /sys/class/misc 2>/dev/null'
grab ps.txt             'ps -A 2>/dev/null || ps'
grab dmesg.txt          'dmesg'
grab firmware_dirs.txt  'ls -lR /system/etc/firmware /vendor/firmware /lib/firmware /amt 2>/dev/null'
grab device_tree.txt    'find /proc/device-tree -maxdepth 3 2>/dev/null'
grab dt_compat.txt      'for f in $(find /proc/device-tree -name compatible 2>/dev/null); do echo "$f: $(cat $f | tr "\0" " ")"; done'
grab dji_procs.txt      'ps -A 2>/dev/null | grep -i -E "dji|glass|modem|sdr|cp_|p1" || true'
grab open_devs.txt      'for p in /proc/[0-9]*; do ls -l $p/fd 2>/dev/null | grep -E "/dev/" | sed "s|^|$(cat $p/comm 2>/dev/null): |"; done'

# Pista rápida: nodos y módulos que suelen estar relacionados con el módem/baseband.
grep -i -E 'sdr|modem|bb|p1|spi|sdio|cp|rf|dsp' "$out/dev_tree.txt" "$out/lsmod.txt" "$out/dmesg.txt" \
    > "$out/PISTAS_radio.txt" 2>/dev/null || true

log "Resultados en $out (revisa primero PISTAS_radio.txt y open_devs.txt)"
