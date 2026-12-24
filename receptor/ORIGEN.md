# Origen y licencias

Este receptor parte de [neonlightzz/goggles-v2-analog-sdr](https://github.com/neonlightzz/goggles-v2-analog-sdr)
(licencia MIT, commit `3a4ce24b28fd388e6131423c9fe9df57ce64d29a`). El aviso original está en `LICENSE`.
El mérito de encontrar el anillo I/Q y el comando de radio es de ese proyecto; su documentación
técnica (`docs/FINDINGS.md`, `LIMITATIONS.md`) sigue siendo la referencia de fondo.

Añadido aquí:
- salida NV12 (`nv12.h`) y elección de antena por bloque;
- interfaz con menú (`ui.h`), cambio HD/analógico con el botón (`dual.sh`);
- 47 canales (R, A, B, E, F, L), búsqueda de canal, sintonía, antena y norma PAL/NTSC automáticas;
- respuesta "Rápida": cada línea va a la pantalla al decodificarse;
- correcciones de imagen, explicadas en `docs/HALLAZGOS.md`;
- módulo de kernel opcional de solo lectura (`modulo/`), escrito desde cero para la interfaz
  `/dev/sdrring` que el receptor original ya admitía;
- la opción `-shadow` original está desactivada porque escribe registros del chip.

`ui_font.h` contiene letras dibujadas a partir de DejaVu Sans (Bitstream Vera,
Copyright (c) 2003 Bitstream, Inc.; cambios de DejaVu en dominio público):
https://dejavu-fonts.github.io/License.html
