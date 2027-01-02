# Que cada ajuste haga lo que dice: se cambia en la ventana, en config.ini o con una orden, y se mira el efecto desde fuera (config.ini, registro,
# registro de Windows o una captura). Todo en carpetas aparte y con nombres de prueba. Lo que pasa en el escritorio de verdad está en escritorio.ps1.
param([string]$Exe = "dist\LightWallpapers.exe")
$ErrorActionPreference = 'Stop'; $reloj = [Diagnostics.Stopwatch]::StartNew(); . "$PSScriptRoot\comun.ps1"
Add-Type 'using System.Runtime.InteropServices; public static class Mando { [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] public static extern bool WritePrivateProfileStringW(string s, string k, string v, string f); }'
$env:FONDO_TRAZA = '1'; $env:FONDO_PANTALLAS = '0,0,640,360,60'      # una pantalla simulada: Windows no se toca
$Exe = (Resolve-Path $Exe).Path; $caja = Join-Path $PSScriptRoot 'sitio_ajustes'; $nube = [bool]$env:GITHUB_ACTIONS; Remove-Item $caja -Recurse -Force -ErrorAction Ignore
function Caso([string]$nombre, [string]$ini) { Sitio "$caja\$nombre" $ini; "$caja\$nombre" }      # cada caso, en su carpeta y con su config.ini
function Lanzar([string]$d, [string[]]$con) { $p = Start-Process "$d\LightWallpapers.exe" $con -PassThru; $null = $p.Handle; $p }
function Acabar($p, [int]$segundos = 30) { if (!$p.WaitForExit($segundos * 1000)) { $p.Kill(); return 'sin respuesta' }; $p.ExitCode }
function Pintar([string]$f, [int]$an, [int]$al) {
  $b = [Drawing.Bitmap]::new($an, $al); $g = [Drawing.Graphics]::FromImage($b); $q = [Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Point]::new(0, 0), [Drawing.Point]::new($an, $al), [Drawing.Color]::DarkSlateBlue, [Drawing.Color]::Orange)
  $g.FillRectangle($q, 0, 0, $an, $al); $q.Dispose(); $g.Dispose(); $b.Save($f); $b.Dispose()
}

# ---------- Sin ventana, todo a la vez; se mira al final ----------
$van = @{}
$lista = Caso 'lista' 'actual=escena:cosmos;lista=Mia;[listas];Mia=escena:cosmos|escena:aurora|'; $van.lista = Lanzar $lista '--siguiente'
$sola = Caso 'sola' 'actual=escena:cosmos;pantallas=1;pantalla_sim0=escena:cosmos;lista=Mia;[listas];Mia=escena:cosmos|escena:aurora|'; $van.sola = Lanzar $sola '--siguiente'
$marco = Caso 'marco' 'actual=imagen:cuadro.png;encuadre_sim0=3'; Pintar "$marco\fondos\cuadro.png" 500 500; $van.marco = Lanzar $marco '--aplicar'
$env:FONDO_PANTALLAS = '0,0,640,360,60;640,0,640,360,60'
$atras = Caso 'atras' 'actual=escena:ondas;pantallas=1;pantalla_sim0=escena:ondas;pantalla_sim1=escena:ondas;atras=escena:cosmos'; $van.atras = Lanzar $atras '--anterior'
$env:FONDO_PANTALLAS = '0,0,640,360,60'
$color = Caso 'color' 'barras=1;[color];imagen:clara.png=80,0,0,0'; Pintar "$color\fondos\normal.png" 1280 720; Copy-Item "$color\fondos\normal.png" "$color\fondos\clara.png"
foreach ($n in 'normal', 'clara') { $van[$n] = Lanzar $color @('--captura', "imagen:$n.png", "`"$color\$n.jpg`"", '-1', '640', '360', '0') }
$env:FONDO_MUSICA = '1'; $van.musica = Lanzar $color @('--captura', 'imagen:normal.png', "`"$color\musica.jpg`"", '-1', '640', '360', '0'); Remove-Item Env:\FONDO_MUSICA

# El volumen: cero es apagar sin olvidar cuánto había
$vol = Caso 'volumen' 'actual=escena:ondas'; $null = Acabar (Lanzar $vol @('--volumen', '30')); $a = "$(Clave $vol 'sonido') $(Clave $vol 'volumen')"; $null = Acabar (Lanzar $vol @('--volumen', '0')); $b = "$(Clave $vol 'sonido') $(Clave $vol 'volumen')"; $null = Acabar (Lanzar $vol '--sonido'); $c = "$(Clave $vol 'sonido') $(Clave $vol 'volumen')"
Comprobar 'volumen y sonido por orden' (($a -eq '1 30') -and ($b -eq '0 30') -and ($c -eq '1 30')) "($a; $b; $c)"

# ---------- La ventana: cada mando escribe lo suyo ----------
# Empieza con valores imposibles, como si alguien hubiera editado config.ini a mano, y con «uno en cada pantalla» habiendo quedado una sola.
$sitio = Caso 'panel' 'actual=escena:cosmos;pantallas=1;pantalla_sim0=escena:cosmos;fondo_dia=escena:aurora;primeros=1;aviso_inicio=1;aviso_traer=1;volumen=900;fps=99999;tema=99;tinta=-4;rejilla=9;orden=77;bateria=8;cede=9;ausente=-3;rotar=-5;barras=55;fuerza=9999;tono=-2'
Pintar "$caja\foto.png" 1600 900; $v = Abrir $sitio @('--panel', "`"$caja\foto.png`""); $p = $v.p; $w = $v.w; Comprobar 'la ventana abre con valores imposibles en config.ini' ($w -ne $NADA)
if ($w -ne $NADA) {
  $ya = Esperar { (Clave $sitio 'actual') -like 'imagen:foto*' } 12; Comprobar 'lo que llega de fuera se pone' $ya "($(Clave $sitio 'actual'))"
  Comprobar 'elegir un fondo con «uno en cada una» y una sola pantalla' ((Clave $sitio 'pantalla_sim0') -like 'imagen:foto*') "(pantalla: $(Clave $sitio 'pantalla_sim0'))"
  # Si el mando no está a la vista, se baja con la rueda. Algunos repintados se cruzan con el clic: se prueba dos veces
  function Bajar([string]$nombre) { for ($i = 0; $i -lt 4; $i++) { $q = Buscar $w $nombre $(if ($i) { .7 } else { 1.5 }); if ($q -and $q.y + $q.al / 2 -lt $v.al - 4) { return $q }; Rueda $w 2 }; $null }
  function Tocar([string]$nombre, [scriptblock]$bien, [string]$que) { $q = $null; $ok = $false; for ($i = 0; $i -lt 2 -and !$ok; $i++) { $q = Bajar $nombre; if (!$q) { break }; Punto $w ($q.x + $q.an / 2) ($q.y + $q.al / 2); $ok = Esperar $bien 3 }; Comprobar $que $ok $(if (!$q) { "(no aparece en la ventana: $(Textos $w))" }) }
  function Escribe([string]$nombre, [string]$k, [string]$x) { Tocar $nombre { (Clave $sitio $k) -eq $x } "«$($nombre.Trim('*'))» escribe $k=$x" }
  function Parte([string]$n) { if (!(Pulsar $w $n)) { Comprobar "apartado $n" $false }; Start-Sleep -Milliseconds 250 }
  function Color([int]$x, [int]$y) { $b = Retrato $w; $c = $b.GetPixel($x, $y); $b.Dispose(); $c }
  Parte 'Ajustes'

  Escribe '60 fps' 'fps' '60'; Escribe '15 min' 'rotar' '15'; Escribe 'Cambiar en orden*' 'azar' '1'; Escribe 'Cambiar al encender*' 'rotar_inicio' '1'; Escribe 'Suavizar el bucle*' 'bucle' '1'
  Escribe 'desactivado' 'horario' '1'; Escribe 'Seguir el modo*' 'horario' '2'; $null = Foto $w 'ajustes_1fondo'
  Parte 'Rendimiento'; Tocar 'Ahorro' { ((Clave $sitio 'fps'), (Clave $sitio 'ahorro'), (Clave $sitio 'bateria'), (Clave $sitio 'ausente') -join ' ') -eq '24 1 1 5' } 'el perfil «Ahorro» cambia los cuatro'
  Escribe 'Más lento' 'bateria' '2'; Escribe '15 min' 'ausente' '15'; Escribe 'Parar todo*' 'juego' '0'; $null = Foto $w 'ajustes_2rendimiento'
  Parte 'Sonido y ratón'; Escribe 'Sonido del*' 'sonido' '1'; Escribe 'Bajar' 'cede' '2'; Escribe 'Sonar aunque*' 'seguir' '1'
  $m = Bajar '*%*'; if ($m) { Punto $w ($m.x + 8 + ($m.an - 16) * .4) ($m.y + $m.al / 2) }; Comprobar 'el deslizador del volumen' ([bool]$m -and (Esperar { [int](Clave $sitio 'volumen') -in 1..99 } 2)) "(volumen=$(Clave $sitio 'volumen'))"
  Escribe 'Reaccionar a*' 'musica' '0'; Escribe 'Responder al*' 'raton' '0'; $null = Foto $w 'ajustes_3sonido'
  Parte 'Windows'; $clic = 'HKCU:\Software\Classes\SystemFileAssociations\video\shell\LightWallpapersPrueba'
  Tocar 'Añadir con clic*' { Test-Path $clic } 'clic derecho: se apunta en el Explorador'; Tocar 'Añadir con clic*' { !(Test-Path $clic) } 'clic derecho: se quita'
  if ($nube) {      # los ajustes de Windows se cambian y se devuelven, y solo en la máquina de la nube. En el orden en que salen, porque la rueda solo baja
    $duerme = { (Get-ItemProperty 'HKCU:\Control Panel\Desktop' -ErrorAction Ignore).'SCRNSAVE.EXE' }; $tenia = & $duerme
    Tocar 'Usar como salva*' { (& $duerme) -eq "$sitio\LightWallpapers.exe" } 'salvapantallas: se pone'; Tocar 'Usar como salva*' { "$(& $duerme)" -eq "$tenia" } 'salvapantallas: devuelve el que había'
  }
  Escribe 'Atajos de*' 'atajos' '1'
  if ($nube) {
    $tema = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize'; $claro = { $x = (Get-ItemProperty $tema -ErrorAction Ignore).AppsUseLightTheme; if ($null -eq $x) { 1 } else { $x } }; $antes = & $claro
    Tocar 'Modo oscuro*' { (& $claro) -ne $antes } 'modo oscuro: cambia'; Tocar 'Modo oscuro*' { (& $claro) -eq $antes } 'modo oscuro: vuelve'
  }
  Parte 'Aspecto'; Start-Sleep -Milliseconds 500; $x = Color 10 700; $luz = $x.R + $x.G + $x.B; Escribe 'Negro' 'tinta' '1'; Start-Sleep -Milliseconds 700; $x = Color 10 700; $negro = $x.R + $x.G + $x.B; Comprobar 'la ventana se vuelve negra' (($negro -le 20) -and ($luz -gt $negro + 10)) "(de $luz a $negro)"
  Escribe 'Verde' 'tema' '5'; $ok = (Clave $sitio 'tema') -eq '5'; Start-Sleep -Milliseconds 1800; $x = Color 563 2; Comprobar 'el color verde tiñe la ventana' ($ok -and ($x.G -gt $x.R + 20) -and ($x.G -gt $x.B + 8)) "(tema=$(Clave $sitio 'tema'), $($x.R) $($x.G) $($x.B))"; $null = Foto $w 'ajustes_4aspecto'
  Escribe 'Grandes' 'rejilla' '1'; Parte 'Actualizaciones'; Escribe 'Avisar de*' 'avisar' '0'; Comprobar 'actualizaciones: el botón está' ([bool](Bajar 'Buscar ahora') -or [bool](Bajar 'Actualizar a la*')); $null = Foto $w 'ajustes_6actualizaciones'
  Comprobar 'la ventana sigue abierta y se cierra' (Cerrar $v)
}
if (!$p.HasExited) { $p.Kill() }

# ---------- Lo que se dejó en marcha al principio ----------
$c = @{}; foreach ($k in @($van.Keys)) { $c[$k] = Acabar $van[$k] }
Comprobar 'la rotación respeta la lista' (($c.lista -eq 0) -and (Clave $lista 'actual') -eq 'escena:aurora' -and (Clave $lista 'atras') -eq 'escena:cosmos') "($($c.lista), $(Clave $lista 'actual'))"
Comprobar 'siguiente fondo con «uno en cada una» y una sola pantalla' (Dice $sola 'Pantalla 1: escena:aurora') "($($c.sola), $(Clave $sola 'pantalla_sim0'))"
Comprobar 'fondo anterior con uno en cada pantalla' ((Dice $atras 'Pantalla 1: escena:cosmos') -and (Dice $atras 'Pantalla 2: escena:cosmos')) "($($c.atras), $(Clave $atras 'pantalla_sim0'))"
Comprobar 'el encuadre de la pantalla' (($c.marco -eq 0) -and (Dice $marco '_v3_cuadro.png_640x360.jpg') -and (Test-Path "$marco\fondos\_v3_cuadro.png_640x360.jpg")) "($($c.marco))"
$foto = @{}; foreach ($n in 'normal', 'clara', 'musica') { if (Test-Path "$color\$n.jpg") { $foto[$n] = [Drawing.Bitmap]::new("$color\$n.jpg") } }
if ($foto.Count -eq 3) {
  $brillo = { param($b) $t = 0.0; for ($y = 8; $y -lt 360; $y += 16) { for ($x = 8; $x -lt 640; $x += 16) { $t += $b.GetPixel($x, $y).GetBrightness() } }; $t / 880 }; $a = & $brillo $foto.normal; $b = & $brillo $foto.clara; Comprobar 'el brillo de un fondo' ($b -gt $a + .06) ('({0:n2} y {1:n2})' -f $a, $b)
  $n = 0; for ($x = 150; $x -lt 490; $x++) { if ([Math]::Abs($foto.normal.GetPixel($x, 345).GetBrightness() - $foto.musica.GetPixel($x, 345).GetBrightness()) -gt .08) { $n++ } }; Comprobar 'las barras de música sobre una foto' ($n -gt 60) "($n puntos)"
} else { Comprobar 'capturas de color y barras' $false "($($c.normal), $($c.clara), $($c.musica))" }
foreach ($b in $foto.Values) { $b.Dispose() }

Get-Process LightWallpapers -ErrorAction Ignore | Where-Object { $_.Path -like "$caja\*" } | Stop-Process -Force; Start-Sleep -Milliseconds 300
Remove-Item $caja -Recurse -Force -ErrorAction Ignore; Terminar "Los ajustes hacen lo que dicen ($([int]$reloj.Elapsed.TotalSeconds) s)."
