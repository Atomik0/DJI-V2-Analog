# DJI FPV Goggles V2: vídeo analógico 5.8 GHz con la radio interna

Receptor FPV analógico para las Goggles V2 **sin módulo externo**. Usa la radio que ya traen las gafas,
funciona en RAM y convive con el modo HD de DJI: se cambia de uno a otro con el botón Atrás.

> ## Funciona, pero no vueles solo con esto
> La radio deja de escuchar 3–4 ms cada ~20 ms y la CPU (un solo núcleo) no llega a decodificar todas
> las líneas. La imagen es fluida y legible, pero **cada zona se refresca a trozos y puede quedarse
> atrasada**. Sirve para banco, comprobar cámara y transmisor, y mirar como espectador. Para pilotar, usa
> un receptor analógico conectado a la entrada **AV-IN** que las V2 traen de serie.

## Qué está probado

Medido en unas Goggles V2 con firmware 01.00.0606, en interior y con el dron cerca:

| | Resultado |
|---|---|
| Recepción en directo | R5 (5806 MHz) y R8 (5917 MHz), dos drones, cámaras NTSC, en color |
| Actualizaciones de pantalla | **51–57 por segundo** en "Rápida"; unas 26 en "Nítida" (R8) |
| Líneas válidas en R8 | 83–96 % de las medidas |
| Líneas dibujadas en R8 | 1.800–2.900 por segundo; **unas 4.300 con el [módulo opcional](receptor/modulo/)**. La cámara emite ~15.700 |
| Canales | 47 de 48 (R, A, B, E, F y L); E8 (5945 MHz) queda fuera de la radio |
| Vuelta a HD | la interfaz de DJI se restauró en todas las pruebas |

**Sin probar:** cámara PAL real (solo señal simulada), alcance, vuelo, y los botones
izquierda/derecha (su código está supuesto). El retraso total cámara-pantalla **no se ha medido**.

## Uso

Necesitas las gafas con root (ver [guía](docs/GUIA_PRUEBAS.md)), `adb` y el Android NDK.

1. Compilar (Linux, macOS o Git Bash):

   ```bash
   cd receptor && ANDROID_NDK_HOME=/ruta/android-ndk-r29 ./build.sh
   ```

2. Cargarlo en las gafas (Windows):

   ```powershell
   powershell -ExecutionPolicy Bypass -File receptor\iniciar-analogico.ps1
   ```

3. En las gafas:

| Botón | Acción |
|---|---|
| Atrás, 3 segundos | pasar de HD a analógico |
| Atrás, dos veces | volver a HD |
| Arriba / abajo | cambiar de canal |
| Centro | menú: buscar canal, banda, respuesta, norma, imagen, antena… |

Todo está en RAM: **al apagar las gafas se borra** y hay que repetir el paso 2.

"Respuesta" permite elegir entre **Rápida** (cada línea va a la pantalla en cuanto se decodifica; para
imagen en movimiento) y **Nítida** (espera a componer el cuadro entero; para imagen quieta).

## Contenido

| Carpeta | Qué es |
|---|---|
| [`receptor/`](receptor/) | El receptor, su interfaz y sus pruebas. [Origen y licencias](receptor/ORIGEN.md) |
| [`docs/HALLAZGOS.md`](docs/HALLAZGOS.md) | Cómo funciona, qué se midió, qué se descartó y qué queda por mejorar |
| [`docs/GUIA_PRUEBAS.md`](docs/GUIA_PRUEBAS.md) | Paso a paso: root, copia de seguridad, carga y medición |
| [`docs/ARQUITECTURA_Y_OPCIONES.md`](docs/ARQUITECTURA_Y_OPCIONES.md) | Hardware, compatibilidad y alternativa por AV-IN |
| [`docs/METODO_INGENIERIA_INVERSA.md`](docs/METODO_INGENIERIA_INVERSA.md) | El método de investigación y cómo acabó cada fase |
| `scripts/` | Comprobación, copia de seguridad, reconocimiento, despliegue y vuelta atrás |
| `dsp/` | Decodificador de referencia para PC, en gris; sirve para analizar capturas |

## Seguridad

- Nada se escribe en la memoria permanente. Reiniciar devuelve las gafas a su estado original.
- Solo recepción: no se usa ningún comando de transmisión.
- `/dev/mem` se abre en solo lectura. La opción `-shadow` del proyecto original, que escribe registros
  del chip, está desactivada.
- El [módulo de kernel](receptor/modulo/) es opcional, solo lee y no se carga si no lo pides (`-Modulo`).
  Un fallo suyo podría colgar las gafas hasta apagarlas; en las pruebas no ha ocurrido.
- Un vigilante restaura la interfaz de DJI si el receptor se cuelga o se cierra.
- `scripts/01_backup.sh` copia y verifica las particiones; `03_deploy.sh` no trabaja sin esa copia y
  `safety_lint.sh` bloquea los payloads con órdenes persistentes.

Aun así es software no oficial, con riesgo para el equipo y la garantía. Nunca subas `backups/` ni
`recon/`: contienen datos de tu unidad.

## Pruebas

```bash
cd dsp && make test
```
```bash
receptor/pruebas/test.sh
```
```bash
receptor/pruebas/medir.sh R8
```

Las dos primeras no necesitan gafas. La tercera mide 5 segundos en directo y, mientras, la interfaz de
DJI se cierra y vuelve a abrirse: parece un reinicio, pero no lo es.

## Créditos

El receptor parte de [neonlightzz/goggles-v2-analog-sdr](https://github.com/neonlightzz/goggles-v2-analog-sdr)
(MIT), que encontró el acceso a las muestras de radio.
