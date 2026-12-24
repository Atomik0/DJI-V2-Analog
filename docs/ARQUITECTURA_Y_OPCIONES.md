# DJI FPV Goggles V2: arquitectura, límites y opciones de ampliación

Revisión basada en especificaciones oficiales, reseñas y documentación pública de la comunidad
(diciembre 2026), corregida con mediciones propias. Las fuentes están al final. Lo demostrado en el
equipo está en [HALLAZGOS.md](HALLAZGOS.md).

## 1. Arquitectura del hardware

```
 Antenas 2.4 / 5.8 GHz (multibanda)
        │
        ▼
 ┌──────────────────────────────────────────────────────────┐
 │  DJI P1 ("Pigeon") — un solo chip                         │
 │                                                           │
 │  Núcleo A7 #1: Linux (kernel Android, sin interfaz        │
 │                Android) → interfaz, OSD, grabación, USB   │
 │  Núcleo A7 #2: "SDR" (RTOS de radio) + DSPs Ceva          │
 │                → modulación/demodulación OFDM del enlace  │
 │  Bloques fijos: codificador/decodificador de vídeo,       │
 │                 TrustZone + CryptoCell                    │
 │  Ambos núcleos comparten memoria (canales "dmi" en /dev)  │
 └──────────────────────────────────────────────────────────┘
        │ vídeo decodificado          ▲ vídeo analógico (CVBS)
        ▼                             │
  2 pantallas LCD 2"          Jack AV-in 3.5 mm ◄── receptor externo
  1440×810, hasta 144 Hz
```

Puntos clave:
- **No hay un "chip de radio" separado.** El P1 es a la vez procesador principal y banda base. La
  parte de radio corre en el segundo núcleo y sus DSP. Deriva del Leadcore LC1860 que DJI usaba antes.
  (Esto corrige el plan inicial del proyecto, que hablaba de un coprocesador Artosyn aparte.)
- **El sistema** es Linux con kernel y userland base de Android, pero sin la parte gráfica de
  Android. La interfaz y la superposición (OSD) se dibujan con DirectFB.
- **El vídeo digital** llega ya decodificado desde la banda base. El AV-in tiene su propio camino,
  gestionado por un servicio de DJI.
- **El ancho de canal del P1 llega hasta 40 MHz.** Sus sucesores (S1/S2, en O3/O4) amplían ese
  ancho y la resolución.

## 2. Especificaciones relevantes

| Aspecto | V2 | Nota |
|---|---|---|
| Pantallas | 2 × LCD 2", 1440×810, hasta 144 Hz | V1: 120 Hz |
| Modos de vídeo | 810p/120 fps (baja latencia) · 810p/60 fps (calidad) | |
| Latencia | < 28 ms en 810p/120 · < 40 ms en 810p/60 | según DJI |
| Bandas | 2.400–2.4835 GHz y 5.725–5.850 GHz | V1: solo 5.8 GHz |
| Entrada AV | Jack 3.5 mm (vídeo compuesto) | para receptor analógico externo |
| USB-C | datos, salida de vídeo a móvil, carga | **sin salida HDMI** |
| Grabación | microSD | |
| Alimentación | Batería externa 2S 1800 mAh incluida | **las fuentes no coinciden en el máximo:** fichas de tienda 7.4–17.6 V, Oscar Liang hasta 25.2 V (6S). Usa el valor del manual de tu unidad; en caso de duda, no pases de 4S |
| Antenas | multibanda, conectores distintos a V1 | con antenas V1 pierdes alcance en 2.4 GHz |

## 3. Límites conocidos (y por qué)

1. **Sin recepción analógica de serie, pero posible por software.** La radio del P1 está hecha para el
   enlace digital de DJI, con pausas de 3–4 ms cada ~20 ms. El [receptor](../receptor/) de este
   repositorio recibe analógico con ella, con las limitaciones que eso impone.
2. **La banda oficial no limita la recepción.** DJI declara 5.725–5.850 GHz, pero en recepción la radio
   sintoniza 5.270–5.924 GHz: 47 de los 48 canales analógicos habituales.
3. **Techo de 810p.** El P1 y las pantallas limitan a 810p incluso con O3 (no hay 1080p ni 4:3 con V2).
4. **Sin HDMI.** Para mostrar el vídeo a otras personas solo está la salida USB-C al móvil.
5. **Sin compatibilidad con O4 ni Avata 2.** Necesitan Goggles 3, Goggles N3 o Goggles 2/Integra.
6. **Dos firmwares separados**, uno para el modo DJI FPV y otro para el modo DIY. Actualizar uno
   puede afectar al otro.

## 4. Compatibilidad digital

| Sistema / dron | ¿Funciona con V2? | Condiciones |
|---|---|---|
| DJI FPV Air Unit, Caddx Vista (y Polar/Nebula Pro Vista), RunCam Link | Sí | modo DIY |
| DJI FPV (dron) | Sí | modo DJI FPV |
| DJI Avata (1) | Sí | firmware actualizado |
| DJI O3 Air Unit | Sí | máx. 810p, sin 4:3; requiere actualizar el firmware del modo DJI FPV (ver aviso en 6) |
| DJI O4 Air Unit, Avata 2 | **No** | |
| Walksnail, HDZero | **No** | protocolos distintos; solo vía receptor externo con salida analógica, si existe |

## 5. Ampliar el equipo con módulos externos (vía documentada)

### Analógico 5.8 GHz: adaptador de bahía + módulo receptor
Es la opción recomendada para volar en analógico con las V2. Un adaptador sujeta un **módulo receptor
estándar de bahía tipo Fatshark** y lleva su vídeo al **AV-in**:

- **BDI Digidapter V2** (frontal): con interruptor, admite hasta 6S, buen cableado. Es el más
  recomendado en las reseñas.
- **Adaptador URUAV** (lateral) y adaptadores genéricos "RX PORT 2.0": más baratos y de acabado
  variable.
- **Módulos** que encajan: los de bahía estándar (receptores con diversity, p. ej. de las familias
  RapidFIRE, TBS Fusion o SteadyView). Comprueba con el fabricante del adaptador que tu módulo
  encaja antes de comprar.

Contras: más latencia que unas gafas analógicas nativas, más consumo de batería, más peso delante
y la imagen limitada a la calidad de vídeo compuesto.

### Otros usos sin modificar nada
- **Pantalla para simulador o cámara:** cualquier fuente de vídeo compuesto por el AV-in.
- **Ver en el móvil:** salida por USB-C con la app de DJI.
- **Antenas:** mejores antenas multibanda con los conectores de la V2 mejoran el alcance. Si son
  solo de 5.8 GHz, se pierde la banda de 2.4 GHz.

### Mods de software documentados (requieren root; riesgo moderado)
- **WTFOS** (fpv.wtf): root por USB desde el navegador y gestor de paquetes. El paquete más útil es
  **msp-osd**, que muestra el OSD completo de Betaflight, INAV o ArduPilot. Instala y desinstala sin
  tocar el firmware de radio. Aun así es una modificación no oficial.

## 6. Recomendaciones de seguridad

1. **Antes de actualizar, mira qué firmware instala cada modo.** En las V2, la versión
   **01.00.06.07 del modo DIY bloquea el root** de WTFOS. Las fuentes dicen que no se puede volver
   atrás; en la unidad de estas pruebas, que mostraba 01.07.00.00, sí se pudo volver a 01.00.0606 con
   *butter*. No está garantizado en otras.
2. **Si quieres O3 y conservar el root:** aplica el root primero. Después actualiza solo el modo
   DJI FPV (a la versión que pida el O3) y deja el modo DIY como está.
3. **Recuperación:** DJI Assistant 2 (serie FPV) permite reinstalar el firmware oficial.
4. **Alimentación:** respeta el voltaje del manual de tu unidad. Un adaptador analógico con su
   propio regulador (como el Digidapter V2) no cambia lo que admiten las gafas.

## 7. Conclusión

| Objetivo | Viable | Cómo |
|---|---|---|
| Volar en analógico 5.8 GHz | Sí | adaptador + módulo receptor por AV-in |
| Analógico con la radio interna | Sí, con límites | [receptor](../receptor/): banco y espectador, no para pilotar |
| Volar O3 | Sí, a 810p | firmware del modo DJI FPV |
| Volar O4 / Avata 2 | No | otras gafas |
| OSD completo en DJI | Sí | WTFOS + msp-osd |
| Salida HDMI | No | solo móvil por USB-C |

## Fuentes
- Oscar Liang, reseña FPV Goggles V2: https://oscarliang.com/dji-fpv-goggles-v2/
- Oscar Liang, reseña Digidapter: https://oscarliang.com/digidapter-adapter/
- Oscar Liang, hack analógico Goggles 3: https://oscarliang.com/dji-goggles-3-visor-analog-hack/
- Wiki de WTFOS (arquitectura P1, DirectFB, AV-in): https://github.com/fpv-wtf/wtfos/wiki/
- Mads Tech Wiki, chip P1: https://fpvwiki.co.uk/dji-ocusync-p1-soc
- Mads Tech Wiki, DJI/Leadcore/Artosyn: https://fpvwiki.co.uk/the-digital-fpv-revolution-dji-artosyn-leadcore
- Aviso firmware 01.00.06.07: https://intofpv.com/t-important-dji-fpv-goggles-v2-v01-00-06-07-firmware-update-warning
- Ficha técnica (B&H): https://www.bhphotovideo.com/c/product/1612560-REG/dji_cp_fp_00000051_01_fpv_goggles_v2.html
- Matriz de compatibilidad Mads Tech: https://www.flyingtech.co.uk/wp-content/uploads/2025/03/Mads-Tech-DJI-Compatibility-Chart-V6.1.pdf
- DroneDJ, Avata con O3: https://dronedj.com/2022/11/22/dji-avata-o3-air-unit/
- BDI Digidapter V2 (RaceDayQuads): https://www.racedayquads.com/products/bdi-digidapter-analog-module-adapter-for-dji-digital-fpv-goggles
