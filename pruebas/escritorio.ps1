# El escritorio de verdad: lo que el vigilante y el reproductor hacen al arrancar y al cambiar cada clave. Necesita el escritorio que se ve y el Explorador,
# y cambia el fondo mientras dura: se lanza en la máquina de GitHub. En un PC en uso hay que pedirlo con -AunqueSeVea.
param([string]$Exe = "dist\LightWallpapers.exe", [switch]$AunqueSeVea)
$ErrorActionPreference = 'Stop'; if (!$env:GITHUB_ACTIONS -and !$AunqueSeVea) { Write-Host 'Esta prueba se ve en tu escritorio. Para lanzarla de todas formas: escritorio.ps1 -AunqueSeVea'; exit 0 }
. "$PSScriptRoot\comun.ps1"; if ($aparte -or !(Get-Process explorer -ErrorAction Ignore)) { Write-Host 'Aquí no hay un escritorio de verdad: no se prueba.'; exit 0 }; Add-Type -AssemblyName System.Windows.Forms
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Mando {
  public delegate bool Cada(IntPtr w, IntPtr l);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindowExW(IntPtr p, IntPtr a, string c, string t);
  [DllImport("user32.dll")] static extern bool EnumWindows(Cada f, IntPtr l);
  [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr w, uint m, IntPtr a, IntPtr b, uint f, uint ms, out IntPtr r);
  [DllImport("user32.dll")] static extern bool RegisterHotKey(IntPtr w, int id, uint mod, uint k);
  [DllImport("user32.dll")] static extern bool UnregisterHotKey(IntPtr w, int id);
  [DllImport("user32.dll")] static extern bool GetLastInputInfo(ref Uso u);
  [DllImport("user32.dll", SetLastError = true)] static extern uint SendInput(uint n, Toque[] t, int cb);
  [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] public static extern bool WritePrivateProfileStringW(string s, string k, string v, string f);
  public struct Uso { public uint cb, t; }
  [StructLayout(LayoutKind.Explicit, Size = 40)] public struct Toque { [FieldOffset(0)] public uint tipo; [FieldOffset(8)] public ushort tecla; [FieldOffset(12)] public uint suelta; [FieldOffset(20)] public uint boton; }      // INPUT de 64 bits
  static bool Dar(params Toque[] t) { return SendInput((uint)t.Length, t, 40) == t.Length; }
  public static bool Clic(int x, int y) { SetCursorPos(x, y); return Dar(new Toque { boton = 2 }, new Toque { boton = 4 }); }
  public static bool Juntas(ushort con, ushort k) { return Dar(new Toque { tipo = 1, tecla = con }, new Toque { tipo = 1, tecla = k }, new Toque { tipo = 1, tecla = k, suelta = 2 }, new Toque { tipo = 1, tecla = con, suelta = 2 }); }
  public static long Pedir(IntPtr w, uint m, long a) { IntPtr r; return SendMessageTimeoutW(w, m, new IntPtr(a), IntPtr.Zero, 2, 5000, out r) == IntPtr.Zero ? -1 : r.ToInt64(); }
  public static IntPtr Reproductor() { IntPtr v = IntPtr.Zero; EnumWindows((w, l) => { v = FindWindowExW(w, IntPtr.Zero, "LightWallpapersPlayer", null); return v == IntPtr.Zero; }, IntPtr.Zero); return v; }
  public static bool Libre(uint k) { bool ok = RegisterHotKey(IntPtr.Zero, 77, 9, k); if (ok) UnregisterHotKey(IntPtr.Zero, 77); return ok; }      // Win+Alt+tecla
  public static double Quieto() { var u = new Uso(); u.cb = 8; u.t = 0; GetLastInputInfo(ref u); return unchecked((uint)Environment.TickCount - u.t) / 1000.0; }
}
'@
$RELEE = 0x8002; $ESTADO = 0x8004; $CUENTA = 0x8006; $RETOCA = 0x800A; $ORDEN = 0x111      # los avisos de common.h, desde WM_APP (0x8000)
$env:FONDO_TRAZA = '1'; $env:FONDO_PANTALLAS = '0,0,640,360,60'; $Exe = (Resolve-Path $Exe).Path; $caja = Join-Path $PSScriptRoot 'sitio_escritorio'; Remove-Item $caja -Recurse -Force -ErrorAction Ignore
function Caso([string]$nombre, [string]$ini) { Sitio "$caja\$nombre" $ini; "$caja\$nombre" }
function Poner([string]$d, [string]$k, [string]$v, [string]$seccion = 'fondo') { [void][Mando]::WritePrivateProfileStringW($seccion, $k, $v, "$d\config.ini") }
function Lanzar([string]$d, [string[]]$con) { $p = Start-Process "$d\LightWallpapers.exe" $con -PassThru; $null = $p.Handle; $p }
function Acabar($p, [int]$segundos = 30) { if (!$p.WaitForExit($segundos * 1000)) { $p.Kill(); return 'sin respuesta' }; $p.ExitCode }
function Pintar([string]$f, [int]$an, [int]$al) {
  $b = [Drawing.Bitmap]::new($an, $al); $g = [Drawing.Graphics]::FromImage($b); $q = [Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Point]::new(0, 0), [Drawing.Point]::new($an, $al), [Drawing.Color]::DarkSlateBlue, [Drawing.Color]::Orange)
  $g.FillRectangle($q, 0, 0, $an, $al); $q.Dispose(); $g.Dispose(); $b.Save($f); $b.Dispose()
}

$s = Caso 'escritorio' 'actual=escena:ondas;atajos=1;fps=60'; Pintar "$s\fondos\foto.png" 1280 720; (New-Object -ComObject Shell.Application).MinimizeAll()
$p = Lanzar $s '--silencio'; $h = Ventana 'LightWallpapersHostPrueba'; $nombres = 'imagen fija', 'animado', 'tapado', 'dormido', 'en pausa', 'fallo', 'batería', 'por un programa'
function Estado { [int][Mando]::Pedir($h, $ESTADO, 0) }
function Cambiar([string]$k, [string]$v, [string]$seccion = 'fondo') { Poner $s $k $v $seccion; $null = [Mando]::Pedir($h, $RELEE, 0) }
function Ritmo { $r = [Mando]::Reproductor(); $a = [Mando]::Pedir($r, $CUENTA, 0); $t = [Diagnostics.Stopwatch]::StartNew(); Start-Sleep -Milliseconds 1300; ([Mando]::Pedir($r, $CUENTA, 0) - $a) / $t.Elapsed.TotalSeconds }
$ya = Esperar { Dice $s 'primera imagen' } 20; Comprobar 'el fondo arranca' ($ya -and [Mando]::Reproductor() -ne $NADA)
$b = [Windows.Forms.SystemInformation]::VirtualScreen; $f = [Drawing.Bitmap]::new($b.Width, $b.Height); $g = [Drawing.Graphics]::FromImage($f); $g.CopyFromScreen($b.Location, [Drawing.Point]::Empty, $b.Size); $g.Dispose(); $f.Save("$salida\escritorio.png"); Comprobar 'el fondo se ve en el escritorio' ((Colores $f) -gt 6); $f.Dispose()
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
  $null = [Mando]::Pedir($h, $ORDEN, 16); $a = Estado; Comprobar 'pausar una hora no queda apuntado como pausa para siempre' (($a -eq 4) -and ((Clave $s 'pausa') -ne '1')) "($($nombres[$a]), pausa=$(Clave $s 'pausa'))"; $null = [Mando]::Pedir($h, 0x8007, 0)
  foreach ($k in 'fondo_dia', 'fondo_noche') { Poner $s $k 'escena:aurora' }; Cambiar 'horario' '1'; Comprobar 'día y noche pone su fondo' (((Clave $s 'actual') -eq 'escena:aurora') -and ((Clave $s 'turno') -in 'd', 'n')) "($(Clave $s 'actual'), turno $(Clave $s 'turno'))"; Cambiar 'horario' '0'
  if ([Mando]::Quieto() -gt 65) { Cambiar 'ausente' '1'; $ok = Esperar { (Estado) -eq 3 } 7; Cambiar 'ausente' '0'; Comprobar 'descansar si no estás' $ok } else { Write-Host '::notice::Alguien ha tocado el ratón o el teclado hace poco: «descansar si no estás» no se prueba.' }
  [void](Esperar { [Mando]::Reproductor() -ne $NADA } 8); $uno = [Mando]::Reproductor(); Cambiar 'grafica' '1'; $ok = Esperar { $r = [Mando]::Reproductor(); $r -ne $NADA -and $r -ne $uno } 10; Comprobar 'cambiar de gráfica empieza otro reproductor' ($ok -and $uno -ne $NADA)
  # Una foto quieta no necesita reproductor; con barras de música, sí; sin reaccionar a la música, no; con vida, sí; y dejando quieta la pantalla, no
  $v = @(); Cambiar 'actual' 'imagen:foto.png'; $v += Estado; Cambiar 'barras' '1'; $v += Estado; Cambiar 'musica' '0'; $v += Estado; Cambiar 'imagen:foto.png' '1' 'vida'; $v += Estado; Cambiar 'quieta_sim0' '1'; $v += Estado
  Comprobar 'foto: quieta, con barras, sin música, con vida y dejada quieta' ((($v | ForEach-Object { [int]($_ -ne 0) }) -join '') -eq '01010') "($(($v | ForEach-Object { $nombres[$_] }) -join ', '))"
}
$null = Acabar (Lanzar $s '--salir'); Comprobar 'el vigilante se cierra' ($p.WaitForExit(8000)); if (!$p.HasExited) { $p.Kill() }
if (Test-Path "$s\registro.txt") { Write-Host '--- registro del escritorio'; Get-Content "$s\registro.txt" -Encoding utf8 | Select-Object -Last 25 }

# El ratón y el teclado de verdad, que esperan su turno en la cola de Windows: con una gráfica lenta y una vista en directo no llegaban nunca. Las demás
# pruebas mandan los avisos derechos a la ventana y no lo verían.
$m = Caso 'manos' 'actual=escena:ondas'; $v = Abrir $m '--panel'; $w = $v.w; $q = Buscar $w 'Crear' 10
if ($q) {
  $r = $q.e.Cached.BoundingRectangle; $dado = [Mando]::Clic($r.X + $r.Width / 2, $r.Y + $r.Height / 2); $ok = Sale $w '*Abrir Light Creator*' 3
  Comprobar 'el ratón de verdad abre Crear' ($dado -and $ok) $leido
  if ([Mando]::GetForegroundWindow() -eq $w) { $t = [Diagnostics.Stopwatch]::StartNew(); $null = [Mando]::Juntas(0x11, 0x33); $ok = Sale $w '*los de la casa*' 3; Comprobar 'con Crear recién abierto, Ctrl+3 lleva a la Galería' $ok ('({0:n1} s)' -f $t.Elapsed.TotalSeconds) }
  else { Comprobar 'la ventana pulsada pasa delante' $false }
} else { Comprobar 'la ventana enseña «Crear»' $false (Textos $w) }
$null = Foto $w 'escritorio_manos'; Comprobar 'la ventana se cierra' (Cerrar $v)

Get-Process LightWallpapers -ErrorAction Ignore | Where-Object { $_.Path -like "$caja\*" } | Stop-Process -Force; Start-Sleep -Milliseconds 300
Remove-Item $caja -Recurse -Force -ErrorAction Ignore; Terminar 'El escritorio hace lo que debe.'
