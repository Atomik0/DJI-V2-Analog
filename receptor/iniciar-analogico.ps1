# Carga el modo dual HD/analogico en la RAM de las gafas. No guarda nada: se borra al apagarlas.
# Uso: powershell -ExecutionPolicy Bypass -File iniciar-analogico.ps1 [-Adb ruta\adb.exe] [-Modulo]
# -Modulo carga ademas el modulo de kernel opcional (ver modulo\README.md). Tampoco guarda nada.
param([string]$Adb = '', [switch]$Modulo)
if (-not $Adb) {
    $c = Get-Command adb -ErrorAction SilentlyContinue
    $Adb = if ($c) { $c.Source } else { "$env:USERPROFILE\dji-tools\adb\platform-tools\adb.exe" }
}
if (-not (Test-Path $Adb)) { Write-Host 'No encuentro adb. Indicalo con -Adb ruta\adb.exe'; exit 1 }
if (-not (Test-Path "$PSScriptRoot\sdr_analog_live")) { Write-Host 'Falta compilar el receptor: ejecuta build.sh'; exit 1 }
if ((& $Adb get-state) -ne 'device') { Write-Host 'No veo las gafas. Enciendelas, conecta el USB y cierra Chrome si tiene abierta fpv.wtf.'; exit 1 }
if (& $Adb shell '[ -f /tmp/dual.sh ] && echo si') { & $Adb shell '/tmp/dual.sh stop' }
foreach ($f in 'sdr_analog_live', 'run_analog.sh', 'dual.sh') {
    & $Adb push "$PSScriptRoot\$f" "/tmp/$f" | Out-Null
    if ($LASTEXITCODE -ne 0) { Write-Host "No se pudo copiar $f"; exit 1 }
}
if ($Modulo) {
    if (-not (Test-Path "$PSScriptRoot\modulo\sdrring.ko")) { Write-Host 'Falta compilar el modulo: ejecuta modulo/compilar.sh'; exit 1 }
    foreach ($f in 'sdrring.ko', 'modulo.sh') {
        & $Adb push "$PSScriptRoot\modulo\$f" "/tmp/$f" | Out-Null
        if ($LASTEXITCODE -ne 0) { Write-Host "No se pudo copiar $f"; exit 1 }
    }
    Write-Host ('Modulo: ' + (& $Adb shell 'chmod 755 /tmp/modulo.sh; /tmp/modulo.sh cargar'))
}
& $Adb shell 'chmod 755 /tmp/sdr_analog_live /tmp/run_analog.sh /tmp/dual.sh; /tmp/dual.sh start'
Write-Host 'Listo. Ya puedes desconectar el USB.'
Write-Host 'Manten pulsado ATRAS 3 segundos para pasar a analogico. ATRAS dos veces para volver a HD.'
