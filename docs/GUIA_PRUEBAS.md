# Guía paso a paso

De unas Goggles V2 de serie a ver analógico. Las rutas son relativas a la raíz del repositorio.
En Windows, ejecuta los `.sh` en Git Bash.

## 1. Preparar el PC

- `adb` (Android platform-tools) y Android NDK r29 para compilar el receptor.
- Para las pruebas de `dsp/`: `gcc`, `make` y `python3` (Linux o WSL).

## 2. Root

1. Las gafas necesitan root de WTFOS: https://fpv.wtf (Chrome o Edge, cable USB de datos).
2. **No te fíes solo de la versión del menú:** el modo DIY y el modo DJI FPV tienen firmwares distintos.
3. Si la web no deja rootear, puede que haga falta volver a 01.00.0606. En la unidad de estas pruebas, que
   mostraba 01.07.00.00, se consiguió con la herramienta *butter* de la comunidad. Escribe firmware:
   es la única parte con riesgo serio. Usa alimentación estable y no desconectes el cable.
4. Cierra la pestaña de fpv.wtf al acabar, porque retiene el USB, y comprueba:

```bash
adb shell id
```
Debe decir `uid=0(root)`.

## 3. Comprobación y copia de seguridad

```bash
scripts/00_preflight.sh
```
```bash
scripts/01_backup.sh
```
Debe terminar en `Backup completo y verificado`. Guarda otra copia fuera del PC y no la publiques.

## 4. Compilar y cargar

```bash
cd receptor && ANDROID_NDK_HOME=/ruta/android-ndk-r29 ./build.sh
```
```powershell
powershell -ExecutionPolicy Bypass -File receptor\iniciar-analogico.ps1
```

Ya puedes quitar el USB. Mantén Atrás 3 segundos para entrar en analógico y púlsalo dos veces para salir.
Si no conoces el canal del dron: Centro → Buscar canal.

## 5. Medir

```bash
receptor/pruebas/medir.sh R8
```

Durante la prueba la pantalla se apaga y vuelve: es la interfaz de DJI cerrándose y abriéndose.

| Dato | Qué significa | Referencia en R8 |
|---|---|---|
| `mok` | líneas con sincronismo válido | 83–96 % |
| `pushes` | presentaciones por segundo | 51–57 en Rápida |
| `rendered=0` | no hay señal: transmisor apagado u otro canal | |
| último número | interfaz de DJI restaurada | `1` |

## Si algo va mal

- **El analógico ya no aparece:** las gafas se apagaron o se reiniciaron; repite la carga.
- **adb no ve las gafas:** cierra fpv.wtf y usa un cable de datos.
- **Pantalla en negro que no vuelve:** apaga y enciende las gafas. El receptor no deja nada guardado.
- **Quitar todo de la RAM:** reinicia las gafas.

## Investigar por tu cuenta

`scripts/02_recon.sh` y `05_analyze_recon.sh` vuelcan y resumen el sistema en solo lectura.
`scripts/03_deploy.sh payload-ejemplo` simula un despliegue; con `--apply --timeout 20` lo ejecuta en RAM.
