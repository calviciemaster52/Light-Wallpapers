# Lo primero que toca cualquier usuario: instalar, actualizar encima de la versión publicada y desinstalar. Con nombres de prueba, así que
# nunca toca una instalación de verdad. Se lanza en la nube después de probar.ps1.
param([string]$Exe = "dist\LightWallpapers.exe")
$ErrorActionPreference = 'Stop'; $env:FONDO_PRUEBA = '1'; $env:FONDO_INSTALAR = '1'; $env:FONDO_IDIOMA = 'es'
$fallos = [System.Collections.Generic.List[string]]::new()
function Comprobar([string]$que, [bool]$bien, $dato = '') { Write-Host ("{0}  {1} {2}" -f $(if ($bien) { 'bien ' } else { 'FALLO' }), $que, $dato); if (!$bien) { $fallos.Add("$que $dato"); Write-Host "::error::$que $dato" } }
function Correr([string]$que, [string[]]$con) { $p = Start-Process $que $con -PassThru; $null = $p.Handle; if (!$p.WaitForExit(60000)) { $p.Kill(); return 'sin respuesta' }; $p.ExitCode }
$dir = "$env:LOCALAPPDATA\Programs\Light Wallpapers Prueba"; $puesto = "$dir\LightWallpapers.exe"; $datos = "$env:LOCALAPPDATA\Light Wallpapers Prueba"; $ficha = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\LightWallpapersPrueba'
$menu = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\Light Wallpapers Prueba.lnk"; $mesa = Join-Path ([Environment]::GetFolderPath('Desktop')) 'Light Wallpapers Prueba.lnk'; $clic = 'HKCU:\Software\Classes\SystemFileAssociations\video\shell\LightWallpapersPrueba'
# Lo que una persona perdería si algo saliera mal: cada archivo de «fondos», por su huella, y cada ajuste. Fuera queda lo que la app rehace sola.
function Retrato([string]$de) {
  $r = @{}; foreach ($f in Get-ChildItem "$de\fondos" -File -Recurse -ErrorAction Ignore | Where-Object { $_.Name -notlike '_*' }) { $r["archivo $([IO.Path]::GetRelativePath("$de\fondos", $f.FullName))"] = (Get-FileHash -LiteralPath $f.FullName).Hash }
  $parte = ''; foreach ($l in Get-Content "$de\config.ini" -Encoding unicode -ErrorAction Ignore) { if ($l -match '^\[(.+)\]') { $parte = $Matches[1] } elseif ($l -match '^([^;=]+)=(.*)$' -and !($parte -eq 'fondo' -and $Matches[1] -in 'inicio', 'vistas', 'rotado', 'turno', 'mirado', 'nueva', 'avisada', 'aviso_inicio', 'ventana')) { $r["ajuste [$parte] $($Matches[1])"] = $Matches[2] } }; $r
}
function Conserva([string]$que, $antes, [string]$en) { $hay = Retrato $en; $mal = @($antes.Keys | Where-Object { $hay[$_] -cne $antes[$_] } | Sort-Object); Comprobar $que ($antes.Count -gt 12 -and !$mal) "($($antes.Count) cosas$(if ($mal) { '; falta o cambia: ' + ($mal -join ', ') }))" }
# Una colección como la de cualquiera: nombres, favoritos, listas, ajustes, y archivos con acentos, espacios y una carpeta dentro
function Llenar([string]$de) {
  foreach ($n in 'canción de otoño.mp4', 'mi creación.crea', 'Nieve ❄.png') { $b = [byte[]]::new(50000); [Random]::Shared.NextBytes($b); [IO.File]::WriteAllBytes("$de\fondos\$n", $b) }
  $ini = "$de\config.ini"; $t = [IO.File]::ReadAllText($ini, [Text.Encoding]::Unicode).TrimEnd() -replace '(?m)^(fps|volumen|sonido|rotar|lista)=.*\r?\n?', ''
  $t = ([regex]'\[fondo\]\r?\n').Replace($t, "[fondo]`r`nfps=24`r`nvolumen=37`r`nsonido=1`r`nrotar=45`r`nlista=Mis días`r`n", 1)
  [IO.File]::WriteAllText($ini, "$t`r`n[nombres]`r`nimagen:mi foto.png=Mi foto, la buena`r`n[favoritos]`r`nescena:aurora=1`r`nimagen:mi foto.png=1`r`n[listas]`r`nMis días=imagen:mi foto.png|escena:ondas|`r`n[vida]`r`nescena:ondas=velocidad:0.5`r`n", [Text.Encoding]::Unicode)
}
function Ajuste([string]$k) { (Get-Content "$datos\config.ini" -Encoding unicode -ErrorAction Ignore | Where-Object { $_ -like "$k=*" } | Select-Object -First 1) -replace '^[^=]*=', '' }
# Abre la ventana, espera a que pase algo (o a que se acabe el tiempo) y la cierra
function Abrir([scriptblock]$hasta, [int]$tope = 40) { $p = Start-Process $puesto '--panel' -PassThru; $null = $p.Handle; for ($i = 0; $i -lt $tope * 5 -and !$p.HasExited -and !(& $hasta); $i++) { Start-Sleep -Milliseconds 200 }; Start-Sleep 3; if (!$p.HasExited) { $p.Kill(); $null = $p.WaitForExit(10000) } }
function Version { (Get-ItemProperty $ficha -ErrorAction Ignore).DisplayVersion }
$caja = Join-Path $PSScriptRoot 'sitio_instalar'; Remove-Item $caja, $dir, $datos -Recurse -Force -ErrorAction Ignore; New-Item "$caja\viejo", "$caja\nuevo" -ItemType Directory | Out-Null; Copy-Item $Exe "$caja\nuevo\LightWallpapers.exe"
$nueva = [regex]::Match((Get-Content "$PSScriptRoot\..\src\common.h" -Raw), 'APP_VERSION\s+L"([\d.]+)"').Groups[1].Value

# 1. La versión que la gente tiene ahora mismo
try { Invoke-WebRequest 'https://github.com/calviciemaster52/Light-Wallpapers/releases/latest/download/LightWallpapers.exe' -OutFile "$caja\viejo\LightWallpapers.exe" } catch { Write-Host "::warning::No se pudo bajar la versión publicada: $_"; Copy-Item $Exe "$caja\viejo\LightWallpapers.exe" }
$c = Correr "$caja\viejo\LightWallpapers.exe" '--instalar'; $antes = Version; Comprobar 'instalar' (($c -eq 0) -and (Test-Path $puesto) -and $antes) "($c, versión $antes)"
Comprobar 'acceso directo en el menú y en el escritorio' ((Test-Path $menu) -and (Test-Path $mesa)); Comprobar 'clic derecho del Explorador' (Test-Path $clic)
$tarea = { @(Get-ScheduledTask -ErrorAction Ignore | Where-Object { $_.Actions.Execute -eq $puesto }).Count }; $lista = { [bool]((Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -ErrorAction Ignore).PSObject.Properties | Where-Object { "$($_.Value)" -like "*$puesto*" }) }; Write-Host "Arranque: tarea $(& $tarea), lista $(& $lista)"

# 2. Un fondo y un nombre, que tienen que seguir ahí
Add-Type -AssemblyName System.Drawing; $b = [Drawing.Bitmap]::new(800, 450); $g = [Drawing.Graphics]::FromImage($b); $g.Clear([Drawing.Color]::SteelBlue); $g.FillEllipse([Drawing.Brushes]::Gold, 200, 100, 200, 200); $g.Dispose(); $b.Save("$caja\mi foto.png"); $b.Dispose()
$c = Correr $puesto @('--importar', "`"$caja\mi foto.png`""); $mio = Get-ChildItem "$datos\fondos" -Filter 'mi foto*' -ErrorAction Ignore | Select-Object -First 1; Comprobar 'añadir un fondo ya instalado' (($c -eq 0) -and $mio) "($c)"
$null = Correr $puesto @('--poner', '"mi foto"'); Llenar $datos; $todo = Retrato $datos; $vigila = Start-Process $puesto '--silencio' -PassThru; $null = $vigila.Handle; Start-Sleep 4

# 3. La nueva, encima y con la otra en marcha
$c = Correr "$caja\nuevo\LightWallpapers.exe" '--instalar'; $igual = (Get-FileHash $puesto).Hash -eq (Get-FileHash $Exe).Hash; Comprobar 'actualizar encima' (($c -eq 0) -and $igual -and ((Version) -eq $nueva)) "($c, de $antes a $(Version))"
Comprobar 'la anterior se ha cerrado' ($vigila.WaitForExit(10000)); if (!$vigila.HasExited) { $vigila.Kill() }
$ini = Get-Content "$datos\config.ini" -Encoding unicode -ErrorAction Ignore; Comprobar 'conserva el fondo y los ajustes' ((Test-Path $mio.FullName) -and ($ini -match '^actual=imagen:mi foto')); Comprobar 'no deja la versión apartada' (!(Test-Path "$dir\LightWallpapers.anterior.exe"))
Conserva 'actualizar no pierde ni cambia nada' $todo $datos
# El fondo estaba en marcha: la nueva tiene que seguir sola, sin que nadie la abra
$p = $null; for ($i = 0; $i -lt 50 -and !$p; $i++) { $n = Get-CimInstance Win32_Process -Filter "Name='LightWallpapers.exe'" | Where-Object { $_.ExecutablePath -eq $puesto -and $_.CommandLine -like '*--silencio*' -and $_.ProcessId -ne $vigila.Id } | Select-Object -First 1; if ($n) { $p = Get-Process -Id $n.ProcessId -ErrorAction Ignore } else { Start-Sleep -Milliseconds 200 } }
if ($p) { $null = $p.Handle; Start-Sleep 4 }; Comprobar 'la nueva arranca sola y sigue en marcha' ($p -and !$p.HasExited)

# 4. Fuera, sin dejar rastro del programa; los fondos del usuario se quedan
$c = Correr $puesto @('--desinstalar', 'callado'); Comprobar 'desinstalar' (($c -eq 0) -and !(Test-Path $puesto) -and !(Test-Path $ficha)) "($c)"; Comprobar 'cierra lo que estaba en marcha' ($p -and $p.WaitForExit(10000)); if ($p -and !$p.HasExited) { $p.Kill() }
Comprobar 'quita accesos, clic derecho y arranque' (!(Test-Path $menu) -and !(Test-Path $mesa) -and !(Test-Path $clic) -and !(& $tarea) -and !(& $lista)); Comprobar 'quita su carpeta' (!(Test-Path $dir)); Comprobar 'los fondos del usuario siguen' (Test-Path $mio.FullName)
# 5. Otra vez, y ahora contestando que sí a borrar también los fondos
Add-Type 'using System; using System.Runtime.InteropServices; public static class Aviso { [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t); [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr w, uint m, IntPtr a, IntPtr b); }'
$c = Correr $Exe '--instalar'; Comprobar 'instalar otra vez, con los fondos de antes' (($c -eq 0) -and (Test-Path $puesto) -and (Test-Path $mio.FullName)) "($c)"
$p = Start-Process $puesto '--desinstalar' -PassThru; $null = $p.Handle; $antes = [IntPtr]::Zero; $vistos = 0
foreach ($boton in 1, 6) { for ($i = 0; $i -lt 100 -and !$p.HasExited; $i++) { $q = [Aviso]::FindWindowW('#32770', 'Light Wallpapers Prueba'); if ($q -ne [IntPtr]::Zero -and $q -ne $antes) { Start-Sleep -Milliseconds 300; $null = [Aviso]::PostMessageW($q, 0x111, [IntPtr]$boton, [IntPtr]::Zero); $antes = $q; $vistos++; break }; Start-Sleep -Milliseconds 100 } }      # Aceptar y Sí
$fin = $p.WaitForExit(60000); if (!$fin) { $p.Kill() }; Comprobar 'desinstalar borrando los fondos' ($fin -and $vistos -eq 2 -and !(Test-Path $puesto) -and !(Test-Path "$datos\fondos") -and !(Test-Path "$datos\config.ini")) "(preguntas: $vistos)"
# 6. Quien la usaba sin instalar, con sus fondos al lado del programa, y ahora la instala: todo tiene que venirse, y lo de antes quedarse donde estaba
Remove-Item $datos -Recurse -Force -ErrorAction Ignore; $suelta = "$caja\mi carpeta"; $env:FONDO_OTRAS = $suelta; New-Item "$suelta\fondos" -ItemType Directory -Force | Out-Null; Copy-Item "$caja\viejo\LightWallpapers.exe" $suelta; [IO.File]::WriteAllText("$suelta\config.ini", "[fondo]`r`n", [Text.Encoding]::Unicode)
$c = Correr "$suelta\LightWallpapers.exe" @('--importar', "`"$caja\mi foto.png`""); $null = Correr "$suelta\LightWallpapers.exe" @('--poner', '"mi foto"'); Llenar $suelta; $todo = Retrato $suelta; $v = Start-Process "$suelta\LightWallpapers.exe" '--silencio' -PassThru; $null = $v.Handle; Start-Sleep 4
$c = Correr "$caja\nuevo\LightWallpapers.exe" '--instalar'; Comprobar 'instalar con otra copia suelta en marcha' (($c -eq 0) -and (Test-Path $puesto)) "($c)"; if (!$v.WaitForExit(10000)) { $v.Kill() }
# Lo trae la ventana al abrirse. Primero con un archivo que no se deja copiar: tiene que apuntarlo y reintentar solo eso, sin volver a imponer los ajustes viejos
$atasco = "$datos\fondos\Nieve ❄.png.parcial"; New-Item $atasco -ItemType Directory -Force | Out-Null; Abrir { Ajuste 'atendidas' }; Comprobar 'apunta lo que no ha podido traer' ((Get-Content "$datos\config.ini" -Raw -Encoding unicode) -match '(?m)^\[faltan\]\r?\n1=.*Nieve'); Comprobar 'guarda la configuración que había' (Test-Path "$datos\config.antes.ini")
Remove-Item $atasco; $t = [IO.File]::ReadAllText("$datos\config.ini", [Text.Encoding]::Unicode) -replace '(?m)^volumen=.*$', "volumen=80`r"; [IO.File]::WriteAllText("$datos\config.ini", $t, [Text.Encoding]::Unicode); Abrir { Test-Path "$datos\fondos\Nieve ❄.png" }; Comprobar 'al reintentar trae lo que faltaba' (Test-Path "$datos\fondos\Nieve ❄.png"); Comprobar 'al reintentar no cambia los ajustes de ahora' ((Ajuste 'volumen') -eq '80') "($(Ajuste 'volumen'))"
$t = [IO.File]::ReadAllText("$datos\config.ini", [Text.Encoding]::Unicode) -replace '(?m)^volumen=.*$', "volumen=37`r"; [IO.File]::WriteAllText("$datos\config.ini", $t, [Text.Encoding]::Unicode)
Conserva 'al instalar se trae lo de la copia suelta' $todo $datos; Conserva 'y no toca la copia suelta' $todo $suelta
Remove-Item "$datos\fondos\canción de otoño.mp4"; Abrir { $false } 8; Comprobar 'lo que se borra después no vuelve' (!(Test-Path "$datos\fondos\canción de otoño.mp4")); Copy-Item "$suelta\fondos\canción de otoño.mp4" "$datos\fondos"
$null = Correr $puesto '--salir'; Start-Sleep 2; $c = Correr $puesto @('--desinstalar', 'callado'); Comprobar 'desinstalar la segunda' ($c -eq 0) "($c)"; foreach ($k in 'actual', 'posicion') { $todo.Remove("ajuste [fondo] $k") }      # al desinstalar vuelve a propósito el fondo de Windows
Conserva 'desinstalar deja los fondos y los ajustes' $todo $datos
if (Test-Path "$datos\registro.txt") { Write-Host '--- registro'; Get-Content "$datos\registro.txt" -Encoding utf8 | Select-Object -Last 25 }
Remove-Item $caja, $datos -Recurse -Force -ErrorAction Ignore
if ($fallos.Count) { Write-Host "`n$($fallos.Count) fallos:`n$($fallos -join "`n")"; exit 1 }; Write-Host "`nInstalar, actualizar y desinstalar: todo bien."
