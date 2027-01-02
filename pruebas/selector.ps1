# El selector de figuras y las guías de Light Creator: la segunda mitad de buscador.ps1, para poder lanzarlas a la vez en dos máquinas.
param([string]$Exe = "dist\LightWallpapers.exe")
& "$PSScriptRoot\buscador.ps1" -Exe $Exe -Parte creador; exit $LASTEXITCODE
