# Guía paso a paso: ¿se puede recibir analógico sin adaptador en mis Goggles V2?

Para ejecutar en casa, con las gafas delante. Sigue el orden. Cada paso dice qué esperar y cuándo
parar. Nada de esto escribe en la memoria de las gafas: todo es lectura o se ejecuta en RAM.

---

## PASO 0 — Preparar el PC (10 min, sin gafas)

```bash
sudo apt update && sudo apt install -y adb gcc make python3
cd "/home/vhuerta/Escritorio/DJI v2/dsp" && make && ./test.sh
```
Esperado: las 3 pruebas dicen `PASA`. Confirma que el decodificador funciona antes de tocar nada.

---

## PASO 1 — Revisar el firmware ANTES de rootear (evita bloquear el equipo)

En las gafas: menú → ajustes → versión de firmware. Apúntala.
- Si el modo DIY está en **01.00.06.07 o superior**, el root por WTFOS puede estar bloqueado y no se
  puede bajar de versión. En ese caso, para y dime la versión antes de seguir.
- Si es anterior, puedes rootear. **No actualices** el modo DIY para "ponerte al día": perderías el root.

---

## PASO 2 — Rootear con WTFOS

1. Conecta las gafas al PC por USB-C.
2. En el PC abre Chrome/Edge y ve a **https://fpv.wtf**.
3. Sigue el asistente de la web (detecta las gafas y aplica el root). Es el método oficial de la
   comunidad, por el navegador.
4. Al terminar, comprueba desde el PC:
```bash
adb devices        # debe listar 1 dispositivo como "device"
adb shell id       # debe decir uid=0(root)
```
Si `adb devices` pide autorizar, acepta en las gafas. Si `id` no dice uid=0, el root no quedó bien.

---

## PASO 3 — Comprobaciones previas (solo lectura)

```bash
cd "/home/vhuerta/Escritorio/DJI v2"
scripts/00_preflight.sh
```
Esperado: reconoce el dispositivo, confirma root y encuentra un directorio en RAM (tmpfs).
Si dice que el modelo no es `gl170`, cópiame la línea exacta antes de continuar.

---

## PASO 4 — Copia de seguridad COMPLETA (imprescindible)

```bash
scripts/01_backup.sh
```
Esperado: copia todas las particiones a `backups/<fecha>/` y verifica cada una por hash. Al final:
`Backup completo y verificado`. Tarda según el tamaño.

> Cuando acabe, copia esa carpeta `backups/<fecha>/` a un disco externo o la nube. Es tu red de
> seguridad: con ella y DJI Assistant 2 se puede recuperar el equipo.

Sin un backup verificado, el paso de despliegue se niega a ejecutarse.

---

## PASO 5 — Reconocimiento del hardware (solo lectura)

```bash
scripts/02_recon.sh
```
Esperado: crea `recon/<fecha>/` con volcados del sistema (dispositivos, módulos, dmesg, qué proceso
abre qué nodo de `/dev`, etc.). No modifica nada.

---

## PASO 6 — Primer veredicto automático

```bash
scripts/05_analyze_recon.sh
```
Lee el recon y da un veredicto (0 a 3 puntos):
- **POCO PROBABLE (0)** → la radio seguramente entrega solo vídeo decodificado. No hay vía por
  software. Fin del experimento; la opción real es AV-in + módulo.
- **INCIERTO (1)** → falta evidencia; lo revisamos juntos a mano.
- **PLAUSIBLE (2-3)** → hay indicios de una ruta hacia muestras crudas. Merece la pena seguir.

**Aquí es donde me mandas los resultados** (ver PASO 7).

---

## PASO 7 — Enviarme los datos para el veredicto firme

Comprime y mándame la carpeta del recon (no lleva datos personales, son volcados del sistema):
```bash
cd "/home/vhuerta/Escritorio/DJI v2"
tar czf recon.tgz recon/
```
Súbeme `recon.tgz` (o pega el texto de `recon/<fecha>/PISTAS_radio.txt` y `open_devs.txt`).
Con eso reviso a mano los nodos de radio y te digo si vamos a la Fase B o paramos.

---

## PASO 8 — Probar la cadena de despliegue SIN riesgo (opcional, recomendado)

Antes de nada serio, prueba que el "flasheo en RAM" funciona con el payload inofensivo:
```bash
scripts/03_deploy.sh payload-ejemplo               # solo simula, no toca nada
scripts/03_deploy.sh payload-ejemplo --apply --timeout 20
```
Esperado: copia el ejemplo a RAM, lo ejecuta, trae un log a `logs/` y hace rollback solo.
Así confirmas que todo el mecanismo va bien antes de usar un payload real.

---

## PASO 9 — Dejar las gafas como estaban

```bash
scripts/04_rollback.sh --reboot
```
Borra cualquier cosa que quedara en RAM y reinicia. Como nunca escribimos en la memoria, las gafas
vuelven a su estado original. El root de WTFOS sí permanece (es lo que querías).

---

## Resumen de decisiones

| Resultado del PASO 6 | Qué significa | Qué hacemos |
|---|---|---|
| POCO PROBABLE | La señal analógica se descarta dentro del chip | Parar. Usar AV-in + módulo receptor |
| INCIERTO | Datos insuficientes | Revisar juntos el recon |
| PLAUSIBLE | Hay un posible camino a I/Q | Fase B: medir el tráfico del nodo en RAM |

## Si algo va mal

- **adb no ve las gafas:** cable USB de datos (no solo carga), acepta la autorización en las gafas.
- **Un servicio de vídeo se queda parado tras una prueba:** `scripts/04_rollback.sh --reboot`.
- **Miedo a haber roto algo:** reinstala el firmware oficial con DJI Assistant 2 (serie FPV). Por eso
  el backup del PASO 4 es obligatorio.
- **Cualquier duda:** pásame la salida del comando y seguimos.
