# Comprueba un programa recién compilado en un Windows limpio: dibuja cada escena, añade una imagen, abre las ventanas
# y mira que nada se cierre solo. Las imágenes quedan en pruebas\salida. No toca los ajustes de quien lo ejecuta.
param([string]$Exe = "dist\LightWallpapers.exe")
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\comun.ps1"
$sitio = Join-Path $PSScriptRoot 'sitio'; Sitio $sitio; $app = "$sitio\LightWallpapers.exe"; $env:FONDO_TRAZA = '1'
$env:FONDO_CARPETA = Join-Path $PSScriptRoot 'salida_copia'; Remove-Item $env:FONDO_CARPETA -Recurse -Force -ErrorAction Ignore; New-Item $env:FONDO_CARPETA -ItemType Directory | Out-Null

function Ejecutar([string[]]$con, [int]$segundos = 60) {
  $p = Start-Process $app $con -PassThru; if (!$p.WaitForExit($segundos * 1000)) { $p.Kill(); return 'sin respuesta' }; $p.ExitCode
}
function Variada([string]$f) { if (!(Test-Path $f)) { return $false }; $b = [Drawing.Bitmap]::new($f); $n = Colores $b; $b.Dispose(); $n -gt 6 }
# Traduce las direcciones de un cierre inesperado a nombres, con el mapa que deja el compilador
function Explicar {
  $l = @(Select-String -Path "$sitio\registro.txt" -Pattern 'cierre inesperado' -Encoding utf8 -ErrorAction Ignore | Select-Object -Last 4); if (!$l.Count -or !(Test-Path build\programa.map)) { return }
  $m = foreach ($x in Get-Content build\programa.map) { if ($x -match '^\s*0001:[0-9a-f]+\s+(\S+)\s+([0-9a-f]{16})') { [pscustomobject]@{ a = [Convert]::ToInt64($Matches[2], 16) - 0x140000000; n = $Matches[1] } } }; $m = @($m | Sort-Object a)
  foreach ($x in $l) { Write-Host $x.Line; foreach ($h in [regex]::Matches($x.Line, ' ([0-9a-f]+)(?= |$)')) { $d = [Convert]::ToInt64($h.Groups[1].Value, 16); $lo = 0; $hi = $m.Count - 1; while ($lo -lt $hi) { $k = [int][Math]::Ceiling(($lo + $hi) / 2); if ($m[$k].a -le $d) { $lo = $k } else { $hi = $k - 1 } }; Write-Host ("   {0:x} {1} +{2:x}" -f $d, $m[$lo].n, ($d - $m[$lo].a)) } }
}

# El primer día, con la biblioteca vacía: los primeros pasos, y el segundo lleva a la galería
$v = Abrir $sitio '--panel'; Comprobar 'el primer día' ((Foto $v.w 'panel_0primer_dia' 1500) -ge 0 -and !$v.p.HasExited); $null = Cerrar $v

foreach ($e in 'ondas', 'cosmos', 'aurora', 'esfera', 'lluvia') {
  $f = "$salida\escena_$e.jpg"; $c = Ejecutar @('--captura', "escena:$e", "`"$f`"", '8', '960', '540'); Comprobar "escena $e" (($c -eq 0) -and (Variada $f)) "($c)"
}

# Creaciones: cada generador, cada efecto y cada idea, tal como están en el código. Se dibujan de cuatro en cuatro.
function Creacion([string]$nombre, [string]$texto) {
  $t = [Text.Encoding]::UTF8.GetBytes($texto); $d = [Text.Encoding]::ASCII.GetBytes("LWCREA1`n") + [BitConverter]::GetBytes([uint32]$t.Length) + $t; [IO.File]::WriteAllBytes("$sitio\fondos\$nombre.crea", [byte[]]$d)
}
$n = [int][regex]::Match((Get-Content recursos\efectos.py -Raw), 'NG=(\d+)').Groups[1].Value; $lista = @()
for ($k = 0; $k -le $n; $k++) { if ($k -eq 34) { continue }; Creacion "gen$k" "base`testilo=6`ngenerador`testilo=$k`tcolor=0x101840`tcolor2=0xD04A8A`tcolor3=0x6AD8FF`n"; $lista += "gen$k" }
foreach ($m in [regex]::Matches((Get-Content src\efectos.cpp -Raw -Encoding utf8), '(?m)^\s*\{"([a-z_0-9]+)", \d')) { $e = $m.Groups[1].Value; Creacion "fx_$e" "base`testilo=0`tgiro=90`tcolor=0x1B2A5A`tcolor2=0xF08A6A`nforma`testilo=3`tx=0.35`ty=0.45`tw=0.3`th=0.5`ngenerador`testilo=18`tmezcla=2`topacidad=0.8`najuste`tfx=$e`n"; $lista += "fx_$e" }
$k = 0; foreach ($m in [regex]::Matches((Get-Content src\plantillas.h -Raw -Encoding utf8), 'L"(base\\t[^"]+)"')) { Creacion "idea$k" ($m.Groups[1].Value -replace '\\t', "`t" -replace '\\n', "`n"); $lista += "idea$k"; $k++ }
# El 3D: cada figura, cada cielo con cada suelo, cada superficie y cada forma de repetir
$e3 = { param($n, $t) Creacion "3d_$n" ("base`testilo=6`n" + $t); $script:lista += "3d_$n" }
0..32 | ForEach-Object { & $e3 "figura$_" "mundo`testilo=5`tsuelo=2`taltura=16`nsolido`testilo=$_`tescala=1.7`tinclinay=-25`tcolor=0xE04A5A`tcolor2=0xF0E0C0`tbrillo=$(if ($_ -in 27..30) { 0.4 } else { 0 })`ttexto=Hola {hora}`n" }
0..7 | ForEach-Object { & $e3 "cielo$_" "mundo`testilo=$_`tsuelo=$(7 - $_)`tcolor=0x2E6FC0`tcolor2=0xF0B080`tniebla=0.2`nsolido`testilo=1`tx=0.3`nsolido`testilo=2`tx=0.5`tmetal=1`taspero=0.05`nsolido`testilo=10`tx=0.7`tcristal=0.9`taspero=0.05`n" }
1..9 | ForEach-Object { & $e3 "piel$_" "mundo`testilo=5`tsuelo=1`nsolido`testilo=1`tescala=1.9`tinclinay=-25`tpiel=$_`tcolor=0xB4503C`tcolor2=0x303848`n" }
1..10 | ForEach-Object { & $e3 "repite$_" "mundo`testilo=2`tsuelo=2`taltura=20`tlejos=1.6`tcolor=0x2E6FC0`tcolor2=0xCFE2F2`nsolido`testilo=$($_ % 4)`tescala=0.5`ty=0.6`trepite=$_`tcopias=49`tvariedad=0.3`tcompas=0.3`tcolor=0xFF7A5A`tcolor2=0x5A9AFF`n" }
& $e3 'sinmundo' "solido`testilo=2`tcolor=0xE04A5A`nsolido`testilo=0`tx=0.7`tmueve=4`n"; & $e3 'mezcla' "mundo`testilo=0`tsuelo=7`tfx=resplandor:1:1:0.5:0.2`nsolido`testilo=27`tbrillo=0.6`trueda=1`ntexto`ttexto=Encima`nmundo`testilo=0`tsuelo=0`nsolido`testilo=12`tx=0.2`tvisible=0`nsolido`testilo=12`tx=0.8`n"
# Cada comportamiento, cada receta y cada efecto escrito a mano (los prepara pruebas\guion\recetas.cpp). Un guion con fallos no pasa.
$env:FONDO_ESTRICTO = '1'; foreach ($m in Get-Content pruebas\guion\muestras.txt -Encoding utf8) { $a = $m.IndexOf("`t"); $e = 'guion_' + $m.Substring(0, $a); Creacion $e (($m.Substring($a + 1) -replace '@@', "`n") + "`n"); $lista += $e }
$medios = Test-Path "$env:windir\System32\mfplat.dll"; if ($medios) { $peli = Start-Process $app @('--video', 'creado:idea0', "`"$sitio\peli.mp4`"", '1', '640', '360', '30') -PassThru; $null = $peli.Handle }      # tarda: se hace a la vez que lo demás
$reloj = [Diagnostics.Stopwatch]::StartNew(); $malas = @()
for ($i = 0; $i -lt $lista.Count; $i += 4) {
  $van = $lista[$i..([Math]::Min($i + 3, $lista.Count - 1))] | ForEach-Object { $p = Start-Process $app @('--captura', "creado:$_", "`"$salida\$_.jpg`"", '24', '480', '270') -PassThru; $null = $p.Handle; @{ n = $_; p = $p } }
  foreach ($v in $van) { if (!$v.p.WaitForExit(60000)) { $v.p.Kill(); $malas += "$($v.n) (sin respuesta)" } elseif ($v.p.ExitCode -ne 0) { $malas += "$($v.n) ($($v.p.ExitCode))" } elseif (!(Variada "$salida\$($v.n).jpg")) { $malas += "$($v.n) (de un solo color)" } }
}
$env:FONDO_ESTRICTO = $null; Comprobar "$($lista.Count) creaciones en $([int]$reloj.Elapsed.TotalSeconds) s" (!$malas.Count) ($malas -join ', ')

# Exportar a vídeo: que se cree, y que el propio programa lo sepa leer después
if ($medios) {
  $c = if ($peli.WaitForExit(90000)) { $peli.ExitCode } else { $peli.Kill(); 'sin respuesta' }; $bytes = (Get-Item "$sitio\peli.mp4" -ErrorAction Ignore).Length; Comprobar 'exportar a vídeo' (($c -eq 0) -and ($bytes -gt 20000)) "($c, $bytes bytes)"
  if ($bytes) { $c = Ejecutar @('--importar', "`"$sitio\peli.mp4`"") 120; $f = "$salida\peli.jpg"; $d = Ejecutar @('--captura', 'video:peli', "`"$f`"", '0', '640', '360'); Comprobar 'leer el vídeo exportado' (($d -eq 0 -or $d -ge 10) -and (Variada $f)) "($c, $d)" }
} else { Write-Host '::notice::Este Windows no trae Media Foundation: el vídeo no se prueba.' }

# Una imagen propia
$b = [Drawing.Bitmap]::new(1600, 900); $g = [Drawing.Graphics]::FromImage($b)
$g.FillRectangle([Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Point]::new(0, 0), [Drawing.Point]::new(1600, 900), [Drawing.Color]::DarkSlateBlue, [Drawing.Color]::Orange), 0, 0, 1600, 900); $g.Dispose(); $b.Save("$sitio\foto.png"); $b.Dispose()
$c = Ejecutar @('--importar', "`"$sitio\foto.png`""); Comprobar 'añadir una imagen' (($c -eq 0) -and (Get-ChildItem "$sitio\fondos" -Filter 'foto*')) "($c)"

# Una escena de Wallpaper Engine, hecha aquí con su formato: una textura DXT1 comprimida con LZ4, y otra más grande que es una máscara y no debe salir
function Bloque([IO.BinaryWriter]$w, [string]$t) { $w.Write([int]$t.Length); $w.Write([Text.Encoding]::ASCII.GetBytes($t)) }
function Textura([int]$an, [int]$al, [int]$formato, [int]$imagen, [byte[]]$datos, [bool]$lz4) {
  $m = [IO.MemoryStream]::new(); $w = [IO.BinaryWriter]::new($m); $w.Write([Text.Encoding]::ASCII.GetBytes("TEXV0005`0TEXI0001`0")); foreach ($n in $formato, 2, $an, $al, $an, $al, 0) { $w.Write([int]$n) }; $w.Write([Text.Encoding]::ASCII.GetBytes("TEXB0003`0")); foreach ($n in 1, $imagen, 1, $an, $al, [int]$lz4, $datos.Length) { $w.Write([int]$n) }
  if ($lz4) { $q = [IO.MemoryStream]::new(); $q.WriteByte(0xF0); $r = $datos.Length - 15; while ($r -ge 255) { $q.WriteByte(255); $r -= 255 }; $q.WriteByte($r); $q.Write($datos, 0, $datos.Length); $datos = $q.ToArray() }; $w.Write([int]$datos.Length); $w.Write($datos); , $m.ToArray()
}
function Escena([string]$f, $partes) { $m = [IO.MemoryStream]::new(); $w = [IO.BinaryWriter]::new($m); Bloque $w 'PKGV0019'; $w.Write([int]$partes.Count); $o = 0; foreach ($p in $partes) { Bloque $w $p[0]; $w.Write([int]$o); $w.Write([int]$p[1].Length); $o += $p[1].Length }; foreach ($p in $partes) { $w.Write([byte[]]$p[1]) }; [IO.File]::WriteAllBytes($f, $m.ToArray()) }
$dxt = [byte[]]::new(640 * 360 / 2); for ($i = 0; $i -lt $dxt.Length; $i += 8) { $v = [int]($i / $dxt.Length * 31); $dxt[$i] = $v; $dxt[$i + 1] = ($i / 8 % 160) ; $dxt[$i + 3] = 0xF8; $dxt[$i + 4] = 0xE4; $dxt[$i + 5] = 0xE4; $dxt[$i + 6] = 0xE4; $dxt[$i + 7] = 0xE4 }
New-Item "$sitio\escena" -ItemType Directory | Out-Null; '{"title":"Lago de prueba","type":"scene","file":"scene.json"}' | Set-Content "$sitio\escena\project.json" -Encoding utf8
$partes = @(@('scene.json', [byte[]](123, 125)), @('materials/masks/grande.tex', (Textura 1024 512 7 -1 ([byte[]]::new(1024 * 512 / 2)) $false)), @('materials/lago.tex', (Textura 640 360 7 -1 $dxt $true)))
Escena "$sitio\escena\scene.pkg" $partes; $c = Ejecutar @('--importar', "`"$sitio\escena\scene.pkg`""); $lago = Get-ChildItem "$sitio\fondos" -Filter 'Lago de prueba*' | Select-Object -First 1
Comprobar 'traer una escena de Wallpaper Engine' (($c -eq 0) -and $lago -and (Variada $lago.FullName)) "($c, $($lago.Name))"; if ($lago) { Copy-Item $lago.FullName "$salida\escena_we.jpg"; Remove-Item $lago.FullName }
Escena "$sitio\escena\scene.pkg" @(, @('materials/foto.tex', (Textura 1600 900 0 13 ([IO.File]::ReadAllBytes("$sitio\foto.png")) $false))); $c = Ejecutar @('--importar', "`"$sitio\escena\scene.pkg`""); $lago = Get-ChildItem "$sitio\fondos" -Filter 'Lago de prueba*'; Comprobar 'escena con una imagen dentro' (($c -eq 0) -and $lago) "($c)"; $lago | Remove-Item
Escena "$sitio\escena\buena.pkg" $partes; $todo = [IO.File]::ReadAllBytes("$sitio\escena\buena.pkg"); $azar = [Random]::new(3); $malas = @()
for ($i = 0; $i -lt 24; $i++) { $d = [byte[]]$todo.Clone(); for ($k = 0; $k -lt 6; $k++) { $d[$azar.Next($(if ($k -lt 4) { 230 } else { $d.Length }))] = [byte]$azar.Next(256) }; if ($i % 4 -eq 0) { $d = $d[0..($azar.Next(20, $d.Length))] }; [IO.File]::WriteAllBytes("$sitio\escena\mala$i.pkg", $d) }
$van = 0..23 | ForEach-Object { $p = Start-Process $app @('--importar', "`"$sitio\escena\mala$_.pkg`"") -PassThru; $null = $p.Handle; @{ n = $_; p = $p } }; foreach ($v in $van) { if (!$v.p.WaitForExit(40000)) { $v.p.Kill(); $malas += "$($v.n) (sin respuesta)" } elseif ($v.p.ExitCode -notin 0, 1) { $malas += "$($v.n) ($($v.p.ExitCode))" } }
Comprobar '24 escenas dañadas' (!$malas.Count) ($malas -join ', '); Get-ChildItem "$sitio\fondos" -Filter 'Lago de prueba*' | Remove-Item

# Cada página del panel: se pulsa su nombre arriba y se mira que pinte algo.
function Recorrer($v) {
  $w = $v.w; $n = 0; foreach ($q in 'Crear', 'Galería', 'Personalizar', 'Pantallas', 'Ajustes', 'Acerca de') { $n++; $ok = Pulsar $w $q; Comprobar "página $q" ($ok -and (Foto $w "panel_$n$($q.ToLower().Replace('í', 'i').Replace(' ', '_'))" 1500) -ge 0) }
  # Como un lector de pantalla: qué botones se anuncian y si se dejan pulsar
  $null = Pulsar $w 'Inicio'; Comprobar 'el lector de pantalla ve los botones' ((Buscar $w 'Ajustes') -and (Buscar $w 'Ordenar') -and (Buscar $w '*Añadir*')) (Textos $w)
  $b = Buscar $w 'Ajustes'; if ($b) { $b.e.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke(); Comprobar 'el lector de pantalla pulsa' (Sale $w '*60 fps*') $leido }
  # Marcar un fondo con su círculo: sale la barra de «elegidos» y Escape la quita
  $null = Pulsar $w 'Inicio'; for ($i = 0; $i -lt 10; $i++) { $q = Buscar $w 'foto*' 1; if ($q -and $q.y -gt 90 -and $q.y -lt 600) { break }; Rueda $w }; if ($q) { Raton $w 0x200 ($q.x + 60) ($q.y + 60); Start-Sleep -Milliseconds 500; Punto $w ($q.x + 24) ($q.y + 24) }; Comprobar 'marcar un fondo' ($q -and (Sale $w '*1 elegido*')) $leido; $null = Foto $w 'panel_7elegidos'
  Tecla $w 27; Comprobar 'Escape quita las marcas sin cerrar' ((Esperar { (Textos $w) -notlike '*1 elegido*' }) -and !$v.p.HasExited)
  # Supr con el ratón encima: pregunta antes, y Escape lo deja como estaba
  $van = @(Get-ChildItem "$sitio\fondos" -Filter 'foto*').Count; if ($q) { Raton $w 0x200 ($q.x + 70) ($q.y + 70); Start-Sleep -Milliseconds 400; Tecla $w 0x2E }; $ok = $q -and (Sale $w '*Enviar a la papelera*Cancelar*'); $visto = $leido; $null = Foto $w 'panel_7pregunta'; Tecla $w 27
  Comprobar 'Supr pregunta y Escape no borra nada' ($ok -and (Esperar { (Textos $w) -notlike '*Enviar a la papelera*' }) -and @(Get-ChildItem "$sitio\fondos" -Filter 'foto*').Count -eq $van -and !$v.p.HasExited) $visto
  # Un fondo de la galería de verdad, por internet: se elige, se descarga y se pone
  $van = @(Get-ChildItem "$sitio\fondos" -Filter '*.crea').Count; $null = Pulsar $w 'Galería'; $ok = (Pulsar $w 'Vidriera' 15) -and (Pulsar $w 'Descargar y poner'); Comprobar 'descargar uno de la galería' ($ok -and (Esperar { @(Get-ChildItem "$sitio\fondos" -Filter '*.crea').Count -gt $van } 20)) $(if (!$ok) { Textos $w }); $null = Foto $w 'panel_7casa'
  # Copia de seguridad: se hace y se borra el fondo; luego se recupera
  $null = Pulsar $w 'Acerca de'; $ok = Pulsar $w 'Hacer una copia'; $script:copia = $null; $null = Esperar { $script:copia = Get-Item "$env:FONDO_CARPETA\Light Wallpapers *" -ErrorAction Ignore | Where-Object { (Test-Path "$_\config.ini") -and (Test-Path "$_\LightWallpapers.exe") }; [bool]$copia } 20; Start-Sleep 1
  Comprobar 'hacer una copia' ($ok -and $copia -and (Get-ChildItem "$copia\fondos" -Filter 'foto*'))
  if ($copia) {
    $ini = Get-Content "$copia\config.ini" -Encoding unicode; Comprobar 'la copia no lleva lo propio de este PC' (($ini -match '^puesto=.') -and !($ini -match '^(actual|original|inicio)='))
    $null = Pulsar $w 'Acerca de'; $null = Pulsar $w 'Hacer una copia'; Comprobar 'otra el mismo día va aparte y entera' ((Esperar { Test-Path "$copia (2)\config.ini" } 20) -and (Test-Path "$copia\config.ini") -and !(Test-Path "$env:FONDO_CARPETA\_*")); Start-Sleep 1
    Get-ChildItem "$sitio\fondos" -Filter 'foto*' | Remove-Item; $env:FONDO_CARPETA = "$copia"; $null = Foto $w 'panel_8copia'
  }
}

Remove-Item "$sitio\fondos\fx_*.crea", "$sitio\fondos\gen*.crea", "$sitio\fondos\guion_*.crea", "$sitio\fondos\3d_*.crea", "$sitio\fondos\idea[1-9]*.crea"

# Las ventanas. Light Creator, con una idea ya abierta (raton.ps1 lo recorre con el ratón)
foreach ($q in @(@('panel', '--panel', $PANEL), @('creador', @('--creador', 'idea:6'), $CREADOR))) {
  $v = Abrir $sitio $q[1] $q[2]; Comprobar "abrir $($q[0])" ($v.w -ne $NADA); if ($v.w -eq $NADA) { if (!$v.p.HasExited) { $v.p.Kill() }; continue }
  Comprobar "$($q[0]) se dibuja" ((Foto $v.w $q[0] 1500) -ge 0); if ($q[0] -eq 'panel') { Recorrer $v }
  if ($v.p.HasExited) { Write-Host "salida: $($v.p.ExitCode)"; Explicar }; Comprobar "$($q[0]) sigue abierto y se cierra" (Cerrar $v)
}
# Con la carpeta apuntando a la copia, recuperarla en el sitio de siempre. El programa pregunta si traer también los ajustes: se contesta que sí
$v = Abrir $sitio '--panel'; $ok = (Pulsar $v.w 'Acerca de') -and (Pulsar $v.w 'Recuperar una copia') -and (Pulsar $v.w 'Sí, todo' 12)
Comprobar 'recuperar la copia' ($ok -and (Esperar { [bool](Get-ChildItem "$sitio\fondos" -Filter 'foto*') } 12)); $null = Foto $v.w 'panel_9recuperada'; $null = Cerrar $v
# Los fondos propios de la galería (recursos\galeria), a la medida de su miniatura
$van = Get-ChildItem recursos\galeria\*.txt | ForEach-Object { $n = "gal_$($_.BaseName)"; Creacion $n ((Get-Content $_ -Encoding utf8 | Select-Object -Skip 1) -join "`n"); $p = Start-Process $app @('--captura', "`"creado:$n`"", "`"$salida\$n.jpg`"", '24', '640', '360') -PassThru; $null = $p.Handle; @{ n = $n; p = $p } }
$malas = @($van | Where-Object { !($_.p.WaitForExit(60000)) -or $_.p.ExitCode -ne 0 -or !(Variada "$salida\$($_.n).jpg") } | ForEach-Object { $_.n }); Comprobar "$($van.Count) fondos de la galería" (!$malas.Count) ($malas -join ', ')
Remove-Item "$sitio\fondos\gal_*.crea"

# Un valor de efecto animado tiene que moverse de verdad entre sus dos claves
Creacion 'mueve' "base`testilo=0`tgiro=90`tcolor=0x1B2A5A`tcolor2=0xF08A6A`nforma`testilo=3`tx=0.5`ty=0.5`tw=0.5`th=0.7`najuste`tfx=pixeles:1:0.5`tk.fx0.0=0:0:0;10:1:0`n"
$claro = foreach ($s in 20, 30) { $f = "$salida\mueve_$s.jpg"; [void](Ejecutar @('--captura', 'creado:mueve', "`"$f`"", "$s", '480', '270')); $b = [Drawing.Bitmap]::new($f); $n = 0; for ($x = 1; $x -lt 479; $x++) { if ([Math]::Abs($b.GetPixel($x, 135).GetBrightness() - $b.GetPixel($x - 1, 135).GetBrightness()) -gt 0.004) { $n++ } }; $b.Dispose(); $n }
Comprobar 'efecto animado' ($claro[0] -gt $claro[1] * 1.5) ($claro -join ' y '); Remove-Item "$sitio\fondos\mueve.crea"

# Un modelo con animación: sus huesos tienen que moverlo de verdad
$t = [Text.Encoding]::UTF8.GetBytes("base`testilo=0`nmundo`testilo=0`tsuelo=0`taltura=0`nsolido`testilo=32`tescala=2.4`tcolor=0xFF7A5A`tpintada=0`n"); $m = [IO.File]::ReadAllBytes("$PWD\pruebas\malla\vivo.mesh")
[IO.File]::WriteAllBytes("$sitio\fondos\vivo.crea", [byte[]]([Text.Encoding]::ASCII.GetBytes("LWCREA1`n") + [BitConverter]::GetBytes([uint32]$t.Length) + $t + [BitConverter]::GetBytes([uint32]$m.Length) + $m))
$vistas = foreach ($s in 20, 21) { $f = "$salida\3d_vivo$s.jpg"; [void](Ejecutar @('--captura', 'creado:vivo', "`"$f`"", "$s", '480', '270')); $b = [Drawing.Bitmap]::new($f); $r = -join $(for ($y = 9; $y -lt 270; $y += 18) { for ($x = 9; $x -lt 480; $x += 18) { [int]($b.GetPixel($x, $y).R -gt 150) } }); $b.Dispose(); $r }
$d = 0; for ($i = 0; $i -lt $vistas[0].Length; $i++) { $d += $vistas[0][$i] -ne $vistas[1][$i] }; Comprobar 'modelo animado' ($d -gt 6 -and $vistas[0].Contains('1')) "($d puntos cambian)"; Remove-Item "$sitio\fondos\vivo.crea"

# Lo que llega de la galería puede venir dañado a propósito: que se rechace o se dibuje, pero que nunca cierre el programa de golpe
$azar = [Random]::new(7); $buenas = @(Get-ChildItem recursos\galeria\*.txt | ForEach-Object { (Get-Content $_ -Encoding utf8 | Select-Object -Skip 1) -join "`n" }); $buenas += @([regex]::Matches((Get-Content src\plantillas.h -Raw -Encoding utf8), 'L"(base\\t[^"]*mundo[^"]+)"') | ForEach-Object { $_.Groups[1].Value -replace '\\t', "`t" -replace '\\n', "`n" }); $buenas += @(Get-Content pruebas\guion\muestras.txt -Encoding utf8 | Where-Object { $_ -notmatch '^\w+en\t' } | ForEach-Object { ($_.Substring($_.IndexOf("`t") + 1) -replace '@@', "`n") + "`n" }); $malas = @(); $raros = '-1', '99999999', '1e38', 'nan', '', '0:0:0;', '((((', '24', "`t", "`n", '='
# Tres casos a medida: un tipo que no existe pero animado, cientos de textos enormes y todos los efectos en todas las capas
Creacion 'rota_tipo' "base`testilo=6`ngenerador`testilo=3`tk.estilo=0:39:0;100:39:0`ngenerador`tf.estilo=9999`nforma`tk.estilo=0:31:0`nobjeto`tf.estilo=39`n"
Creacion 'rota_textos' ("base`testilo=6`n" + (-join (1..120 | ForEach-Object { "texto`tescala=6`ttexto=$('W' * 300)$_`n" })))
Creacion 'rota_efectos' ("base`testilo=6`n" + (-join (1..120 | ForEach-Object { "forma`testilo=1" + ("`tfx=resplandor:1:3:1:0" * 24) + "`n" })))
Creacion 'rota_4d' ("base`testilo=6`nmundo`testilo=5`tsuelo=2`n" + (-join (1..120 | ForEach-Object { "solido`testilo=30`trepite=7`tcopias=1000`n" })))
Creacion 'rota_discos' "base`testilo=6`ndibujo`tguion=1|a||siempre { repetir 19000 { punto(0.5, 0.5, 100) } }`n"
Creacion 'rota_nan' "base`testilo=6`ngenerador`testilo=3`tguion=1|a||siempre { esta.estilo = `"nan`" }`nforma`testilo=3`tguion=1|a||siempre { esta.x = `"inf`" }`n"
Creacion 'rota_emisores' ("base`testilo=6`ngrupo`tuid=1`tescala=6`n" + (-join (1..126 | ForEach-Object { "emisor`tcantidad=1`tescala=6`tfinal=4`tpadre=1`n" })))
Creacion 'rota_mundos' ("base`testilo=6`n" + (-join (1..62 | ForEach-Object { "mundo`testilo=3`tsuelo=5`nsolido`testilo=2`trepite=7`tcopias=1000`tcristal=1`tescala=6`n" })))
$van = 'rota_tipo', 'rota_textos', 'rota_efectos', 'rota_4d', 'rota_discos', 'rota_nan', 'rota_emisores', 'rota_mundos' | ForEach-Object { $p = Start-Process $app @('--captura', "creado:$_", "`"$sitio\$_.jpg`"", '24', '320', '180') -PassThru; $null = $p.Handle; @{ n = $_; p = $p } }
foreach ($v in $van) { if (!$v.p.WaitForExit(40000)) { $v.p.Kill(); $malas += "$($v.n) (sin respuesta)" } elseif ($v.p.ExitCode -ne 0) { $malas += "$($v.n) ($($v.p.ExitCode))" } }
for ($i = 0; $i -lt 96; $i += 6) {
  $van = 0..5 | ForEach-Object {
    $n = "rota$($i + $_)"; $t = $buenas[$azar.Next($buenas.Count)]; for ($k = 0; $k -lt 12; $k++) { $a = $azar.Next($t.Length); $t = $t.Remove($a, [Math]::Min($azar.Next(6), $t.Length - $a)).Insert($a, $raros[$azar.Next($raros.Count)]) }
    Creacion $n $t; if ($_ -gt 2) { $f = "$sitio\fondos\$n.crea"; $d = [IO.File]::ReadAllBytes($f); for ($k = 0; $k -lt 8; $k++) { $d[8 + $azar.Next($(if ($k -lt 2) { 4 } else { $d.Length - 8 }))] = [byte]$azar.Next(256) }; [IO.File]::WriteAllBytes($f, $d) }
    $p = Start-Process $app @('--captura', "creado:$n", "`"$sitio\$n.jpg`"", '24', '320', '180') -PassThru; $null = $p.Handle; @{ n = $n; p = $p } }
  foreach ($v in $van) { if (!$v.p.WaitForExit(30000)) { $v.p.Kill(); $malas += "$($v.n) (sin respuesta)" } elseif ($v.p.ExitCode -notin 0, 1) { $malas += "$($v.n) ($($v.p.ExitCode))" } }
}
Comprobar '104 creaciones dañadas' (!$malas.Count) ($malas -join ', '); Remove-Item "$sitio\fondos\rota*.crea"

# Órdenes sueltas, las que usan los atajos y los programas de botones
$c = Ejecutar @('--poner', 'escena:cosmos'); $d = Ejecutar @('--poner', 'escena:aurora'); $e = Ejecutar @('--anterior'); $ahora = (Select-String -Path "$sitio\config.ini" -Pattern '^actual=(.*)$' -Encoding unicode).Matches[0].Groups[1].Value
Comprobar 'poner un fondo y volver al anterior' (($c -eq 0) -and ($d -eq 0) -and ($ahora -eq 'escena:cosmos')) "($c, $d, $e, $ahora)"
[void](Ejecutar @('--salir')); Start-Sleep 2; Get-Process LightWallpapers -ErrorAction Ignore | Where-Object Path -eq $app | Stop-Process -Force
Copy-Item "$sitio\registro.txt" $salida -ErrorAction Ignore; if (Test-Path "$salida\registro.txt") { Write-Host '--- registro'; Get-Content "$salida\registro.txt" -Encoding utf8 | Select-Object -Last 60 }
# Una hoja con todas las ideas y las ventanas, también en el registro: los archivos no siempre se pueden descargar.
function Volcar([string]$nombre, [string]$foto) {
  if (!$env:GITHUB_ACTIONS) { return }; Write-Host "::group::$nombre en base64"; $t = [Convert]::ToBase64String([IO.File]::ReadAllBytes($foto)); for ($i = 0; $i -lt $t.Length; $i += 4000) { Write-Host "@$nombre@$($t.Substring($i, [Math]::Min(4000, $t.Length - $i)))" }; Write-Host '::endgroup::'
}
function Hoja([string]$nombre, [string[]]$fotos, [int]$columnas, [int]$ancho, [int]$alto) {
  $b = [Drawing.Bitmap]::new($columnas * $ancho, [int][Math]::Ceiling($fotos.Count / $columnas) * $alto); $g = [Drawing.Graphics]::FromImage($b); $g.InterpolationMode = 'HighQualityBicubic'
  for ($i = 0; $i -lt $fotos.Count; $i++) { if (Test-Path $fotos[$i]) { $f = [Drawing.Image]::FromFile($fotos[$i]); $g.DrawImage($f, ($i % $columnas) * $ancho, [int][Math]::Floor($i / $columnas) * $alto, $ancho - 4, $alto - 4); $f.Dispose() } }
  $g.Dispose(); $b.Save("$salida\$nombre.jpg", [Drawing.Imaging.ImageFormat]::Jpeg); $b.Dispose()
  Volcar $nombre "$salida\$nombre.jpg"
}
Hoja 'hoja_ideas' @($lista | Where-Object { $_ -like 'idea*' } | ForEach-Object { "$salida\$_.jpg" }) 5 300 169
Hoja 'hoja_guiones' @($lista | Where-Object { $_ -like 'guion_*' -and $_ -notlike '*en' } | ForEach-Object { "$salida\$_.jpg" }) 7 240 135
Hoja 'hoja_3d' @($lista | Where-Object { $_ -like '3d_*' } | ForEach-Object { "$salida\$_.jpg" }) 9 210 118
Hoja 'hoja_galeria' @(Get-ChildItem "$salida\gal_*.jpg" | ForEach-Object FullName) 4 400 225
Hoja 'hoja_ventanas' @("$salida\panel.png", "$salida\creador.png") 1 1000 640
$i = 0; Get-ChildItem recursos\galeria\*.txt | ForEach-Object { Volcar "mini_$i" "$salida\gal_$($_.BaseName).jpg"; $i++ }      # las miniaturas que van a la galería, en orden alfabético
if ($fallos.Count -and (Test-Path "$salida\registro.txt")) { Write-Host ("::warning::registro: " + ((Get-Content "$salida\registro.txt" -Encoding utf8 | Select-Object -Last 25) -join "%0A")) }
Remove-Item $sitio, (Join-Path $PSScriptRoot 'salida_copia') -Recurse -Force -ErrorAction Ignore; Terminar 'Todo bien.'
