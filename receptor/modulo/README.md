# Módulo `sdrring` (opcional)

Da al receptor una vista **con caché** de las muestras de radio. Copiarlas sin caché cuesta 59–71 µs
por línea de vídeo, casi todo el tiempo disponible; el proyecto de origen midió unos 2 µs con caché.

> **Estado: compilado y comprobado en el PC. Todavía no se ha cargado en unas gafas.**
> La mejora de arriba es del proyecto de origen, no una medición de este módulo.

## Qué hace y qué no

- Solo lee una zona fija: los dos anillos I/Q (`0xFAD76000`, 724 KB). Rechaza cualquier otra dirección,
  la escritura y la ejecución.
- No toca registros, transmisión, TrustZone ni memoria permanente.
- Un solo programa a la vez. Al cerrarlo se deshace la vista de memoria.
- Es opcional: sin él, el receptor funciona como siempre.

**Riesgo:** es código dentro del kernel. Si algo falla puede colgar las gafas hasta apagarlas y
encenderlas; la batería o el cable deben poder desconectarse. No deja nada guardado.

## Por qué es compatible sin cabeceras oficiales

El kernel no pide versiones por símbolo, y los módulos de DJI incluyen información de depuración con el
formato exacto de sus estructuras. `comprobar.py` contrasta con ellos el identificador de versión,
`struct module`, las estructuras usadas, los símbolos exportados y los tipos de reubicación.
Solo vale para el kernel `4.9.130-rt125-gd0ff6e0ec4f2` (firmware 01.00.0606); en otro, `modulo.sh`
se niega a cargarlo.

## Compilar y comprobar

```bash
ANDROID_NDK_HOME=/ruta/android-ndk-r29 modulo/compilar.sh
```
```bash
cc -o /tmp/prueba modulo/prueba_pc.c && /tmp/prueba
```
```bash
adb shell cat /proc/kallsyms > kallsyms.txt
adb pull /system/lib/modules/pigeon_modem.ko
DWARFDUMP=/ruta/llvm-dwarfdump python3 modulo/comprobar.py modulo/sdrring.ko kallsyms.txt pigeon_modem.ko
```

No publiques `kallsyms.txt` ni los módulos de DJI.

## Cargar

```powershell
powershell -ExecutionPolicy Bypass -File receptor\iniciar-analogico.ps1 -Modulo
```

Para retirarlo, en modo HD: `adb shell /tmp/modulo.sh quitar`, o apaga las gafas.
