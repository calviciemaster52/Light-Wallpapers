# Lo que comparten las pruebas de ventanas: buscar un botón por su nombre, pulsarlo con el ratón y fotografiar la ventana. Se carga con «. comun.ps1».
# Nada de esto mueve el ratón de nadie ni mira la pantalla: los mensajes y las fotos van a la ventana, así que sirve también en el escritorio aparte.
Add-Type -AssemblyName System.Drawing, UIAutomationClient, UIAutomationTypes
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Mano {
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr w, uint m, IntPtr a, IntPtr b);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr w, IntPtr after, int x, int y, int cx, int cy, uint f);
  [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr w, out Caja r);
  [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr w, out Caja r);
  [DllImport("user32.dll")] static extern bool ScreenToClient(IntPtr w, ref Punto p);
  [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr w, IntPtr dc, uint f);
  public struct Caja { public int L, T, R, B; } public struct Punto { public int X, Y; }
  public static int[] Medida(IntPtr w, bool dentro) { Caja r; if (dentro) GetClientRect(w, out r); else GetWindowRect(w, out r); return new[] { r.R - r.L, r.B - r.T }; }
  public static int[] Dentro(IntPtr w, double x, double y) { var p = new Punto { X = (int)x, Y = (int)y }; ScreenToClient(w, ref p); return new[] { p.X, p.Y }; }
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr w, out uint p);
  [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
  [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool on);
  [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] k);
  [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] k);
  [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr w, uint m, IntPtr a, IntPtr b, uint f, uint ms, out IntPtr r);
  // Una tecla con Ctrl, Mayús o Alt puestas: solo lo nota esa ventana, no el teclado de quien esté usando el PC.
  public static bool Juntas(IntPtr w, int tecla, int[] con) {
    uint p, suyo = GetWindowThreadProcessId(w, out p), mio = GetCurrentThreadId(); if (!AttachThreadInput(mio, suyo, true)) return false;
    try { var antes = new byte[256]; GetKeyboardState(antes); var k = new byte[256]; foreach (var c in con) k[c] = 0x80; if (!SetKeyboardState(k)) return false; IntPtr r; var bien = SendMessageTimeoutW(w, 0x100, (IntPtr)tecla, IntPtr.Zero, 2, 5000, out r) != IntPtr.Zero; SetKeyboardState(antes); return bien; }
    finally { AttachThreadInput(mio, suyo, false); }
  }
  public static bool Copiar(IntPtr w, IntPtr dc) { return PrintWindow(w, dc, 2); }      // 2: también lo que dibuja la gráfica
}
'@
$env:FONDO_PRUEBA = '1'; $env:FONDO_VISIBLE = '1'; $env:FONDO_IDIOMA = 'es'; $PANEL = 'LightWallpapersPanelPrueba'; $CREADOR = 'LightCreatorPrueba'; $NADA = [IntPtr]::Zero; $aparte = [bool]$env:FONDO_APARTE
$salida = Join-Path $PSScriptRoot 'salida'; New-Item $salida -ItemType Directory -Force | Out-Null; $fallos = [System.Collections.Generic.List[string]]::new()
if ($env:GITHUB_ACTIONS -and !$aparte) { try { Set-DisplayResolution -Width 1920 -Height 1080 -Force -WarningAction Ignore } catch { } }      # solo existe en Windows Server

function Comprobar([string]$que, [bool]$bien, $dato = '') { Write-Host ("{0}  {1} {2}" -f $(if ($bien) { 'bien ' } else { 'FALLO' }), $que, $dato); if (!$bien) { $fallos.Add("$que $dato"); if ($env:GITHUB_ACTIONS) { Write-Host "::error::$que $dato" } } }
function Esperar([scriptblock]$que, [double]$segundos = 5) { $t = [Diagnostics.Stopwatch]::StartNew(); do { if (& $que) { return $true }; Start-Sleep -Milliseconds 100 } while ($t.Elapsed.TotalSeconds -lt $segundos); $false }
function Terminar([string]$bien) { if ($fallos.Count) { Write-Host "`n$($fallos.Count) fallos:`n$($fallos -join "`n")"; exit 1 }; Write-Host "`n$bien"; exit 0 }

# Una carpeta con el programa y su config.ini al lado: así es portátil y no toca los datos de nadie
function Sitio([string]$d, [string]$ini = '') {
  Remove-Item $d -Recurse -Force -ErrorAction Ignore; New-Item "$d\fondos" -ItemType Directory -Force | Out-Null; Copy-Item $Exe "$d\LightWallpapers.exe"
  [IO.File]::WriteAllText("$d\config.ini", "[fondo]`r`n" + ($ini -replace ';', "`r`n") + "`r`n", [Text.Encoding]::Unicode)
}
# Se lee dejando escribir a los demás: si no, el programa se encontraría el archivo cerrado y perdería el cambio.
function Clave([string]$d, [string]$k, [string]$seccion = 'fondo') {
  $t = ''; for ($i = 0; $i -lt 20; $i++) { try { $s = [IO.FileStream]::new("$d\config.ini", [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite); $l = [IO.StreamReader]::new($s, [Text.Encoding]::Unicode); $t = $l.ReadToEnd(); $l.Dispose(); break } catch { Start-Sleep -Milliseconds 25 } }
  $en = $false; foreach ($x in $t -split "`r?`n") { if ($x -match '^\[(.*)\]') { $en = $Matches[1] -eq $seccion } elseif ($en -and $x.StartsWith("$k=", [StringComparison]::OrdinalIgnoreCase)) { return $x.Substring($k.Length + 1) } }; ''
}
function Dice([string]$d, [string]$que) { try { (Test-Path "$d\registro.txt") -and (Select-String -Path "$d\registro.txt" -SimpleMatch $que -Encoding utf8 -Quiet) } catch { $false } }      # si lo están escribiendo, a la siguiente

function Mandar([IntPtr]$w, [int]$m, [int]$a = 0, [int]$b = 0) { [void][Mano]::PostMessageW($w, $m, [IntPtr]$a, [IntPtr]$b); Start-Sleep -Milliseconds 30 }
function Tecla([IntPtr]$w, [int]$k) { Mandar $w 0x100 $k; Start-Sleep -Milliseconds 300 }
function Juntas([IntPtr]$w, [int]$k, [int[]]$con = @(0x11)) { if (![Mano]::Juntas($w, $k, $con)) { Write-Host "No llegó la tecla $k" }; Start-Sleep -Milliseconds 300 }      # por defecto, con Ctrl
function Escribir([IntPtr]$w, [string]$t) { foreach ($c in $t.ToCharArray()) { Mandar $w 0x102 ([int]$c) }; Start-Sleep -Milliseconds 300 }
function Raton([IntPtr]$w, [int]$m, [int]$x, [int]$y, [int]$boton = 0) { [void][Mano]::PostMessageW($w, $m, [IntPtr]$boton, [IntPtr](($y -shl 16) -bor ($x -band 0xFFFF))); Start-Sleep -Milliseconds 60 }
function Punto([IntPtr]$w, [int]$x, [int]$y) { Raton $w 0x200 $x $y; Raton $w 0x201 $x $y 1; Raton $w 0x202 $x $y; Start-Sleep -Milliseconds 250 }
function Arrastrar([IntPtr]$w, [int]$x, [int]$y, [int]$a, [int]$b) { Raton $w 0x200 $x $y; Raton $w 0x201 $x $y 1; for ($k = 1; $k -le 6; $k++) { Raton $w 0x200 ($x + ($a - $x) * $k / 6) ($y + ($b - $y) * $k / 6) 1 }; Raton $w 0x202 $a $b; Start-Sleep -Milliseconds 300 }
function Rueda([IntPtr]$w, [int]$pasos = 1) { for ($i = 0; $i -lt $pasos; $i++) { Mandar $w 0x20A (-120 -shl 16) ((400 -shl 16) -bor 700) } }

# Lo que hay en la ventana, como lo oye un lector de pantalla y en una sola pregunta (de uno en uno tardaría minutos)
$deGolpe = [Windows.Automation.CacheRequest]::new(); foreach ($q in 'NameProperty', 'BoundingRectangleProperty', 'ControlTypeProperty') { $deGolpe.Add([Windows.Automation.AutomationElement]::$q) }
function Ver([IntPtr]$w) { try { $r = [Windows.Automation.AutomationElement]::FromHandle($w); $pide = $deGolpe.Activate(); try { @($r.FindAll('Children', [Windows.Automation.Condition]::TrueCondition)) } finally { $pide.Dispose() } } catch { @() } }
function Textos([IntPtr]$w) { @(Ver $w | ForEach-Object { $_.Cached.Name }) -join ' | ' }
function Sale([IntPtr]$w, [string]$como, [double]$segundos = 6) { $script:leido = ''; Esperar { $script:leido = Textos $w; $script:leido -like $como } $segundos }
# Un botón por su nombre: el exacto si está; si no, el primero que encaje. Devuelve dónde queda dentro de la ventana.
function Buscar([IntPtr]$w, [string]$nombre, [double]$segundos = 5) {
  $script:hallado = $null; $null = Esperar {
    $v = @(Ver $w | Where-Object { $_.Cached.ControlType -ne [Windows.Automation.ControlType]::Text }); $e = $v | Where-Object { $_.Cached.Name -eq $nombre } | Select-Object -First 1; if (!$e) { $e = $v | Where-Object { $_.Cached.Name -like $nombre -or $_.Cached.Name -like "$nombre,*" } | Select-Object -First 1 }
    if ($e) { $r = $e.Cached.BoundingRectangle; $p = [Mano]::Dentro($w, $r.X, $r.Y); $script:hallado = @{ n = $e.Cached.Name; e = $e; x = $p[0]; y = $p[1]; an = [int]$r.Width; al = [int]$r.Height } }; [bool]$e } $segundos; $script:hallado
}
function Pulsar([IntPtr]$w, [string]$nombre, [double]$segundos = 5) {      # con el ratón y en el centro, como una persona
  $q = Buscar $w $nombre $segundos; if (!$q) { Write-Host "No aparece «$nombre». Se ve: $(Textos $w)"; return $false }; Punto $w ($q.x + $q.an / 2) ($q.y + $q.al / 2); $true
}

function Ventana([string]$clase, [int]$segundos = 20) { $script:vista = $NADA; $null = Esperar { $script:vista = [Mano]::FindWindowW($clase, [NullString]::Value); $script:vista -ne $NADA } $segundos; $script:vista }
# Abre el programa, pone la ventana siempre a la misma medida y espera a que se lean sus botones
function Abrir([string]$d, [string[]]$con, [string]$clase = $PANEL) {
  $p = Start-Process "$d\LightWallpapers.exe" $con -PassThru; $null = $p.Handle; $w = Ventana $clase
  if ($w -ne $NADA) { [void][Mano]::SetWindowPos($w, [IntPtr](-1), 0, 0, 1280, 720, 0x50); $null = Esperar { @(Ver $w).Count -gt 5 } 20; Start-Sleep -Milliseconds 600 }; $m = [Mano]::Medida($w, $true); @{ p = $p; w = $w; an = $m[0]; al = $m[1] }
}
function Cerrar($v) { if ($v.p.HasExited) { return $false }; [void][Mano]::PostMessageW($v.w, 0x10, $NADA, $NADA); if ($v.p.WaitForExit(8000)) { return $true }; $v.p.Kill(); $v.p.WaitForExit(); $false }

function Retrato([IntPtr]$w) { $m = [Mano]::Medida($w, $false); if ($m[0] -le 0) { return $null }; $b = [Drawing.Bitmap]::new($m[0], $m[1]); $g = [Drawing.Graphics]::FromImage($b); $dc = $g.GetHdc(); [void][Mano]::Copiar($w, $dc); $g.ReleaseHdc($dc); $g.Dispose(); $b }
function Luz($b) { $luz = 0; for ($y = 1; $y -lt 20; $y++) { for ($x = 1; $x -lt 20; $x++) { $luz += $b.GetPixel($b.Width * $x / 20, $b.Height * $y / 20).GetBrightness() } }; $luz / 361 }
# Una imagen vale si no es de un solo color. La foto devuelve la luz media, y -1 si ha salido lisa.
function Colores($b) { $v = @{}; for ($y = 1; $y -lt 24; $y++) { for ($x = 1; $x -lt 24; $x++) { $v[$b.GetPixel($b.Width * $x / 24, $b.Height * $y / 24).ToArgb()] = 1 } }; $v.Count }
function Foto([IntPtr]$w, [string]$nombre, [int]$espera = 500) { Start-Sleep -Milliseconds $espera; $b = Retrato $w; if (!$b) { return -1 }; $b.Save("$salida\$nombre.png"); $luz = if ((Colores $b) -gt 6) { Luz $b } else { -1 }; $b.Dispose(); $luz }
