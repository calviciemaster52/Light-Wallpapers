# El ratón de verdad: pulsar y arrastrar. La 6.2 salió con un clic en el lienzo de Light Creator que cerraba el editor y con los deslizadores
# quietos, y ninguna prueba lo vio porque solo se pulsaban botones. Se lanza en la nube después de probar.ps1.
param([string]$Exe = "dist\LightWallpapers.exe")
$ErrorActionPreference = 'Stop'
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Raton {
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr w, uint m, IntPtr a, IntPtr b);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr w, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr w, IntPtr after, int x, int y, int cx, int cy, uint f);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr w, out RECT r);
  public struct RECT { public int L, T, R, B; }
}
'@
$sitio = Join-Path $PSScriptRoot 'sitio_raton'; Remove-Item $sitio -Recurse -Force -ErrorAction Ignore; New-Item "$sitio\fondos" -ItemType Directory | Out-Null
Copy-Item $Exe "$sitio\LightWallpapers.exe"; New-Item "$sitio\config.ini" | Out-Null; $app = "$sitio\LightWallpapers.exe"; $env:FONDO_PRUEBA = '1'; $env:FONDO_VISIBLE = '1'; $env:FONDO_IDIOMA = 'es'
try { Set-DisplayResolution -Width 1920 -Height 1080 -Force -WarningAction Ignore } catch { Write-Host "Pantalla de serie: $_" }
$fallos = [System.Collections.Generic.List[string]]::new()
function Comprobar([string]$que, [bool]$bien, $dato = '') { Write-Host ("{0}  {1} {2}" -f $(if ($bien) { 'bien ' } else { 'FALLO' }), $que, $dato); if (!$bien) { $fallos.Add("$que $dato"); Write-Host "::error::$que $dato" } }
function Abrir([string[]]$con, [string]$clase) {
  $p = Start-Process $app $con -PassThru; $null = $p.Handle; $w = [IntPtr]::Zero; for ($i = 0; $i -lt 200 -and $w -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100; $w = [Raton]::FindWindowW($clase, [NullString]::Value) }
  Start-Sleep 3; [void][Raton]::SetWindowPos($w, [IntPtr](-1), 0, 0, 1280, 720, 0x50); Start-Sleep 2; $r = [Raton+RECT]::new(); [void][Raton]::GetClientRect($w, [ref]$r); @{ p = $p; w = $w; an = $r.R; al = $r.B }
}
function Raton($v, [int]$m, [int]$x, [int]$y, [int]$boton = 0) { [void][Raton]::PostMessageW($v.w, $m, [IntPtr]$boton, [IntPtr](($y -shl 16) -bor $x)); Start-Sleep -Milliseconds 90 }
function Pulsar($v, [int]$x, [int]$y) { Raton $v 0x200 $x $y; Raton $v 0x201 $x $y 1; Raton $v 0x202 $x $y; Start-Sleep -Milliseconds 700 }
function Arrastrar($v, [int]$x, [int]$y, [int]$a, [int]$b) { Raton $v 0x200 $x $y; Raton $v 0x201 $x $y 1; for ($k = 1; $k -le 6; $k++) { Raton $v 0x200 ($x + ($a - $x) * $k / 6) ($y + ($b - $y) * $k / 6) 1 }; Raton $v 0x202 $a $b; Start-Sleep -Milliseconds 700 }
function Cerrar($v) { [void][Raton]::PostMessageW($v.w, 0x10, [IntPtr]::Zero, [IntPtr]::Zero); if (!$v.p.WaitForExit(8000)) { $v.p.Kill(); $v.p.WaitForExit() } }

# Light Creator: pulsar y arrastrar sobre el lienzo, y pasar por las pestañas de los dos lados
$v = Abrir @('--creador', 'idea:2') 'LightCreatorPrueba'; $medio = [int](($v.an) / 2); Write-Host "Ventana del editor: $($v.an) x $($v.al)"
foreach ($q in @(@('pulsar el lienzo', { Pulsar $v $medio 360 }), @('arrastrar en el lienzo', { Arrastrar $v $medio 360 ($medio + 120) 300 }), @('pestañas de la izquierda', { Pulsar $v 200 112; Pulsar $v 66 112 }), @('pestañas de la derecha', { foreach ($d in 55, 160, 265) { Pulsar $v ($v.an - $d) 112 } }))) {
  if ($v.p.HasExited) { Comprobar "Light Creator: $($q[0])" $false '(ya se había cerrado)'; continue }; & $q[1]; Comprobar "Light Creator: $($q[0])" (!$v.p.HasExited) $(if ($v.p.HasExited) { '(salida 0x{0:X8})' -f $v.p.ExitCode })
}
if (!$v.p.HasExited) { Cerrar $v }

# Un modelo con dos texturas: el editor las junta en una. Tiene que verse un cuadrado rojo a la izquierda y otro azul a la derecha
Add-Type -AssemblyName System.Drawing; $salida = Join-Path $PSScriptRoot 'salida'; New-Item $salida -ItemType Directory -Force | Out-Null
$v = Abrir @('--creador', "`"$(Join-Path $PSScriptRoot 'malla\dos.glb')`"") 'LightCreatorPrueba'; Start-Sleep 2
if ($v.p.HasExited) { Comprobar 'modelo con dos texturas' $false '(el editor se ha cerrado)' } else {
  $r = [Raton+RECT]::new(); [void][Raton]::GetWindowRect($v.w, [ref]$r); $b = [Drawing.Bitmap]::new($r.R - $r.L, $r.B - $r.T); $g = [Drawing.Graphics]::FromImage($b); $g.CopyFromScreen($r.L, $r.T, 0, 0, $b.Size); $g.Dispose(); $b.Save("$salida\modelo_dos.png")
  $rn = 0; $rx = 0; $an = 0; $ax = 0; for ($y = 90; $y -lt $b.Height - 70; $y += 6) { for ($x = 270; $x -lt $b.Width - 270; $x += 6) { $c = $b.GetPixel($x, $y); if ($c.R -gt 90 -and $c.R -gt 1.6 * [Math]::Max($c.G, $c.B)) { $rn++; $rx += $x } elseif ($c.B -gt 100 -and $c.B -gt 1.9 * $c.R -and $c.B -gt 1.5 * $c.G) { $an++; $ax += $x } } }; $b.Dispose()
  Comprobar 'modelo con dos texturas' ($rn -gt 60 -and $an -gt 60 -and $rx / $rn -lt $ax / $an) "($rn puntos rojos, $an azules)"; Cerrar $v
}

# La ventana principal: en Personalizar, arrastrar «Acercar» tiene que quedar guardado
$v = Abrir @('--panel') 'LightWallpapersPanelPrueba'; Write-Host "Ventana principal: $($v.an) x $($v.al)"; $hechos = { @(Get-ChildItem "$sitio\fondos" -Filter '_r_*.crea' -ErrorAction Ignore).Count }      # ahí van los cambios de cada fondo
Pulsar $v 363 30; Start-Sleep 2; $antes = & $hechos; Arrastrar $v 1019 301 1180 301; Start-Sleep 1; Comprobar 'la ventana sigue abierta tras arrastrar' (!$v.p.HasExited); if (!$v.p.HasExited) { Cerrar $v }
Comprobar 'el deslizador «Acercar» se arrastra y se guarda' ($antes -eq 0 -and (& $hechos) -eq 1) "($antes, $(& $hechos))"

# El aspecto: cada estilo se pone con un clic, se guarda y se ve. Con «Papel» la ventana es clara de verdad y con «Neón», oscura
Add-Type -AssemblyName System.Drawing; $salida = Join-Path $PSScriptRoot 'salida'; New-Item $salida -ItemType Directory -Force | Out-Null
function Foto($v, [string]$nombre) {
  $r = [Raton+RECT]::new(); [void][Raton]::GetWindowRect($v.w, [ref]$r); $b = [Drawing.Bitmap]::new($r.R - $r.L, $r.B - $r.T); $g = [Drawing.Graphics]::FromImage($b); $g.CopyFromScreen($r.L, $r.T, 0, 0, $b.Size); $g.Dispose(); $b.Save("$salida\$nombre.png")
  $luz = 0; for ($y = 1; $y -lt 20; $y++) { for ($x = 1; $x -lt 20; $x++) { $luz += $b.GetPixel($b.Width * $x / 20, $b.Height * $y / 20).GetBrightness() } }; $b.Dispose(); $luz / 361
}
function Ajuste([string]$k) { $t = [IO.File]::ReadAllText("$sitio\config.ini"); if ($t.Contains([char]0)) { $t = [IO.File]::ReadAllText("$sitio\config.ini", [Text.Encoding]::Unicode) }; [regex]::Match($t, "(?m)^$k=(.*?)\r?$").Groups[1].Value }
$v = Abrir @('--panel') 'LightWallpapersPanelPrueba'; Pulsar $v 563 30; Pulsar $v 150 362; Start-Sleep 1; $luz = @{}
foreach ($e in @(@(1, 'aurora', 9), @(2, 'estrellas', 23), @(5, 'atardecer', 8), @(8, 'chicle', 22), @(3, 'papel', 1), @(4, 'neon', 15))) {
  Pulsar $v (392 + ($e[0] % 5) * 184) (265 + [Math]::Floor($e[0] / 5) * 124); Start-Sleep 2; $luz[$e[1]] = Foto $v "estilo_$($e[1])"; Comprobar "estilo $($e[1])" ((Ajuste 'tema') -eq "$($e[2])" -and !$v.p.HasExited) "(tema $(Ajuste 'tema'), luz $([Math]::Round($luz[$e[1]], 2)))"
  if ($e[1] -in 'papel', 'neon') { foreach ($q in @(@(108, 'inicio'), @(263, 'galeria'), @(363, 'personalizar'))) { Pulsar $v $q[0] 30; Start-Sleep 2; $null = Foto $v "estilo_$($e[1])_$($q[1])" };
    if ($e[1] -eq 'papel') { Pulsar $v 108 30; Start-Sleep 1; Pulsar $v 687 357; Start-Sleep 1; $null = Foto $v 'estilo_rapidos'; Pulsar $v 1085 174; Comprobar 'cambiar de color desde los ajustes rápidos' ((Ajuste 'tema') -eq '10') "(tema $(Ajuste 'tema'))"; Pulsar $v 300 300 }
    Pulsar $v 563 30; Start-Sleep 1 }
}
Comprobar 'claro y oscuro' ($luz['papel'] -gt .6 -and $luz['neon'] -lt .35); for ($i = 0; $i -lt 8; $i++) { Raton $v 0x20A 700 500 (-120 -shl 16) }; Start-Sleep 2; $null = Foto $v 'estilo_ajustes'; Comprobar 'la ventana aguanta todos los estilos' (!$v.p.HasExited); if (!$v.p.HasExited) { Cerrar $v }
Remove-Item $sitio -Recurse -Force -ErrorAction Ignore
if ($fallos.Count) { Write-Host "`n$($fallos.Count) fallos:`n$($fallos -join "`n")"; exit 1 }; Write-Host "`nRatón: todo bien."
