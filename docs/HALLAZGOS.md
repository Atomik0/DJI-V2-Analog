# Hallazgos

Este repositorio empezó con una pregunta: ¿entrega el chip de radio muestras I/Q crudas a Linux?
**Sí.** Aquí se separa lo medido en estas gafas (firmware 01.00.0606), lo tomado del
[proyecto de origen](../receptor/ORIGEN.md) y lo que no se sabe.

## 1. Cómo llega la señal

1. El modo Watch de la radio (`dji_mb_ctrl`, comando `0x09/0x41`) sintoniza en recepción a 20 MHz.
2. La radio deja las muestras (30,72 Msps, usadas a 15,36) en un anillo de 3 bloques de 1 ms.
   Hay uno por antena: `0xFAD76780` y `0xFADD0780`.
3. El receptor lo lee con `/dev/mem` en solo lectura, demodula FM, engancha sincronismos, decodifica
   color y dibuja en la pantalla.

Rango sintonizable: 5270–5924 MHz. La banda oficial de DJI (5725–5850) no limita la recepción.

## 2. Los dos límites

**La radio hace pausas** de 3–4 ms cada ~20 ms. Lo emitido en ese rato se pierde. El proyecto de origen
revisó los comandos de recepción de serie y no encontró ninguno que lo evite.

**Hay un solo núcleo** (Cortex-A7, ~1,2 GHz). Una línea de vídeo dura 63,5 µs y procesarla cuesta más:

| Etapa, por línea | Coste medido en directo |
|---|---|
| Copiar del anillo (memoria sin caché) | 59–71 µs |
| Demodular FM | 24–30 µs |
| Medir sincronismo | 2–5 µs |
| Decodificar imagen | 31–35 µs |
| Decodificar imagen y dibujarla (Rápida) | 75–86 µs |

Por eso se dibuja solo una parte de las líneas, y el resto conserva lo anterior.

## 3. Por qué se veía lento y qué cambió

El modo original compone el cuadro completo cada dos campos. Eso bloqueaba el núcleo **~15 ms de media
(hasta 38)**, y las líneas que llegaban mientras tanto se perdían.

En "Rápida" no hay cuadro que esperar: cada línea se dibuja al decodificarse y se presenta en cada campo.
Además:
- cada campo refresca filas alternas, y las más atrasadas tienen prioridad;
- con movimiento, una fila perdida entre dos nuevas se rellena con su media;
- un destello de una sola fila se descarta si no coincide ni con su pasado ni con su vecina.

Medido en R8, 5 s por prueba, con la escena en movimiento y no idéntica entre pruebas:

| | Nítida (3 pruebas) | Rápida (7 pruebas) |
|---|---|---|
| Presentaciones por segundo | 25,5–25,8 | 51,0–56,6 |
| Líneas decodificadas en 5 s | 8.072–10.524 | 8.833–14.624 |
| Líneas válidas | 89,1–91,9 % | 82,7–95,9 % |

Más presentaciones no equivale a imagen completa: en el último campo de las cinco primeras pruebas se habían
renovado, en "Rápida", solo 55–80 filas de 240, y la fila más antigua tenía entre 7 y 53 campos (0,1–0,9 s).
**Ese es el motivo de no recomendarlo para pilotar.**

### Con el módulo de caché

El [módulo opcional](../receptor/modulo/) baja la copia de 66–68 a 1–2 µs por línea. Con él, el receptor
renueva todas las filas si va sobrado de tiempo y prioriza las más atrasadas si no. Resultado en R8:
**4.260–4.310 líneas por segundo** (3 pruebas), frente a 1.980–2.860 sin módulo en la misma sesión. Es
en torno al 27 % de lo que emite la cámara. La demodulación FM sube a ~41 µs porque asume la lectura.

Las pausas de la radio siguen igual, así que la recomendación de no pilotar no cambia.

### Saturación, dos antenas y NV12

- **Causa principal de las franjas:** la ganancia automática de la radio salta por tramos y a veces satura el
  conversor (muestras clavadas en ±4095). Con el dron a 1–2 m, hasta un tercio de las muestras de una línea.
  Reconstruirlas por envolvente constante no redujo el ruido (427 líneas analizadas), así que se descartó.
- **Las dos antenas se escriben a la vez** (desfase de 0–1 µs) y no siempre se saturan juntas. Con el módulo y la
  antena en automática se elige la mejor en cada bloque de 1 ms. La segunda gana en pocos bloques (1–9 %).
- **Líneas malas:** se juzgan por el ruido real de su sincronismo, no por su nivel. Así se aprovechan bloques muy
  débiles que antes se tiraban y se rechazan otros fuertes pero ruidosos. Si ambas antenas están saturadas se
  conserva el color anterior de la fila.
- **NV12:** la pantalla lee este formato directamente y cada fila escribe 2,7 veces menos memoria. Decodificar y
  dibujar una línea baja de ~89 a 64–70 µs. `-rgba` recupera el formato anterior.

| R8, 5 s por prueba, alternando | Líneas por segundo |
|---|---|
| NV12 + dos antenas (3 pruebas) | 4.370–4.430 y una de 3.910 |
| RGBA + dos antenas (1 prueba) | 3.650 |
| Versión anterior (1 prueba) | 4.030, incluidas las líneas ruidosas que ahora se rechazan |

La mejora principal es de limpieza, no de velocidad: sigue siendo en torno al 28 % de lo que emite la cámara.

## 4. Correcciones de imagen

- **Texto ilegible.** Lo causaban el filtro de rayas y un temblor vertical de 4 líneas. Se corrigió con un
  ancla vertical NTSC exacta (anchura de los pulsos de sincronismo vertical) y filtros que respetan
  lo que se repite.
- **Saltos de nivel.** Tras cada pausa la frecuencia salta hasta ~1 MHz. Se sigue con un nivel rápido por
  línea y otro lento.
- **Blancos invertidos.** El blanco puro se sale del rango de ±7,68 MHz y "da la vuelta"; se detecta y
  se recupera. La sintonía óptima está 3 MHz por debajo del canal.
- **Líneas partidas** por una pausa y **sincronismos falsos**: se rechazan.
- **PAL/NTSC** se distingue por la duración de línea: 983,04 y 976,21 muestras.
- **Descartado:** el pre-énfasis del transmisor como causa del texto borroso. El pulso de sincronismo
  sale plano.

## 5. Qué queda por mejorar

| Vía | Qué daría | Por qué no está |
|---|---|---|
| Enviar las muestras por USB | decodificar en un PC o teléfono | requiere llevar otro equipo |
| Copia por DMA (`-shadow`) | copia barata | escribe registros del chip: desactivada |

Ninguna elimina las pausas de la radio. Tampoco se ha comprobado una cámara PAL real ni el alcance.

Códigos del joystick, confirmados pulsando: abajo 205, arriba 206, izquierda 207, derecha 208.
