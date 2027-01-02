# Light Creator: el selector de figuras y una guía, pulsando cada botón por su nombre, como haría un lector de pantalla.
param([string]$Exe = "dist\LightWallpapers.exe")
$ErrorActionPreference = 'Stop'; . "$PSScriptRoot\comun.ps1"; $sitio = Join-Path $PSScriptRoot 'sitio_selector'; Sitio $sitio
$v = Abrir $sitio @('--creador', 'idea:2') $CREADOR; $w = $v.w; $reloj = [Diagnostics.Stopwatch]::StartNew()
function Paso([string]$que) { Write-Host ("       {0:n1} s, {1}" -f $reloj.Elapsed.TotalSeconds, $que); $reloj.Restart() }
Comprobar 'abrir el selector de figuras' ((Pulsar $w 'Añadir') -and (Pulsar $w 'Elegir figura o mundo') -and (Sale $w '*Buscar: bosque*' 15)); $null = Foto $w 'selector_1todo'; Paso 'abrir'
$null = Pulsar $w 'Buscar: bosque, espacio, joya…'; Escribir $w 'bosqe'; Comprobar 'buscar una figura con una errata' ((Esperar { $t = Textos $w; $t -like '*Pino*' -and $t -notlike '*Engranaje*' } 15)) (Textos $w); $null = Foto $w 'selector_2busca'; Tecla $w 13; Paso 'buscar'
Comprobar 'elegir figura, material y color' ((Pulsar $w 'Pino' 15) -and (Pulsar $w 'Oro' 15)); $null = Foto $w 'selector_3oro'; Paso 'elegir'
Comprobar 'añadir la figura' ((Pulsar $w 'Añadir al fondo' 15) -and (Pulsar $w 'Capas' 15) -and (Sale $w '*Pino*' 15)); $null = Foto $w 'selector_4puesta'; Paso 'añadir'
Comprobar 'abrir una guía en Light Creator' ((Pulsar $w 'Ayuda' 15) -and (Pulsar $w 'Guías paso a paso' 15) -and (Pulsar $w 'Tu primera creación' 15)); Comprobar 'la guía señala «Añadir»' (Sale $w '*Pulsa «Añadir»*' 15) $leido; $null = Foto $w 'guia_5creador'
$null = Pulsar $w 'Añadir'; Comprobar 'la guía avanza en Light Creator' (Sale $w '*Pulsa cualquier cosa de la lista*' 15) $leido; Tecla $w 27; Comprobar 'Light Creator sigue abierto' (!$v.p.HasExited); Paso 'guía'
if (!$v.p.HasExited) { $v.p.Kill(); $v.p.WaitForExit() }; Remove-Item $sitio -Recurse -Force -ErrorAction Ignore; Terminar 'Selector de figuras y guía: todo bien.'
