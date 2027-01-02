# Lo que se abre en un proceso aparte: un GIF animado, un vídeo con el bucle suavizado y archivos dañados a propósito. Ninguno puede colgar ni cerrar el programa.
param([string]$Exe = "dist\LightWallpapers.exe")
$ErrorActionPreference = 'Stop'; $reloj = [Diagnostics.Stopwatch]::StartNew(); $env:FONDO_PRUEBA = '1'; $env:FONDO_IDIOMA = 'es'; $env:FONDO_PANTALLAS = '0,0,1280,720,60'
if (!(Test-Path "$env:windir\System32\mfplat.dll")) { Write-Host '::notice::Este Windows no trae Media Foundation: no se prueba.'; exit 0 }
$fallos = [System.Collections.Generic.List[string]]::new(); $caja = Join-Path $PSScriptRoot 'sitio_convertir'; Remove-Item $caja -Recurse -Force -ErrorAction Ignore; $Exe = (Resolve-Path $Exe).Path
function Comprobar([string]$que, [bool]$bien, $dato = '') { Write-Host ("{0}  {1} {2}" -f $(if ($bien) { 'bien ' } else { 'FALLO' }), $que, $dato); if (!$bien) { $fallos.Add("$que $dato"); Write-Host "::error::$que $dato" } }
function Sitio([string]$nombre, [string]$ini) { $d = "$caja\$nombre"; New-Item "$d\fondos" -ItemType Directory -Force | Out-Null; Copy-Item $Exe "$d\LightWallpapers.exe"; [IO.File]::WriteAllText("$d\config.ini", "[fondo]`r`n" + ($ini -replace ';', "`r`n") + "`r`n", [Text.Encoding]::Unicode); $d }
function Lanzar([string]$d, [string[]]$con) { $p = Start-Process "$d\LightWallpapers.exe" $con -PassThru; $null = $p.Handle; $p }
function Acabar($p, [int]$segundos = 60) { if (!$p.WaitForExit($segundos * 1000)) { $p.Kill(); return 'sin respuesta' }; $p.ExitCode }
function Registro([string]$d) { if (Test-Path "$d\registro.txt") { Get-Content "$d\registro.txt" -Encoding utf8 | Select-Object -Last 6 | ForEach-Object { Write-Host "    $_" } } }

# Un GIF de diez cuadros y un vídeo corto hecho por el propio programa, a la vez
Add-Type -AssemblyName PresentationCore, WindowsBase; $gif = [Windows.Media.Imaging.GifBitmapEncoder]::new(); $azar = [Random]::new(5)
foreach ($k in 0..9) { $px = [byte[]]::new(320 * 180 * 3); for ($y = 0; $y -lt 180; $y++) { for ($x = 0; $x -lt 320; $x++) { $i = ($y * 320 + $x) * 3; $px[$i] = [byte]($x * 200 / 320); $px[$i + 1] = [byte](($y + $k * 18) % 180); $px[$i + 2] = [byte](60 + $k * 15) } }; $gif.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create([Windows.Media.Imaging.BitmapSource]::Create(320, 180, 96, 96, [Windows.Media.PixelFormats]::Bgr24, $null, $px, 960))) }
$uno = Sitio 'gif' 'actual=escena:ondas'; $f = [IO.File]::Create("$uno\baile.gif"); $gif.Save($f); $f.Dispose(); $a = Lanzar $uno @('--importar', "`"$uno\baile.gif`"")
$dos = Sitio 'bucle' 'actual=video:peli;bucle=1'; $b = Lanzar $dos @('--video', 'escena:ondas', "`"$dos\peli.mp4`"", '4', '640', '360', '30')
$c = Acabar $a; $mp4 = Get-Item "$uno\fondos\baile.mp4" -ErrorAction Ignore; Comprobar 'un GIF animado se convierte en vídeo' (($c -eq 0) -and $mp4.Length -gt 3000) "($c, $($mp4.Length) bytes)"; if ($c -ne 0) { Registro $uno }
$c = Acabar $b 90; $peli = Get-Item "$dos\peli.mp4" -ErrorAction Ignore; Comprobar 'el vídeo de prueba' (($c -eq 0) -and $peli.Length -gt 5000) "($c, $($peli.Length) bytes)"

# El mismo vídeo, roto de seis maneras: cada uno en su proceso, todos a la vez
$rotos = @(); if ($peli) {
  $bien = [IO.File]::ReadAllBytes($peli.FullName); $sucio = Sitio 'rotos' 'actual=escena:ondas'
  foreach ($k in 0..5) { $d = [byte[]]$bien.Clone(); if ($k -lt 2) { $d = $d[0..([int]($d.Length * (.3 + .4 * $k)))] } else { for ($n = 0; $n -lt 30 * $k; $n++) { $d[$azar.Next(16, $d.Length)] = [byte]$azar.Next(256) } }; [IO.File]::WriteAllBytes("$sucio\roto$k.mp4", $d); $rotos += @{ k = $k; p = (Lanzar $sucio @('--importar', "`"$sucio\roto$k.mp4`"")) } }
  $c = Acabar (Lanzar $dos @('--importar', "`"$dos\peli.mp4`"")); Comprobar 'añadir el vídeo' ($c -eq 0) "($c)"; $c = Acabar (Lanzar $dos @('--optimizar')) 90; $listo = Get-Item "$dos\fondos\peli.ligero.mp4" -ErrorAction Ignore
  Comprobar 'suavizar el bucle lo convierte' (($c -eq 0) -and $listo.Length -gt 5000) "($c, $($listo.Length) bytes)"; if (!$listo) { Registro $dos }
  $c = Acabar (Lanzar $dos @('--captura', 'video:peli', "`"$caja\peli.jpg`"", '0', '640', '360')); Comprobar 'el resultado se ve' ((($c -eq 0) -or ($c -ge 10 -and $c -lt 90)) -and (Get-Item "$caja\peli.jpg" -ErrorAction Ignore).Length -gt 3000) "($c)"
  $malos = @($rotos | ForEach-Object { $c = Acabar $_.p 80; if ($c -notin 0, 1) { "roto$($_.k): $c" } }); Comprobar 'seis vídeos dañados' (!$malos.Count) ($malos -join ', ')
}
# Lo que se sube a la galería: un vídeo con sonido, preparado como para compartirlo y revisado con las mismas reglas que el servidor. Quedan en pruebas\salida para pasárselos a él.
if ($listo) {
  $onda = [byte[]]::new(44 + 48000 * 4 * 2); $w = [IO.BinaryWriter]::new([IO.MemoryStream]::new($onda)); $w.Write([char[]]'RIFF'); $w.Write([int]($onda.Length - 8)); $w.Write([char[]]'WAVEfmt '); $w.Write(16); $w.Write([int16]1); $w.Write([int16]2); $w.Write(48000); $w.Write(192000); $w.Write([int16]4); $w.Write([int16]16); $w.Write([char[]]'data'); $w.Write([int]($onda.Length - 44))
  for ($n = 0; $n -lt 96000; $n++) { $v = [int16](32000 * [Math]::Sin($n * .0576)); $w.Write($v); $w.Write($v) }; $w.Dispose(); [IO.File]::WriteAllBytes("$dos\tono.wav", $onda)
  $c = Acabar (Lanzar $dos @('--aparte', 'sonido', "`"$dos\tono.wav`"", "`"$dos\fondos\peli.m4a`"", '0,30,0,0,0,0')); Comprobar 'el sonido de prueba' (($c -eq 0) -and (Get-Item "$dos\fondos\peli.m4a" -ErrorAction Ignore).Length -gt 3000) "($c)"
  # A la vez, uno que parpadea en blanco y negro: ese no se puede compartir.
  $malo = [Windows.Media.Imaging.GifBitmapEncoder]::new(); foreach ($k in 0..19) { [byte[]]$px = if ($k % 2) { , [byte]255 * 172800 } else { [byte[]]::new(172800) }; $malo.Frames.Add([Windows.Media.Imaging.BitmapFrame]::Create([Windows.Media.Imaging.BitmapSource]::Create(320, 180, 96, 96, [Windows.Media.PixelFormats]::Bgr24, $null, $px, 960))) }; $f = [IO.File]::Create("$uno\flash.gif"); $malo.Save($f); $f.Dispose()
  $c = Acabar (Lanzar $uno @('--importar', "`"$uno\flash.gif`"")); Comprobar 'el vídeo que parpadea' ($c -eq 0) "($c)"; $null = Acabar (Lanzar $uno @('--captura', 'video:flash', "`"$uno\fondos\flash.jpg`"", '0', '640', '360')); $null = Acabar (Lanzar $dos @('--captura', 'video:peli', "`"$dos\fondos\peli.jpg`"", '0', '640', '360'))
  $a = Lanzar $uno @('--limpia', 'video:flash', "`"$uno\copia`""); $b = Lanzar $dos @('--limpia', 'video:peli', "`"$dos\copia`""); $c = Acabar $a; Comprobar 'con destellos no se comparte' ($c -eq 3) "($c)"; if ($c -ne 3) { Registro $uno }
  $c = Acabar $b; $m = Get-Item "$dos\copia.mp4", "$dos\copia.m4a" -ErrorAction Ignore; Comprobar 'la copia para la galería pasa la revisión' (($c -eq 0) -and $m.Count -eq 2) "($c, $($m.Count) archivos)"; if ($c -ne 0) { Registro $dos }
  New-Item "$PSScriptRoot\salida" -ItemType Directory -Force | Out-Null; foreach ($k in 'mp4', 'm4a', 'mini.jpg') { Copy-Item "$dos\copia.$k" "$PSScriptRoot\salida\exportado.$k" -ErrorAction Ignore }
}
# Quien lo lance a mano no consigue nada raro
$c = Acabar (Lanzar $uno @('--aparte', 'video', 'C:\no\existe.mp4', "`"$uno\x.mp4`"", '0,30,640,360,0,0')); Comprobar 'un archivo que no existe' ($c -eq 1) "($c)"; $c = Acabar (Lanzar $uno @('--aparte', 'otra', 'a', 'b', 'nada')); Comprobar 'una orden sin sentido' ($c -eq 1) "($c)"
Start-Sleep -Milliseconds 300; Comprobar 'no queda ningún proceso suelto' (!(Get-Process LightWallpapers -ErrorAction Ignore | Where-Object { $_.Path -like "$caja\*" })); Remove-Item $caja -Recurse -Force -ErrorAction Ignore; Write-Host "`nHa tardado $([int]$reloj.Elapsed.TotalSeconds) s."
if ($fallos.Count) { Write-Host "$($fallos.Count) fallos:`n$($fallos -join "`n")"; exit 1 }; Write-Host 'Convertir: todo bien.'
