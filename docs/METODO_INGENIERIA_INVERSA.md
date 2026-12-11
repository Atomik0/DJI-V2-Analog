# Método de ingeniería inversa para la ruta I/Q en las Goggles V2

Objetivo: decidir, **con datos del propio dispositivo**, si se puede recibir vídeo analógico 5.8 GHz
sin adaptador, reutilizando la radio interna. Este documento es el plan; se ejecuta cuando tengas
las gafas rooteadas delante.

> Legítimo porque es tu propio equipo y el fin es interoperabilidad (ver una señal de vídeo).
> No intentamos romper el cifrado (TrustZone/CryptoCell) ni distribuir firmware de DJI.

## La única pregunta que importa

El P1 tiene dos núcleos con memoria compartida: Linux (donde corremos código) y la radio "SDR".
Entre ellos hay canales `dmi` (módulo `pigeon_modem`) y buffers por `/dev/mem`.

**¿Por esos canales viajan muestras I/Q crudas, o solo vídeo ya decodificado/comprimido?**

- Viajan muestras crudas → el proyecto es viable; `dsp/fm_cvbs` hace el resto.
- Solo vídeo decodificado → no hay solución por software; la vía real es el AV-in.

Todo lo demás (desensamblar, escribir drivers) solo tiene sentido si la respuesta es "sí".

## Fases, de la menos a la más invasiva

Cada fase es más arriesgada que la anterior. Paramos en cuanto una fase diga "no".

### Fase A — Recon pasivo (riesgo nulo; solo lectura)
`scripts/02_recon.sh` en las gafas, luego `scripts/05_analyze_recon.sh` en el PC.
Responde: ¿qué nodos de radio existen, quién los abre, hay carga de firmware al arranque?
- Veredicto POCO PROBABLE → se acabó. Documentamos y paramos.
- Veredicto PLAUSIBLE/INCIERTO → Fase B.

### Fase B — Observación del tráfico del nodo (riesgo bajo; lectura en RAM)
Identificado el nodo (p. ej. `/dev/dmiX`), se leen unos MB **a un archivo en tmpfs** y se miden:
- **Tasa de bytes.** I/Q a ~20 Msps = cientos de Mbit/s. Vídeo comprimido = decenas. La tasa sola
  casi zanja la cuestión.
- **Entropía / histograma.** Muestras I/Q crudas tienen aspecto gaussiano; un flujo H.264/H.265
  tiene cabeceras NAL reconocibles.
- Se hace con un payload de solo lectura pasado por `03_deploy.sh` (lo revisa `safety_lint.sh`).
- Datos con pinta de muestras → Fase C. Con pinta de vídeo comprimido → se acabó.

### Fase C — Análisis estático dirigido (riesgo nulo para el equipo)
Solo aquí tiene sentido abrir binarios, y **los que ya están en tu sistema de ficheros** (los
módulos del kernel y librerías que el recon señaló: `pigeon_modem`, el servicio de vídeo), no una
descarga. Con Ghidra, en el PC:
- Localizar la rutina que configura el ancho de banda del canal y el DMA desde el ADC.
- Buscar un modo de diagnóstico que vuelque muestras al bus (como el que existía en otros chips).
- Esto dice *cómo* pedir muestras, no *si* se puede: eso ya lo decidió la Fase B.

### Fase D — Prototipo de captura (riesgo medio; todo en RAM, reversible)
Solo si B y C fueron favorables. Un daemon en C que configure el modo encontrado y copie I/Q del
buffer compartido a nuestro pipeline. Se despliega en RAM; si algo cuelga, se reinicia y listo.
Aquí es donde `--allow-devmem` del linter se usa a conciencia.

## Árbol de decisión

```
Fase A recon
   │
   ├─ POCO PROBABLE ───────────────► PARAR. Usar AV-in + módulo. (documentar)
   │
   └─ PLAUSIBLE / INCIERTO
          │
          ▼
      Fase B medir tasa y forma del nodo
          │
          ├─ parece vídeo comprimido ─► PARAR. No hay ruta I/Q.
          │
          └─ parece muestras crudas
                 │
                 ▼
             Fase C Ghidra sobre módulos locales → ¿hay modo de volcado I/Q?
                 │
                 ├─ no ──────────────► PARAR. El ADC no sale al bus (límite de silicio).
                 │
                 └─ sí
                        │
                        ▼
                   Fase D daemon de captura en RAM → fm_cvbs → pantalla
```

## Expectativa honesta

En las Goggles 3 (otro chip) esto se logró en 2026. En las V2 **no hay precedente público**, y hay
una pega extra: su banda de 5.8 GHz solo cubre 5.725–5.850 GHz, así que aunque la ruta I/Q existiera,
muchos canales analógicos quedarían fuera. Lo más probable es que paremos en la Fase A o B. Aun así,
el recon es barato y reversible, y nos da una respuesta de verdad en vez de una suposición.

## Qué necesito de ti para el veredicto

1. Rootear con WTFOS (revisando antes el firmware, ver aviso en `docs/ARQUITECTURA_Y_OPCIONES.md`).
2. `scripts/00_preflight.sh && scripts/01_backup.sh && scripts/02_recon.sh`
3. Pásame la carpeta `recon/<fecha>/`. Corro `05_analyze_recon.sh`, lo reviso a mano y te doy el
   veredicto con los datos concretos.
