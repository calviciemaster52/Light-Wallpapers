@echo off
rem Crea la pareja de claves con la que se firman las versiones. Se usa UNA vez, en el PC del dueno: doble clic.
rem La privada solo pasa por el portapapeles, para pegarla en GitHub: no se escribe en ningun archivo ni se ensena. La publica si se puede ensenar.
rem Es un .cmd porque Windows no deja abrir con doble clic un .ps1 descargado. Lo de verdad empieza detras de la marca.
chcp 65001 >nul
set "ESTE=%~f0"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$t = [IO.File]::ReadAllText($env:ESTE, [Text.Encoding]::UTF8); Invoke-Expression $t.Substring($t.IndexOf('#' + 'AQUI') + 5)"
if errorlevel 1 echo. & echo   Algo ha fallado. Arriba pone por que; no lleva la clave.
if not defined LW_PROBAR pause
exit /b
#AQUI
$ErrorActionPreference = 'Stop'
try {
  $c = New-Object Security.Cryptography.CngKeyCreationParameters; $c.ExportPolicy = [Security.Cryptography.CngExportPolicies]::AllowPlaintextExport      # si no se pide, Windows no deja copiarla
  $k = [Security.Cryptography.CngKey]::Create([Security.Cryptography.CngAlgorithm]::ECDsaP256, [NullString]::Value, $c); $b = $k.Export([Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)      # 8 bytes de cabecera, y X, Y y D, de 32 cada uno
  if ($b.Length -ne 104) { throw "La clave mide $($b.Length) y no 104." }
  $hex = { param($de) -join ($b[$de..($de + 31)] | ForEach-Object { $_.ToString('x2') }) }; $publica = (& $hex 8) + (& $hex 40)
  Set-Clipboard ((& $hex 72) + $publica); $b = $null; $k.Dispose()
  if ($env:LW_PROBAR) { Write-Output $publica; exit 0 }
  Write-Host "`n  1. La clave privada ya está copiada. Se abre GitHub: entra en «publicar» y pulsa «Add environment secret»." -ForegroundColor Cyan
  Write-Host "     En «Name» escribe CLAVE_FIRMA, en «Value» pega con Ctrl+V, y guarda."
  Write-Host "  2. Pégala también en tu gestor de contraseñas. Si se pierde no se puede recuperar, y GitHub no la vuelve a enseñar."
  Write-Host "  3. No se la mandes a nadie."
  Start-Process 'https://github.com/calviciemaster52/Light-Wallpapers/settings/environments'
  [void](Read-Host "`n  Cuando esté guardada en los dos sitios, pulsa Intro y se cambia en el portapapeles por la pública")
  Set-Clipboard $publica
  Write-Host "`n  Esta es la clave PÚBLICA. Ya está copiada: va en kSigner, en src/firma.cpp.`n" -ForegroundColor Green; Write-Host "  $publica`n"
  Write-Host "  Si usas el historial del portapapeles: Win+V > Borrar todo, para que no quede ahí la privada.`n"
  exit 0
} catch { Write-Host "`n  $($_.Exception.Message)" -ForegroundColor Red; exit 1 }
