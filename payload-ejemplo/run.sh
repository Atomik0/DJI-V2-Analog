#!/bin/sh
# Payload de ejemplo: solo lee información y termina. Sirve para probar la cadena de despliegue.
echo "Hola desde la RAM de las gafas: $(pwd)"
uname -a
cat /proc/meminfo | head -n 3
echo "Procesos de DJI en ejecución:"
ps 2>/dev/null | grep -i dji || true
