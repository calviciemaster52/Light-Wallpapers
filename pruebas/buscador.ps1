# El buscador («¿Qué quieres hacer?») y las guías, usados como los usa una persona: se abre, se escribe y se mira que haya pasado de verdad.
# Las fotos quedan en pruebas\salida. Se lanza en la nube después de probar.ps1; qué frase lleva a cada orden se prueba aparte, en pruebas\entender.
param([string]$Exe = "dist\LightWallpapers.exe", [ValidateSet('ventana', 'creador')] [string]$Parte = 'ventana')      # «creador» la lanza selector.ps1
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing, UIAutomationClient, UIAutomationTypes
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Busca {
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr w, uint m, IntPtr a, IntPtr b);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr w, IntPtr after, int x, int y, int cx, int cy, uint f);
}
'@
$salida = Join-Path $PSScriptRoot 'salida'; $sitio = Join-Path $PSScriptRoot 'sitio_buscador'; Remove-Item $sitio -Recurse -Force -ErrorAction Ignore; New-Item $salida, "$sitio\fondos" -ItemType Directory -Force | Out-Null
Copy-Item $Exe "$sitio\LightWallpapers.exe"; New-Item "$sitio\config.ini" | Out-Null; $app = "$sitio\LightWallpapers.exe"; $env:FONDO_PRUEBA = '1'; $env:FONDO_VISIBLE = '1'; $env:FONDO_IDIOMA = 'es'
try { Set-DisplayResolution -Width 1920 -Height 1080 -Force -WarningAction Ignore } catch { Write-Host "Pantalla de serie: $_" }
$fallos = [System.Collections.Generic.List[string]]::new()
function Comprobar([string]$que, [bool]$bien, $dato = '') { Write-Host ("{0}  {1} {2}" -f $(if ($bien) { 'bien ' } else { 'FALLO' }), $que, $dato); if (!$bien) { $fallos.Add("$que $dato"); Write-Host "::error::$que $dato" } }
function Mandar([int]$m, [int]$a, [int]$b = 0) { [void][Busca]::PostMessageW($w, $m, [IntPtr]$a, [IntPtr]$b); Start-Sleep -Milliseconds 40 }
function Tecla([int]$k) { Mandar 0x100 $k; Start-Sleep -Milliseconds 350 }
function Pulsar([int]$x, [int]$y) { foreach ($m in 0x200, 0x201, 0x202) { Mandar $m 0 (($y -shl 16) -bor $x) }; Start-Sleep -Milliseconds 900 }
function Foto([string]$n) { Start-Sleep -Milliseconds 700; $b = [Drawing.Bitmap]::new(1280, 720); $g = [Drawing.Graphics]::FromImage($b); $g.CopyFromScreen(0, 0, 0, 0, $b.Size); $g.Dispose(); $b.Save("$salida\$n.png"); $b.Dispose() }
function Ajuste([string]$k) { $m = Select-String -Path "$sitio\config.ini" -Pattern "^$k=(.*)$" -Encoding unicode | Select-Object -First 1; if ($m) { $m.Matches[0].Groups[1].Value } else { '' } }
function Queda([string]$k, [string]$v) { for ($i = 0; $i -lt 30 -and (Ajuste $k) -ne $v; $i++) { Start-Sleep -Milliseconds 200 }; (Ajuste $k) -eq $v }      # una máquina sin gráfica tarda en atender cada tecla
$deGolpe = [Windows.Automation.CacheRequest]::new(); $deGolpe.Add([Windows.Automation.AutomationElement]::NameProperty)      # todos los nombres en una sola pregunta: de uno en uno tardaba minutos
function Ver { $pide = $deGolpe.Activate(); try { @($raiz.FindAll('Children', [Windows.Automation.Condition]::TrueCondition)) } finally { $pide.Dispose() } }
function Textos { @(Ver | ForEach-Object { $_.Cached.Name }) -join ' | ' }
function Pedir([string]$t) { Pulsar 1000 30; foreach ($c in $t.ToCharArray()) { Mandar 0x102 ([int]$c) }; Start-Sleep -Milliseconds 400 }      # abre el buscador con el ratón y escribe

function Boton([string]$n) { for ($i = 0; $i -lt 8; $i++) { $e = Ver | Where-Object { $_.Cached.Name -eq $n } | Select-Object -First 1; if ($e) { try { $e.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke(); Start-Sleep -Milliseconds 1200; return $true } catch { } }; Start-Sleep -Milliseconds 500 }; Write-Host "No aparece «$n»: $(Textos)"; $false }
if ($Parte -eq 'ventana') {
$p = Start-Process $app '--panel' -PassThru; $null = $p.Handle; $w = [IntPtr]::Zero; for ($i = 0; $i -lt 200 -and $w -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100; $w = [Busca]::FindWindowW('LightWallpapersPanelPrueba', [NullString]::Value) }
Start-Sleep 3; [void][Busca]::SetWindowPos($w, [IntPtr](-1), 0, 0, 1280, 720, 0x50); Start-Sleep 3; $raiz = [Windows.Automation.AutomationElement]::FromHandle($w); $null = Textos; Start-Sleep 1

Pulsar 1000 30; Foto 'buscador_1abierto'; $t = Textos; Comprobar 'el buscador se abre con sugerencias' ($t -like '*Sorpréndeme*' -and $t -like '*Poner un vídeo*') $t
Tecla 27; Comprobar 'Escape cierra el buscador y no la ventana' (!$p.HasExited -and (Textos) -notlike '*Sorpréndeme*')
Pedir 'quita el sonido'; Foto 'buscador_2frase'; Tecla 27
Pedir 'volumne al 30%'; Foto 'buscador_3volumen'; Tecla 13; Comprobar 'volumen con una errata' (Queda 'volumen' '30') (Ajuste 'volumen')
Pedir 'cambiar cada 15 minutos'; Tecla 13; Comprobar 'cambiar cada 15 minutos' (Queda 'rotar' '15') (Ajuste 'rotar')
Pedir 'gasta mucho'; Tecla 13; Comprobar 'modo ahorro' (Queda 'fps' '24') (Ajuste 'fps')
Pedir '60 fps'; Tecla 13; Comprobar '60 fps' (Queda 'fps' '60') (Ajuste 'fps')
Pedir 'añadir con clic derecho'; Tecla 27      # un interruptor: aquí solo se mira, no se toca Windows
Pedir 'papel recortado'; Foto 'buscador_4fondo'; Tecla 13; Start-Sleep 3; Comprobar 'poner un fondo por su nombre' (Test-Path "$sitio\fondos\Papel recortado.crea")
Pedir 'poner nieve encima'; Foto 'buscador_5encima'; Tecla 27
Pedir 'xqzw'; $t = Textos; Comprobar 'sin resultados, ofrece la galería' ($t -like '*en la Galería*') $t; Tecla 27

# La guía del primer fondo: no deja pulsar fuera por error, avanza al pulsar lo iluminado y se puede terminar
Pulsar 563 30; Start-Sleep 1; Tecla 112; Foto 'guia_0lista'; Tecla 13; Start-Sleep 1; Foto 'guia_1galeria'; $t = Textos; Comprobar 'la guía señala la galería' ($t -like '*Pulsa «Galería»*') $t
Pulsar 478 30; Comprobar 'fuera de la luz no se pulsa' ((Textos) -like '*Pulsa «Galería»*')
Pulsar 263 30; Start-Sleep 3; Foto 'guia_2elegir'; $t = Textos; Comprobar 'la guía avanza al pulsar el botón' ($t -like '*el que más te guste*') $t
for ($i = 0; $i -lt 4; $i++) { Mandar 0x20A (-120 -shl 16) ((400 -shl 16) -bor 400) }; Start-Sleep 2; Pulsar 160 480; Start-Sleep 4; Foto 'guia_3puesto'; $t = Textos; Comprobar 'la guía ve que ya hay fondo nuevo' ($t -like '*Pulsa «Inicio»*') $t
Pulsar 108 30; Start-Sleep 2; Foto 'guia_4fin'; $t = Textos; Comprobar 'la guía termina' ($t -like '*Terminar*') $t; Tecla 27; Comprobar 'Escape cierra la guía y no la ventana' (!$p.HasExited -and (Ajuste 'guiado') -eq '1')

Comprobar 'la ventana sigue abierta' (!$p.HasExited); [void][Busca]::PostMessageW($w, 0x10, [IntPtr]::Zero, [IntPtr]::Zero); if (!$p.WaitForExit(8000)) { $p.Kill(); Comprobar 'la ventana se cierra' $false }
} else {
# Light Creator: el selector de figuras y una guía, pulsando cada botón por su nombre, como haría un lector de pantalla
$p = Start-Process $app @('--creador', 'idea:2') -PassThru; $null = $p.Handle; $w = [IntPtr]::Zero; for ($i = 0; $i -lt 200 -and $w -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100; $w = [Busca]::FindWindowW('LightCreatorPrueba', [NullString]::Value) }
Start-Sleep 6; [void][Busca]::SetWindowPos($w, [IntPtr](-1), 0, 0, 1280, 720, 0x50); Start-Sleep 3; $raiz = [Windows.Automation.AutomationElement]::FromHandle($w); $null = Textos; Start-Sleep 1
Comprobar 'abrir el selector de figuras' ((Boton 'Añadir') -and (Boton 'Elegir figura o mundo')); Start-Sleep 4; Foto 'selector_1todo'
$null = Boton 'Buscar: bosque, espacio, joya…'; foreach ($c in 'bosqe'.ToCharArray()) { Mandar 0x102 ([int]$c) }; Start-Sleep 2; Foto 'selector_2busca'; $t = Textos; Comprobar 'buscar una figura con una errata' ($t -like '*Pino*' -and $t -notlike '*Engranaje*') $t; Tecla 13
Comprobar 'elegir figura, material y color' ((Boton 'Pino') -and (Boton 'Oro')); Start-Sleep 2; Foto 'selector_3oro'
Comprobar 'añadir la figura' ((Boton 'Añadir al fondo') -and (Boton 'Capas') -and ((Textos) -like '*Pino*')); Foto 'selector_4puesta'
Comprobar 'abrir una guía en Light Creator' ((Boton 'Ayuda') -and (Boton 'Guías paso a paso') -and (Boton 'Tu primera creación')); Start-Sleep 1; Foto 'guia_5creador'; Comprobar 'la guía señala «Añadir»' ((Textos) -like '*Pulsa «Añadir»*')
$null = Boton 'Añadir'; Foto 'guia_6lista'; Comprobar 'la guía avanza en Light Creator' ((Textos) -like '*Pulsa cualquier cosa de la lista*'); Tecla 27; Comprobar 'Light Creator sigue abierto' (!$p.HasExited); if (!$p.HasExited) { $p.Kill(); $p.WaitForExit() }
}
Get-Process LightWallpapers -ErrorAction Ignore | Where-Object Path -eq $app | Stop-Process -Force; Start-Sleep 1; Remove-Item $sitio -Recurse -Force -ErrorAction Ignore
if ($fallos.Count) { Write-Host "`n$($fallos.Count) fallos:`n$($fallos -join "`n")"; exit 1 }; Write-Host "`nBuscador y guías: todo bien."
