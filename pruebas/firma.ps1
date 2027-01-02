# La firma de las versiones, con una clave de usar y tirar: buena, de otra versión, de otro archivo, de otra clave, estropeada y ausente.
# También firma con firmar.py, el que usa la publicación, para que los dos lados se entiendan. Se lanza en la nube.
param([string]$Exe = "dist\LightWallpapers.exe")
$ErrorActionPreference = 'Stop'; $fallos = [System.Collections.Generic.List[string]]::new()
function Comprobar([string]$que, [bool]$bien, $dato = '') { Write-Host ("{0}  {1} {2}" -f $(if ($bien) { 'bien ' } else { 'FALLO' }), $que, $dato); if (!$bien) { $fallos.Add("$que $dato"); Write-Host "::error::$que $dato" } }
$sitio = Join-Path $PSScriptRoot 'sitio_firma'; Remove-Item $sitio -Recurse -Force -ErrorAction Ignore; New-Item $sitio -ItemType Directory | Out-Null; $exe_ = (Resolve-Path $Exe).Path
function Hex($b) { -join ($b | ForEach-Object { $_.ToString('x2') }) }
function Clave { $k = [Security.Cryptography.ECDsa]::Create([Security.Cryptography.ECCurve]::CreateFromFriendlyName('nistP256')); $p = $k.ExportParameters($true); @{ k = $k; publica = (Hex $p.Q.X) + (Hex $p.Q.Y); toda = (Hex $p.D) + (Hex $p.Q.X) + (Hex $p.Q.Y) } }
function Firmar($c, [string]$version, [string]$archivo) { $h = (Get-FileHash $archivo -Algorithm SHA256).Hash.ToLower(); Hex $c.k.SignData([Text.Encoding]::UTF8.GetBytes("Light Wallpapers`n$version`n$h`n"), [Security.Cryptography.HashAlgorithmName]::SHA256) }
function Mirar([string]$archivo, [string]$firma, [string]$version, [string]$publica) { $p = Start-Process $exe_ @('--firma', "`"$archivo`"", "`"$firma`"", $version, $publica) -PassThru; $null = $p.Handle; if (!$p.WaitForExit(20000)) { $p.Kill(); return 'sin respuesta' }; $p.ExitCode }
$a = Clave; $b = Clave; [IO.File]::WriteAllBytes("$sitio\uno.zip", [byte[]](1..200)); [IO.File]::WriteAllBytes("$sitio\dos.zip", [byte[]](2..201)); $f = "$sitio\uno.zip.firma"
$buena = Firmar $a '7.2' "$sitio\uno.zip"; $mala = $(if ($buena[9] -eq '0') { '1' } else { '0' }); $mala = $buena.Remove(9, 1).Insert(9, $mala)
foreach ($q in @(@('firma buena', $buena, 'uno', '7.2', $a.publica, 0), @('de otra versión', $buena, 'uno', '7.3', $a.publica, 1), @('de otro archivo', $buena, 'dos', '7.2', $a.publica, 1), @('de otra clave', (Firmar $b '7.2' "$sitio\uno.zip"), 'uno', '7.2', $a.publica, 1), @('estropeada', $mala, 'uno', '7.2', $a.publica, 1), @('a medias', $buena.Substring(0, 60), 'uno', '7.2', $a.publica, 1), @('que no son cifras', ('zz' * 64), 'uno', '7.2', $a.publica, 1), @('con una clave pública que no vale', $buena, 'uno', '7.2', ('00' * 64), 1), @('vacía', '', 'uno', '7.2', $a.publica, 2))) {
  [IO.File]::WriteAllText($f, $q[1]); $c = Mirar "$sitio\$($q[2]).zip" $f $q[3] $q[4]; Comprobar "firma: $($q[0])" ($c -eq $q[5]) "($c)"
}
Remove-Item $f; $c = Mirar "$sitio\uno.zip" $f '7.2' $a.publica; Comprobar 'sin archivo de firma' ($c -eq 2) "($c)"
# Lo mismo, firmado como lo hace la publicación; y con una clave que no es la del programa no publica
$env:PATH += ';C:\Program Files\Git\usr\bin'; $codigo = (Get-Content "$PSScriptRoot\..\src\firma.cpp" -Raw -Encoding utf8) -replace 'kSigner\[\] = "[0-9a-fA-F]*"', "kSigner[] = `"$($a.publica)`""; [IO.File]::WriteAllText("$sitio\firma.cpp", $codigo)
foreach ($q in @(@('la publicación firma', $a.toda, 0), @('la publicación se para con otra clave', $b.toda, 1), @('la publicación se para sin la clave', '', 1))) {
  Remove-Item $f -ErrorAction Ignore; $env:CLAVE_FIRMA = $q[1]; $dice = (& python -I "$PSScriptRoot\..\recursos\firmar.py" "$sitio\uno.zip" '7.2' "$sitio\firma.cpp" 2>&1) -join ' '; $c = $LASTEXITCODE; $env:CLAVE_FIRMA = $null
  Comprobar $q[0] (($c -eq $q[2]) -and ((Test-Path $f) -eq ($q[2] -eq 0)) -and !$dice.Contains($a.toda.Substring(0, 64)) -and !$dice.Contains($b.toda.Substring(0, 64))) "($c)"; if ($q[2] -eq 0) { $c = Mirar "$sitio\uno.zip" $f '7.2' $a.publica; Comprobar 'y el programa la da por buena' ($c -eq 0) "($c)" }
}
# El archivo con el que el dueño crea su clave, tal como lo abre él: con doble clic, bajado de internet y desde una carpeta con espacios y acentos
New-Item "$sitio\Mis cosas ñ" -ItemType Directory | Out-Null; $crear = "$sitio\Mis cosas ñ\crear-clave.cmd"; Copy-Item "$PSScriptRoot\..\recursos\crear-clave.cmd" $crear; Set-Content $crear -Stream Zone.Identifier -Value "[ZoneTransfer]`r`nZoneId=3"
$env:LW_PROBAR = '1'; $dice = @(& cmd /c "`"$crear`"" 2>&1 | ForEach-Object { "$_".Trim() } | Where-Object { $_ }); $env:LW_PROBAR = $null; $publica = "$($dice[-1])"; $toda = "$(Get-Clipboard -Raw)".Trim()
Comprobar 'crear la clave' (($publica -match '^[0-9a-f]{128}$') -and ($toda -match '^[0-9a-f]{192}$') -and $toda.EndsWith($publica)) $(if ($publica.Length -ne 128) { $dice -join ' | ' })
Comprobar 'la privada no se enseña' ($toda.Length -eq 192 -and !($dice -join ' ').Contains($toda.Substring(0, 64)))
[IO.File]::WriteAllText("$sitio\firma.cpp", ($codigo -replace 'kSigner\[\] = "[0-9a-fA-F]*"', "kSigner[] = `"$publica`"")); Remove-Item $f -ErrorAction Ignore; $env:CLAVE_FIRMA = $toda; $null = & python -I "$PSScriptRoot\..\recursos\firmar.py" "$sitio\uno.zip" '7.2' "$sitio\firma.cpp" 2>&1; $env:CLAVE_FIRMA = $null; $c = Mirar "$sitio\uno.zip" $f '7.2' $publica; Comprobar 'y esa clave firma de verdad' ($c -eq 0) "($c)"
Remove-Item $sitio -Recurse -Force -ErrorAction Ignore
if ($fallos.Count) { Write-Host "`n$($fallos.Count) fallos:`n$($fallos -join "`n")"; exit 1 }; Write-Host "`nFirma: todo bien."; exit 0
