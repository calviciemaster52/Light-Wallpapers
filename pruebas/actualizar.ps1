# Ponerse al día de verdad: un servidor en este PC publica una «9.9», el programa la ve, se pulsa «Actualizar» y se mira que quede puesta. Antes, con una descarga
# cambiada por el camino, que tiene que rechazar. En una carpeta aparte y con nombres de prueba.
param([string]$Exe = "dist\LightWallpapers.exe")
$ErrorActionPreference = 'Stop'; . "$PSScriptRoot\comun.ps1"
$caja = Join-Path $PSScriptRoot 'sitio_actualizar'; Remove-Item $caja -Recurse -Force -ErrorAction Ignore; New-Item "$caja\web", "$caja\app\fondos" -ItemType Directory -Force | Out-Null
$puesto = "$caja\app\LightWallpapers.exe"; Copy-Item $Exe $puesto; [IO.File]::WriteAllText("$caja\app\config.ini", "[fondo]`r`nactual=escena:ondas`r`nfps=24`r`naviso_inicio=1`r`naviso_traer=1`r`n", [Text.Encoding]::Unicode)

# La «9.9»: este mismo programa con otro número en su ficha (VS_FIXEDFILEINFO)
$b = [IO.File]::ReadAllBytes((Resolve-Path $Exe)); $t = [Text.Encoding]::Latin1.GetString($b); $at = $t.IndexOf([Text.Encoding]::Latin1.GetString([byte[]](0xBD, 4, 0xEF, 0xFE, 0, 0, 1, 0))); if ($at -lt 0) { throw 'sin ficha de versión' }
[BitConverter]::GetBytes([uint32]((9 -shl 16) -bor 9)).CopyTo($b, $at + 8); $nuevo = "$caja\web\LightWallpapers.exe"; [IO.File]::WriteAllBytes($nuevo, $b)
function Publicar([string]$huella) { [IO.File]::WriteAllText("$caja\web\version.json", "{`"tag_name`": `"v9.9`", `"assets`": [{`"name`": `"LightWallpapers.exe`", `"size`": $((Get-Item $nuevo).Length), `"digest`": `"sha256:$huella`"}], `"body`": `"Notas\n\n\u003c!-- lw-firma:$('ab' * 64) --\u003e`"}") }
$oido = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0); $oido.Start(); $puerto = $oido.LocalEndpoint.Port; $oido.Stop()
$web = Start-Process python @('-m', 'http.server', $puerto, '--bind', '127.0.0.1', '--directory', "`"$caja\web`"") -PassThru -WindowStyle Hidden
$env:FONDO_PANTALLAS = '0,0,640,360,60'; $env:FONDO_GALERIA = "http://127.0.0.1:$puerto"
$ini = { Get-Content "$caja\app\config.ini" -Encoding unicode -Raw }; $version = { $i = [Diagnostics.FileVersionInfo]::GetVersionInfo($puesto); "$($i.FileMajorPart).$($i.FileMinorPart)" }; $antes = & $version
try {
  $null = Esperar { try { $null = Invoke-WebRequest $env:FONDO_GALERIA; $true } catch { $false } }
  Publicar ('0' * 64); $p = Start-Process $puesto '--mirar' -PassThru; $null = $p.Handle; $null = $p.WaitForExit(20000); Comprobar 've la versión nueva' (($p.ExitCode -eq 0) -and ((& $ini) -match '(?m)^nueva=9\.9')) "($($p.ExitCode))"
  $v = Abrir "$caja\app" '--panel'; Comprobar 'la ofrece en la portada' (Pulsar $v.w 'Actualizar' 10); Comprobar 'rechaza una descarga cambiada' ((Esperar { (Test-Path "$caja\app\registro.txt") -and ((Get-Content "$caja\app\registro.txt" -Raw) -match 'no se ha podido poner la 9\.9 \(motivo 5\)') } 15) -and ((& $version) -eq $antes)) "($(& $version))"
  # Una que llega entera pero no arranca en este PC: su primera instrucción es salir con un error. Tiene que volver la de antes, con el fondo puesto.
  $buena = [IO.File]::ReadAllBytes($nuevo); $rota = $buena.Clone(); $pe = [BitConverter]::ToInt32($rota, 60); $rva = [BitConverter]::ToUInt32($rota, $pe + 40); $sec = $pe + 24 + [BitConverter]::ToUInt16($rota, $pe + 20)
  for ($k = 0; $k -lt [BitConverter]::ToUInt16($rota, $pe + 6); $k++) { $o = $sec + 40 * $k; $va = [BitConverter]::ToUInt32($rota, $o + 12); if ($rva -ge $va -and $rva -lt $va + [BitConverter]::ToUInt32($rota, $o + 16)) { ([byte[]](0xB8, 9, 0, 0, 0, 0xC3)).CopyTo($rota, [int]($rva - $va + [BitConverter]::ToUInt32($rota, $o + 20))) } }
  [IO.File]::WriteAllBytes($nuevo, $rota); Publicar (Get-FileHash $nuevo).Hash.ToLower(); Comprobar 'reintentar' (Pulsar $v.w 'Reintentar' 10); Comprobar 'si la nueva no arranca, vuelve la de antes' ((Esperar { (& $ini) -match '(?m)^fallida=9\.9' } 40) -and ((& $version) -eq $antes)) "($(& $version))"
  Comprobar 'y el fondo sigue en marcha' (Esperar { [Mano]::FindWindowW('LightWallpapersHostPrueba', [NullString]::Value) -ne [IntPtr]::Zero } 15); [IO.File]::WriteAllBytes($nuevo, $buena)
  Publicar (Get-FileHash $nuevo).Hash.ToLower(); Comprobar 'la ventana se cierra' (Cerrar $v); $v = Abrir "$caja\app" '--panel'
  $reloj = [Diagnostics.Stopwatch]::StartNew(); Comprobar 'vuelve a ofrecerla' (Pulsar $v.w 'Actualizar' 10); Comprobar 'queda puesta' (Esperar { (& $version) -eq '9.9' } 15) "($antes a $(& $version), $([int]$reloj.Elapsed.TotalSeconds) s)"
  Comprobar 'lee la firma de las notas, y ve que no es buena' ((Get-Content "$caja\app\registro.txt" -Raw) -match 'la firma de la versión 9\.9 no es buena')
  Comprobar 'se abre la nueva' (Esperar { $q = Get-CimInstance Win32_Process -Filter "name='LightWallpapers.exe'" | Where-Object { $_.ExecutablePath -eq $puesto }; ($q.CommandLine -match '--actualizado') -and ($q.CommandLine -match '--silencio') } 15); Comprobar 'conserva los ajustes' (((& $ini) -match '(?m)^fps=24') -and ((& $ini) -match '(?m)^actual=escena:ondas'))
} finally { foreach ($c in 'LightWallpapersPanelPrueba', 'LightWallpapersHostPrueba') { [void][Mano]::PostMessageW([Mano]::FindWindowW($c, [NullString]::Value), 0x10, 0, 0) }; $mios = { Get-CimInstance Win32_Process -Filter "name like 'LightWallpapers%'" | Where-Object { "$($_.CommandLine)".Contains($caja) } }; $null = Esperar { !(& $mios) } 6; & $mios | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction Ignore }; $web | Stop-Process -Force -ErrorAction Ignore }
Remove-Item $caja -Recurse -Force -ErrorAction Ignore; Terminar 'Actualizar: todo bien.'
