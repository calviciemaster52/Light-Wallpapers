# Lo que une la app y el servidor, en Windows de verdad: si el servidor acepta lo que ha exportado convertir.ps1 y si la nube cifra, guarda y recupera entre dos PC. Va después de compilar.cmd y aparte.ps1, y solo donde está la carpeta «servidor».
$ErrorActionPreference = 'Stop'; $raiz = Resolve-Path "$PSScriptRoot\..\.."; $mal = 0; Push-Location $raiz
try {
  # El servidor de pruebas se prepara mientras se compila la prueba de la nube con lo que ya dejó compilar.cmd
  $npm = Start-Process cmd '/c npm ci --no-audit --no-fund > ..\build\npm.txt 2>&1' -WorkingDirectory servidor -PassThru -WindowStyle Hidden; $null = $npm.Handle
  $fotos = 'mp4', 'm4a', 'mini.jpg' | ForEach-Object { "pruebas\salida\exportado.$_" }; $faltan = @($fotos | Where-Object { !(Test-Path $_) })
  if ($faltan) { Write-Host "::error::No se ha exportado: $faltan"; $mal++ } else {
    node servidor\pruebas\exportado.mjs @fotos; if ($LASTEXITCODE) { Write-Host '::error::El servidor no acepta lo que exporta la app'; $mal++ }
    foreach ($f in $fotos) { $b = [IO.File]::ReadAllBytes((Resolve-Path $f)); if ($b.Length -gt 600000) { Write-Host "$f ocupa $($b.Length) bytes: no va al registro"; continue }; $t = [Convert]::ToBase64String($b); Write-Host "@@ $(Split-Path $f -Leaf) $($t.Length)"; for ($i = 0; $i -lt $t.Length; $i += 4000) { Write-Host ('@= ' + $t.Substring($i, [Math]::Min(4000, $t.Length - $i))) } }
  }
  Set-Content build\nube.cmd -Encoding ascii @'
@echo off
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
for /f "usebackq delims=" %%i in (`vswhere -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
if not exist build\nube mkdir build\nube
cl /nologo /std:c++20 /utf-8 /permissive- /O2 /GL /MT /EHs-c- /D_HAS_EXCEPTIONS=0 /DUNICODE /D_UNICODE /DNDEBUG /Ibuild /Fobuild\nube\ pruebas\nube\prueba.cpp build\*.obj /Fe:build\nube\prueba.exe /link /LTCG /SUBSYSTEM:CONSOLE user32.lib gdi32.lib shell32.lib ole32.lib oleaut32.lib advapi32.lib dwmapi.lib wtsapi32.lib d3d11.lib dxgi.lib psapi.lib d2d1.lib dwrite.lib windowscodecs.lib mfplat.lib mfreadwrite.lib mfuuid.lib uuid.lib bcrypt.lib crypt32.lib version.lib winhttp.lib iphlpapi.lib
'@
  cmd /c build\nube.cmd; if ($LASTEXITCODE) { Write-Host '::error::La prueba de la nube no compila'; exit 1 }
  if (!$npm.WaitForExit(240000) -or $npm.ExitCode) { Get-Content build\npm.txt -Tail 20; Write-Host '::error::No se pudo preparar el servidor de pruebas'; exit 1 }
  node pruebas\nube\prueba.mjs build\nube\prueba.exe; if ($LASTEXITCODE) { Write-Host '::error::La nube falla en Windows'; $mal++ }
} finally { Pop-Location }
exit $mal
