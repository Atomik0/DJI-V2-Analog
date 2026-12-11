# DJI FPV Goggles V2: recepción analógica sin hardware externo (investigación)

Kit para investigar si el chip de radio de las Goggles V2 puede entregar muestras I/Q crudas
y, si es así, demodular vídeo analógico FPV dentro de las gafas.

> **Estado honesto:** la Fase 2 (sacar I/Q crudo del chip de radio) es un problema de investigación
> **sin resolver**. No se conoce ningún modo de diagnóstico que lo permita y puede que el silicio no
> lo soporte. Este kit no "activa" la recepción analógica: te da las herramientas para investigarlo
> sin poner en riesgo las gafas, y un decodificador ya probado para cuando haya muestras.

## Principio de seguridad: nada se escribe en la flash

| Protección | Dónde |
|---|---|
| Backup completo de todas las particiones, verificado por hash, **obligatorio** antes de desplegar | `01_backup.sh`, `require_backup` |
| El "flasheo" copia el payload a **RAM (tmpfs)**. Reiniciar = gafas en estado original | `03_deploy.sh` |
| Linter que bloquea `dd of=/dev/…`, `/dev/mtd`, `remount rw`, escrituras a `/system`, `/data`, `/opt`…, `setprop persist`, fastboot, actualizaciones de firmware | `safety_lint.sh` |
| `/dev/mem` (escribir registros del chip) bloqueado salvo `--allow-devmem` explícito | `safety_lint.sh` |
| Solo funciona con el modelo de dispositivo esperado (`gl170`) | `check_device_model` |
| Simulación por defecto; hace falta `--apply` y escribir `SI` | `03_deploy.sh` |
| Tiempo máximo de ejecución y rollback automático (también con Ctrl+C) | `03_deploy.sh`, `04_rollback.sh` |

**No hay script para escribir firmware del módem ni particiones.** Es justo la operación que
puede brickear el equipo, y hoy no hay nada probado que valga la pena escribir. Si alguna vez algo
sale mal a nivel de sistema, la vía de recuperación es reflashear el firmware oficial con
**DJI Assistant 2 (serie FPV)**. El backup sirve como referencia forense y para comparar.

## Requisitos

```bash
sudo apt install adb gcc make python3
```

Gafas con root aplicado mediante WTFOS (https://fpv.wtf), conectadas por USB y con `adb shell` como root.

## Procedimiento

```bash
scripts/00_preflight.sh
```
Comprueba adb, root, modelo y tmpfs disponible. Solo lectura.

```bash
scripts/01_backup.sh
```
Copia todas las particiones a `backups/<fecha>/` y verifica cada una con hash. Guarda una copia
fuera del PC. Para omitir particiones grandes: `EXCLUDE="userdata" scripts/01_backup.sh`
(el backup sigue contando como completo; omite solo lo que sepas que no necesitas).

```bash
scripts/02_recon.sh
```
Fase 1: vuelca `/dev`, módulos, device tree, `iomem`, interrupciones, `dmesg` y qué procesos abren
qué nodos de `/dev`, a `recon/<fecha>/`. Empieza por `PISTAS_radio.txt` y `open_devs.txt`: ahí se ve
el canal entre el SoC y el chip de radio.

```bash
scripts/03_deploy.sh payload-ejemplo
```
Simulación: muestra el plan sin tocar nada.

```bash
scripts/03_deploy.sh payload-ejemplo --apply --timeout 30
```
Copia `payload-ejemplo/` a `/tmp/analog-rx` en las gafas, ejecuta `run.sh`, trae el log a `logs/`
y hace rollback.

```bash
scripts/04_rollback.sh --reboot
```
Detiene todo, borra el directorio en RAM y reinicia las gafas.

Tus experimentos van en un directorio propio con un `run.sh`, igual que `payload-ejemplo/`.

## Fase 3: decodificador FM + CVBS (`dsp/`)

Demodulador FM (`Δφ = arg(z[n]·z*[n-1])`) + detector de hsync/vsync + reconstrucción de la
luminancia, en C y en flujo (muestra a muestra). Saca un PGM por campo.

```bash
cd dsp && make test
```
Genera I/Q sintético (PAL, 8 barras de gris, FM a 20 Msps) y comprueba la decodificación. Pasa con
señal limpia, con SNR de 25 dB y con 1 MHz de offset de portadora.

```bash
./fm_cvbs -r 20e6 -d 8e6 -f s16 -o salida/ captura.iq
```
Para muestras reales: `-r` es la tasa de muestreo y `-d` la desviación en Hz por unidad de CVBS
(ajústala hasta que el sync quede cerca de -0.3).

```bash
make arm
```
Binario estático ARMv7 para las gafas (requiere `gcc-arm-linux-gnueabihf`).

Pendiente: color (PAL/NTSC), entrelazado, NEON, y entrega a la pantalla (Fase 4).

## Avisos sobre el plan original

Algunos datos del plan de partida **no están verificados** y conviene confirmarlos en `recon/`
antes de fiarse de ellos:
- (Corregido) El chip de radio **no** es un Artosyn ni un coprocesador aparte: el DJI P1 es a la vez
  procesador principal (Linux en un núcleo) y banda base (RTOS "SDR" en el otro), con memoria
  compartida. Ver [docs/ARQUITECTURA_Y_OPCIONES.md](docs/ARQUITECTURA_Y_OPCIONES.md).
- Que haya un paquete WTFOS llamado `av-in-mod`.
- (Verificado en dic. 2026) El precedente de las Goggles 3 **sí existe**: el mod "Visor"/OpenGoggles
  recibe analógico con la radio interna, solo en firmware v01.00.1600. Es otra generación de hardware;
  no cubre las FPV Goggles V2.
- El firmware de la versión: confirma en la web de WTFOS qué versiones se pueden rootear hoy.
- La resolución del ADC del chip y si el ancho de banda puede ajustarse a ~20 MHz.

Si el ADC está cableado directamente al bloque OFDM sin salida hacia el bus, el proyecto termina en
la Fase 2. Eso **no se arregla con software** y no merece la pena arriesgar las gafas intentándolo.
