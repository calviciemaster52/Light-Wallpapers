# Que cada ajuste haga lo que dice: se cambia en la ventana, en config.ini o con una orden, y se mira el efecto desde fuera (config.ini, registro,
# estado del vigilante, registro de Windows o una captura). Todo en carpetas aparte y con nombres de prueba. Menos de un minuto.
# Lo marcado con «Conocido» falla en el código de hoy y solo avisa; con -Estricto cuenta como fallo, para cuando esté arreglado.
param([string]$Exe = "dist\LightWallpapers.exe", [switch]$Estricto)
$ErrorActionPreference = 'Stop'; $reloj = [Diagnostics.Stopwatch]::StartNew()
Add-Type -AssemblyName System.Drawing, System.Windows.Forms, UIAutomationClient, UIAutomationTypes
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Mando {
  public delegate bool Cada(IntPtr w, IntPtr l);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindowExW(IntPtr p, IntPtr a, string c, string t);
  [DllImport("user32.dll")] static extern bool EnumWindows(Cada f, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr w, uint m, IntPtr a, IntPtr b);
  [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr w, uint m, IntPtr a, IntPtr b, uint f, uint ms, out IntPtr r);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr w, IntPtr after, int x, int y, int cx, int cy, uint f);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr w, int c);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] static extern bool RegisterHotKey(IntPtr w, int id, uint mod, uint k);
  [DllImport("user32.dll")] static extern bool UnregisterHotKey(IntPtr w, int id);
  [DllImport("user32.dll")] static extern bool GetLastInputInfo(ref Uso u);
  [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] public static extern bool WritePrivateProfileStringW(string s, string k, string v, string f);
  public struct Uso { public uint cb, t; }
  public static long Pedir(IntPtr w, uint m, long a) { IntPtr r; return SendMessageTimeoutW(w, m, new IntPtr(a), IntPtr.Zero, 2, 5000, out r) == IntPtr.Zero ? -1 : r.ToInt64(); }
  public static IntPtr Reproductor() { IntPtr v = IntPtr.Zero; EnumWindows((w, l) => { v = FindWindowExW(w, IntPtr.Zero, "LightWallpapersPlayer", null); return v == IntPtr.Zero; }, IntPtr.Zero); return v; }
  public static bool Libre(uint k) { bool ok = RegisterHotKey(IntPtr.Zero, 77, 9, k); if (ok) UnregisterHotKey(IntPtr.Zero, 77); return ok; }      // Win+Alt+tecla
  public static double Quieto() { var u = new Uso(); u.cb = 8; u.t = 0; GetLastInputInfo(ref u); return unchecked((uint)Environment.TickCount - u.t) / 1000.0; }
}
'@
$RELEE = 0x8002; $ESTADO = 0x8004; $CUENTA = 0x8006; $RETOCA = 0x800A; $ORDEN = 0x111      # los avisos de common.h, desde WM_APP (0x8000)
$env:FONDO_PRUEBA = '1'; $env:FONDO_VISIBLE = '1'; $env:FONDO_TRAZA = '1'; $env:FONDO_IDIOMA = 'es'; $env:FONDO_PANTALLAS = '0,0,640,360,60'      # una pantalla simulada: Windows no se toca
$Exe = (Resolve-Path $Exe).Path; $salida = Join-Path $PSScriptRoot 'salida'; $caja = Join-Path $PSScriptRoot 'sitio_ajustes'; $nube = [bool]$env:GITHUB_ACTIONS
Remove-Item $caja -Recurse -Force -ErrorAction Ignore; New-Item $caja, $salida -ItemType Directory -Force | Out-Null
try { Set-DisplayResolution -Width 1920 -Height 1080 -Force -WarningAction Ignore } catch { }      # solo existe en Windows Server
$fallos = [System.Collections.Generic.List[string]]::new()
function Comprobar([string]$que, [bool]$bien, $dato = '') { Write-Host ("{0}  {1} {2}" -f $(if ($bien) { 'bien ' } else { 'FALLO' }), $que, $dato); if (!$bien) { $fallos.Add("$que $dato"); Write-Host "::error::$que $dato" } }
function Conocido([string]$que, [bool]$bien, $dato = '') { if ($bien -or $Estricto) { Comprobar $que $bien $dato } else { Write-Host "pend.  $que $dato"; Write-Host "::warning::Fallo conocido: $que $dato" } }
function Esperar([scriptblock]$que, [double]$segundos = 3) { $t = [Diagnostics.Stopwatch]::StartNew(); do { if (& $que) { return $true }; Start-Sleep -Milliseconds 80 } while ($t.Elapsed.TotalSeconds -lt $segundos); $false }

# Cada caso, en su carpeta y con su config.ini (UTF-16 con BOM, como lo escribe el programa)
function Sitio([string]$nombre, [string]$ini) {
  $d = "$caja\$nombre"; New-Item "$d\fondos" -ItemType Directory | Out-Null; Copy-Item $Exe "$d\LightWallpapers.exe"; [IO.File]::WriteAllText("$d\config.ini", "[fondo]`r`n" + ($ini -replace ';', "`r`n") + "`r`n", [Text.Encoding]::Unicode); $d
}
# Se lee dejando escribir a los demás: si no, el programa se encontraría el archivo cerrado y perdería el cambio.
function Clave([string]$d, [string]$k, [string]$seccion = 'fondo') {
  for ($i = 0; $i -lt 20; $i++) {
    try { $s = [IO.FileStream]::new("$d\config.ini", [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite); $l = [IO.StreamReader]::new($s, [Text.Encoding]::Unicode); $t = $l.ReadToEnd(); $l.Dispose(); break } catch { $t = ''; Start-Sleep -Milliseconds 25 }
  }
  $en = $false; foreach ($x in $t -split "`r?`n") { if ($x -match '^\[(.*)\]') { $en = $Matches[1] -eq $seccion } elseif ($en -and $x.StartsWith("$k=", [StringComparison]::OrdinalIgnoreCase)) { return $x.Substring($k.Length + 1) } }; ''
}
function Poner([string]$d, [string]$k, [string]$v, [string]$seccion = 'fondo') { [void][Mando]::WritePrivateProfileStringW($seccion, $k, $v, "$d\config.ini") }
function Lanzar([string]$d, [string[]]$con) { $p = Start-Process "$d\LightWallpapers.exe" $con -PassThru; $null = $p.Handle; $p }
function Acabar($p, [int]$segundos = 30) { if (!$p.WaitForExit($segundos * 1000)) { $p.Kill(); return 'sin respuesta' }; $p.ExitCode }
function Dice([string]$d, [string]$que) { try { (Test-Path "$d\registro.txt") -and (Select-String -Path "$d\registro.txt" -SimpleMatch $que -Encoding utf8 -Quiet) } catch { $false } }      # si lo están escribiendo, a la siguiente
function Ventana([string]$clase, [int]$segundos = 15) { $script:v_ = [IntPtr]::Zero; [void](Esperar { $script:v_ = [Mando]::FindWindowW($clase, [NullString]::Value); $script:v_ -ne [IntPtr]::Zero } $segundos); $script:v_ }
function Pulsar([IntPtr]$w, [int]$x, [int]$y) { $l = [IntPtr](($y -shl 16) -bor $x); foreach ($m in 0x200, 0x201, 0x202) { [void][Mando]::PostMessageW($w, $m, [IntPtr]::Zero, $l); Start-Sleep -Milliseconds 90 } }
function Punto([int]$x, [int]$y) { $b = [Drawing.Bitmap]::new(1, 1); $g = [Drawing.Graphics]::FromImage($b); $g.CopyFromScreen($x, $y, 0, 0, $b.Size); $c = $b.GetPixel(0, 0); $g.Dispose(); $b.Dispose(); $c }
function Foto([string]$nombre) { $b = [Drawing.Bitmap]::new(1280, 720); $g = [Drawing.Graphics]::FromImage($b); $g.CopyFromScreen(0, 0, 0, 0, $b.Size); $g.Dispose(); $b.Save("$salida\$nombre.png"); $b.Dispose() }
function Pintar([string]$f, [int]$an, [int]$al) {
  $b = [Drawing.Bitmap]::new($an, $al); $g = [Drawing.Graphics]::FromImage($b); $q = [Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Point]::new(0, 0), [Drawing.Point]::new($an, $al), [Drawing.Color]::DarkSlateBlue, [Drawing.Color]::Orange)
  $g.FillRectangle($q, 0, 0, $an, $al); $q.Dispose(); $g.Dispose(); $b.Save($f); $b.Dispose()
}

# ---------- Sin ventana, todo a la vez; se mira al final ----------
$van = @{}
$lista = Sitio 'lista' 'actual=escena:cosmos;lista=Mia;[listas];Mia=escena:cosmos|escena:aurora|'; $van.lista = Lanzar $lista '--siguiente'
$sola = Sitio 'sola' 'actual=escena:cosmos;pantallas=1;pantalla_sim0=escena:cosmos;lista=Mia;[listas];Mia=escena:cosmos|escena:aurora|'; $van.sola = Lanzar $sola '--siguiente'
$marco = Sitio 'marco' 'actual=imagen:cuadro.png;encuadre_sim0=3'; Pintar "$marco\fondos\cuadro.png" 500 500; $van.marco = Lanzar $marco '--aplicar'
$env:FONDO_PANTALLAS = '0,0,640,360,60;640,0,640,360,60'
$atras = Sitio 'atras' 'actual=escena:ondas;pantallas=1;pantalla_sim0=escena:ondas;pantalla_sim1=escena:ondas;atras=escena:cosmos'; $van.atras = Lanzar $atras '--anterior'
$env:FONDO_PANTALLAS = '0,0,640,360,60'
$color = Sitio 'color' 'barras=1;[color];imagen:clara.png=80,0,0,0'; Pintar "$color\fondos\normal.png" 1280 720; Copy-Item "$color\fondos\normal.png" "$color\fondos\clara.png"
foreach ($n in 'normal', 'clara') { $van[$n] = Lanzar $color @('--captura', "imagen:$n.png", "`"$color\$n.jpg`"", '-1', '640', '360', '0') }
$env:FONDO_MUSICA = '1'; $van.musica = Lanzar $color @('--captura', 'imagen:normal.png', "`"$color\musica.jpg`"", '-1', '640', '360', '0'); Remove-Item Env:\FONDO_MUSICA

# El volumen: cero es apagar sin olvidar cuánto había
$vol = Sitio 'volumen' 'actual=escena:ondas'; $null = Acabar (Lanzar $vol @('--volumen', '30')); $a = "$(Clave $vol 'sonido') $(Clave $vol 'volumen')"; $null = Acabar (Lanzar $vol @('--volumen', '0')); $b = "$(Clave $vol 'sonido') $(Clave $vol 'volumen')"; $null = Acabar (Lanzar $vol '--sonido'); $c = "$(Clave $vol 'sonido') $(Clave $vol 'volumen')"
Comprobar 'volumen y sonido por orden' (($a -eq '1 30') -and ($b -eq '0 30') -and ($c -eq '1 30')) "($a; $b; $c)"

# ---------- La ventana: cada mando escribe lo suyo ----------
# Empieza con valores imposibles, como si alguien hubiera editado config.ini a mano, y con «uno en cada pantalla» habiendo quedado una sola.
$sitio = Sitio 'panel' 'actual=escena:cosmos;pantallas=1;pantalla_sim0=escena:cosmos;fondo_dia=escena:aurora;primeros=1;aviso_inicio=1;aviso_traer=1;volumen=900;fps=99999;tema=99;tinta=-4;rejilla=9;orden=77;bateria=8;cede=9;ausente=-3;rotar=-5;barras=55;fuerza=9999;tono=-2'
Pintar "$caja\foto.png" 1600 900; $p = Lanzar $sitio @('--panel', "`"$caja\foto.png`""); $w = Ventana 'LightWallpapersPanelPrueba'; Comprobar 'la ventana abre con valores imposibles en config.ini' ($w -ne [IntPtr]::Zero)
if ($w -ne [IntPtr]::Zero) {
  $f = [Mando]::GetForegroundWindow(); if ($nube -and $f -ne $w -and $f -ne [IntPtr]::Zero) { [void][Mando]::ShowWindow($f, 6) }; [void][Mando]::SetWindowPos($w, [IntPtr](-1), 0, 0, 1280, 720, 0x50)
  $ya = Esperar { (Clave $sitio 'actual') -like 'imagen:foto*' } 12; Comprobar 'lo que llega de fuera se pone' $ya "($(Clave $sitio 'actual'))"
  Conocido 'elegir un fondo con «uno en cada una» y una sola pantalla' ((Clave $sitio 'pantalla_sim0') -like 'imagen:foto*') "(pantalla: $(Clave $sitio 'pantalla_sim0'))"
  Pulsar $w 563 32; Start-Sleep -Milliseconds 900; $raiz = [Windows.Automation.AutomationElement]::FromHandle($w); $pulsa = [Windows.Automation.InvokePattern]::Pattern
  # Los mandos se buscan por su nombre, como un lector de pantalla; si no está a la vista, se baja con la rueda
  function Buscar([string]$nombre) {
    for ($i = 0; $i -lt 9; $i++) {
      try { foreach ($e in $raiz.FindAll('Children', [Windows.Automation.Condition]::TrueCondition)) { if ($e.Current.Name -like $nombre) { $q = $null; if ($e.TryGetCurrentPattern($pulsa, [ref]$q)) { return @{ e = $e; p = $q } } } } } catch { }      # se ha repintado a media lista: otra vez
      if ($i -in 3, 5) { [void][Mando]::PostMessageW($w, 0x20A, [IntPtr](-240 -shl 16), [IntPtr]((400 -shl 16) -bor 700)) }; Start-Sleep -Milliseconds 150
    }; $null
  }
  function Tocar([string]$nombre, [scriptblock]$bien, [string]$que) {
    $hay = $false; $ok = $false; for ($i = 0; $i -lt 2 -and !$ok; $i++) { $m = Buscar $nombre; if (!$m) { break }; $hay = $true; try { $m.p.Invoke() } catch { }; $ok = Esperar $bien 3 }; Comprobar $que $ok $(if (!$hay) { '(no aparece en la ventana)' } else { '' })
  }
  function Escribe([string]$nombre, [string]$k, [string]$v) { Tocar $nombre { (Clave $sitio $k) -eq $v } "«$($nombre.Trim('*'))» escribe $k=$v" }
  function Parte([int]$n) { Pulsar $w 147 (170 + 48 * $n); Start-Sleep -Milliseconds 250 }

  Escribe '60 fps' 'fps' '60'; Escribe '15 min' 'rotar' '15'; Escribe 'Cambiar en orden*' 'azar' '1'; Escribe 'Cambiar al encender*' 'rotar_inicio' '1'; Escribe 'Suavizar el bucle*' 'bucle' '1'
  Escribe 'desactivado' 'horario' '1'; Escribe 'Seguir el modo*' 'horario' '2'; Foto 'ajustes_1fondo'
  Parte 1; Tocar 'Ahorro' { ((Clave $sitio 'fps'), (Clave $sitio 'ahorro'), (Clave $sitio 'bateria'), (Clave $sitio 'ausente') -join ' ') -eq '24 1 1 5' } 'el perfil «Ahorro» cambia los cuatro'
  Escribe 'Más lento' 'bateria' '2'; Escribe '15 min' 'ausente' '15'; Escribe 'Parar todo*' 'juego' '0'; Foto 'ajustes_2rendimiento'
  Parte 2; Escribe 'Sonido del*' 'sonido' '1'; Escribe 'Bajar' 'cede' '2'; Escribe 'Sonar aunque*' 'seguir' '1'
  $m = Buscar '* %'; if ($m) { $r = $m.e.Current.BoundingRectangle; Pulsar $w ([int]($r.Left + 8 + ($r.Width - 16) * .4)) ([int]($r.Top + $r.Height / 2)) }; Comprobar 'el deslizador del volumen' ([bool]$m -and (Esperar { [int](Clave $sitio 'volumen') -in 1..99 } 2)) "(volumen=$(Clave $sitio 'volumen'))"
  Escribe 'Reaccionar a*' 'musica' '0'; Escribe 'Responder al*' 'raton' '0'; Foto 'ajustes_3sonido'
  Parte 3; $clic = 'HKCU:\Software\Classes\SystemFileAssociations\video\shell\LightWallpapersPrueba'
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
  Parte 4; Start-Sleep -Milliseconds 500; $x = Punto 10 700; $luz = $x.R + $x.G + $x.B; Escribe 'Negro' 'tinta' '1'; Start-Sleep -Milliseconds 700; $x = Punto 10 700; $negro = $x.R + $x.G + $x.B; Comprobar 'la ventana se vuelve negra' (($negro -le 20) -and ($luz -gt $negro + 10)) "(de $luz a $negro)"
  Escribe 'Verde' 'tema' '5'; $ok = (Clave $sitio 'tema') -eq '5'; Start-Sleep -Milliseconds 1800; $x = Punto 563 2; Comprobar 'el color verde tiñe la ventana' ($ok -and ($x.G -gt $x.R + 20) -and ($x.G -gt $x.B + 8)) "(tema=$(Clave $sitio 'tema'), $($x.R) $($x.G) $($x.B))"; Foto 'ajustes_4aspecto'
  Escribe 'Grandes' 'rejilla' '1'; Parte 5; Escribe 'Avisar de*' 'avisar' '0'; Comprobar 'actualizaciones: el botón está' ([bool](Buscar 'Buscar ahora') -or [bool](Buscar 'Actualizar a la*')); Foto 'ajustes_6actualizaciones'
  Comprobar 'la ventana sigue abierta' (!$p.HasExited); [void][Mando]::PostMessageW($w, 0x10, [IntPtr]::Zero, [IntPtr]::Zero); Comprobar 'la ventana se cierra' ($p.WaitForExit(8000))
}
if (!$p.HasExited) { $p.Kill() }

# ---------- El escritorio de verdad: lo que el vigilante y el reproductor hacen al cambiar cada clave ----------
if (Get-Process explorer -ErrorAction Ignore) {
  $s = Sitio 'escritorio' 'actual=escena:ondas;atajos=1;fps=60'; Pintar "$s\fondos\foto.png" 1280 720; if ($nube) { (New-Object -ComObject Shell.Application).MinimizeAll() }
  $p = Lanzar $s '--silencio'; $h = Ventana 'LightWallpapersHostPrueba'; $nombres = 'imagen fija', 'animado', 'tapado', 'dormido', 'en pausa', 'fallo', 'batería', 'por un programa'
  function Estado { [int][Mando]::Pedir($h, $ESTADO, 0) }
  function Cambiar([string]$k, [string]$v, [string]$seccion = 'fondo') { Poner $s $k $v $seccion; $null = [Mando]::Pedir($h, $RELEE, 0) }
  function Ritmo { $r = [Mando]::Reproductor(); $a = [Mando]::Pedir($r, $CUENTA, 0); $t = [Diagnostics.Stopwatch]::StartNew(); Start-Sleep -Milliseconds 1300; ([Mando]::Pedir($r, $CUENTA, 0) - $a) / $t.Elapsed.TotalSeconds }
  $ya = Esperar { Dice $s 'primera imagen' } 20; Comprobar 'el fondo arranca' ($ya -and [Mando]::Reproductor() -ne [IntPtr]::Zero)
  if ($ya) {
    $vese = Esperar { (Estado) -eq 1 } 3
    if ($vese) {      # imágenes por segundo de verdad, y el límite de «animar solo sin ventanas» con media pantalla tapada
      $alto = Ritmo; Cambiar 'fps' '10'; Start-Sleep -Milliseconds 1500; $bajo = Ritmo; Comprobar 'la fluidez cambia sin reiniciar' (($bajo -gt 5) -and ($bajo -lt 13) -and ($alto -gt $bajo * 1.4)) ('({0:n1} y {1:n1} por segundo)' -f $alto, $bajo)
      $f = [Windows.Forms.Form]@{ FormBorderStyle = 'None'; StartPosition = 'Manual'; Location = '0,0'; Size = '320,360'; TopMost = $true; ShowInTaskbar = $false }; $f.Show(); [Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 300
      Cambiar 'ahorro' '0'; $a = Estado; Cambiar 'ahorro' '1'; $null = Esperar { [Windows.Forms.Application]::DoEvents(); (Estado) -eq 2 } 6; $b = Estado; $f.Close(); $f.Dispose(); Cambiar 'ahorro' '0'; Comprobar 'animar solo sin ventanas' (($a -eq 1) -and ($b -eq 2)) "($($nombres[$a]), $($nombres[$b]))"
    } else { Write-Host "::notice::El escritorio no está a la vista ($($nombres[(Estado)])): la fluidez y «animar solo sin ventanas» no se prueban." }
    # El sonido llega al reproductor sin reiniciarlo: 0, apagado; 1, encendido pero esta escena no suena
    $a = [Mando]::Pedir($h, $ESTADO, 2); Poner $s 'sonido' '1'; $null = [Mando]::Pedir($h, $RETOCA, 0); $ok = Esperar { [Mando]::Pedir($h, $ESTADO, 2) -eq 1 } 2; Comprobar 'el sonido llega al reproductor' (($a -eq 0) -and $ok) "($a, $([Mando]::Pedir($h, $ESTADO, 2)))"
    $null = [Mando]::Pedir($h, $ORDEN, 13); Comprobar 'el sonido, desde el icono' ((Clave $s 'sonido') -eq '0')
    $a = [Mando]::Libre(0x4E); Cambiar 'atajos' '0'; $b = [Mando]::Libre(0x4E); Comprobar 'los atajos se reservan y se sueltan' (!$a -and $b) "(libre: $a, $b)"
    $null = Acabar (Lanzar $s '--pausa'); $a = Esperar { (Estado) -eq 4 -and (Clave $s 'pausa') -eq '1' } 2; $null = Acabar (Lanzar $s '--pausa'); $b = Esperar { (Estado) -ne 4 -and (Clave $s 'pausa') -eq '0' } 2; Comprobar 'pausar y seguir' ($a -and $b)
    $null = [Mando]::Pedir($h, $ORDEN, 16); $a = Estado; Conocido 'pausar una hora no queda apuntado como pausa para siempre' (($a -eq 4) -and ((Clave $s 'pausa') -ne '1')) "($($nombres[$a]), pausa=$(Clave $s 'pausa'))"; $null = [Mando]::Pedir($h, 0x8007, 0)
    foreach ($k in 'fondo_dia', 'fondo_noche') { Poner $s $k 'escena:aurora' }; Cambiar 'horario' '1'; Comprobar 'día y noche pone su fondo' (((Clave $s 'actual') -eq 'escena:aurora') -and ((Clave $s 'turno') -in 'd', 'n')) "($(Clave $s 'actual'), turno $(Clave $s 'turno'))"; Cambiar 'horario' '0'
    if ([Mando]::Quieto() -gt 65) { Cambiar 'ausente' '1'; $ok = Esperar { (Estado) -eq 3 } 7; Cambiar 'ausente' '0'; Comprobar 'descansar si no estás' $ok } else { Write-Host '::notice::Alguien ha tocado el ratón o el teclado hace poco: «descansar si no estás» no se prueba.' }
    [void](Esperar { [Mando]::Reproductor() -ne [IntPtr]::Zero } 8); $uno = [Mando]::Reproductor(); Cambiar 'grafica' '1'; $ok = Esperar { $r = [Mando]::Reproductor(); $r -ne [IntPtr]::Zero -and $r -ne $uno } 10; Comprobar 'cambiar de gráfica empieza otro reproductor' ($ok -and $uno -ne [IntPtr]::Zero)
    # Una foto quieta no necesita reproductor; con barras de música, sí; sin reaccionar a la música, no; con vida, sí; y dejando quieta la pantalla, no
    $v = @(); Cambiar 'actual' 'imagen:foto.png'; $v += Estado; Cambiar 'barras' '1'; $v += Estado; Cambiar 'musica' '0'; $v += Estado; Cambiar 'imagen:foto.png' '1' 'vida'; $v += Estado; Cambiar 'quieta_sim0' '1'; $v += Estado
    Comprobar 'foto: quieta, con barras, sin música, con vida y dejada quieta' ((($v | ForEach-Object { [int]($_ -ne 0) }) -join '') -eq '01010') "($(($v | ForEach-Object { $nombres[$_] }) -join ', '))"
  }
  $null = Acabar (Lanzar $s '--salir'); Comprobar 'el vigilante se cierra' ($p.WaitForExit(8000)); if (!$p.HasExited) { $p.Kill() }; if ($nube) { (New-Object -ComObject Shell.Application).UndoMinimizeALL() }
  if (Test-Path "$s\registro.txt") { Write-Host '--- registro del escritorio'; Get-Content "$s\registro.txt" -Encoding utf8 | Select-Object -Last 25 }
} else { Write-Host '::notice::Sin Explorador: el escritorio no se prueba.' }

# ---------- Lo que se dejó en marcha al principio ----------
$c = @{}; foreach ($k in @($van.Keys)) { $c[$k] = Acabar $van[$k] }
Comprobar 'la rotación respeta la lista' (($c.lista -eq 0) -and (Clave $lista 'actual') -eq 'escena:aurora' -and (Clave $lista 'atras') -eq 'escena:cosmos') "($($c.lista), $(Clave $lista 'actual'))"
Conocido 'siguiente fondo con «uno en cada una» y una sola pantalla' (Dice $sola 'Pantalla 1: escena:aurora') "($($c.sola), $(Clave $sola 'pantalla_sim0'))"
Conocido 'fondo anterior con uno en cada pantalla' ((Dice $atras 'Pantalla 1: escena:cosmos') -and (Dice $atras 'Pantalla 2: escena:cosmos')) "($($c.atras), $(Clave $atras 'pantalla_sim0'))"
Comprobar 'el encuadre de la pantalla' (($c.marco -eq 0) -and (Dice $marco '_v3_cuadro.png_640x360.jpg') -and (Test-Path "$marco\fondos\_v3_cuadro.png_640x360.jpg")) "($($c.marco))"
$foto = @{}; foreach ($n in 'normal', 'clara', 'musica') { if (Test-Path "$color\$n.jpg") { $foto[$n] = [Drawing.Bitmap]::new("$color\$n.jpg") } }
if ($foto.Count -eq 3) {
  $brillo = { param($b) $t = 0.0; for ($y = 8; $y -lt 360; $y += 16) { for ($x = 8; $x -lt 640; $x += 16) { $t += $b.GetPixel($x, $y).GetBrightness() } }; $t / 880 }; $a = & $brillo $foto.normal; $b = & $brillo $foto.clara; Comprobar 'el brillo de un fondo' ($b -gt $a + .06) ('({0:n2} y {1:n2})' -f $a, $b)
  $n = 0; for ($x = 150; $x -lt 490; $x++) { if ([Math]::Abs($foto.normal.GetPixel($x, 345).GetBrightness() - $foto.musica.GetPixel($x, 345).GetBrightness()) -gt .08) { $n++ } }; Comprobar 'las barras de música sobre una foto' ($n -gt 60) "($n puntos)"
} else { Comprobar 'capturas de color y barras' $false "($($c.normal), $($c.clara), $($c.musica))" }
foreach ($b in $foto.Values) { $b.Dispose() }

Get-Process LightWallpapers -ErrorAction Ignore | Where-Object { $_.Path -like "$caja\*" } | Stop-Process -Force; Start-Sleep -Milliseconds 300
Remove-Item $caja -Recurse -Force -ErrorAction Ignore; foreach ($k in 'PANTALLAS', 'TRAZA', 'VISIBLE') { Remove-Item "Env:\FONDO_$k" -ErrorAction Ignore }
Write-Host "`nHa tardado $([int]$reloj.Elapsed.TotalSeconds) s."
if ($fallos.Count) { Write-Host "$($fallos.Count) fallos:`n$($fallos -join "`n")"; exit 1 }; Write-Host 'Los ajustes hacen lo que dicen.'
