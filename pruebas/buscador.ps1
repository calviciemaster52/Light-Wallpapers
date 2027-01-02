# El buscador («¿Qué quieres hacer?») y las guías, usados como los usa una persona: se abre, se escribe y se mira que haya pasado de verdad.
# Las fotos quedan en pruebas\salida. Qué frase lleva a cada orden se prueba aparte, en pruebas\entender.
param([string]$Exe = "dist\LightWallpapers.exe")
$ErrorActionPreference = 'Stop'; . "$PSScriptRoot\comun.ps1"; $sitio = Join-Path $PSScriptRoot 'sitio_buscador'; Sitio $sitio
$env:FONDO_GALERIA = 'http://127.0.0.1:9'      # sin internet: la galería enseña los de la casa, que son siempre los mismos. La de verdad se prueba en probar.ps1
$v = Abrir $sitio '--panel'; $w = $v.w
function Pedir([string]$t) { $null = Pulsar $w '¿Qué quieres hacer?*'; $null = Sale $w '*Sorpréndeme*'; Escribir $w $t }
function Queda([string]$k, [string]$x) { Esperar { (Clave $sitio $k) -eq $x } 6 }

$null = Pulsar $w '¿Qué quieres hacer?*'; Comprobar 'el buscador se abre con sugerencias' ((Sale $w '*Sorpréndeme*') -and $leido -like '*Poner un vídeo*') $leido; $null = Foto $w 'buscador_1abierto'
Tecla $w 27; Comprobar 'Escape cierra el buscador y no la ventana' ((Esperar { (Textos $w) -notlike '*Sorpréndeme*' }) -and !$v.p.HasExited)
Pedir 'quita el sonido'; $null = Foto $w 'buscador_2frase'; Tecla $w 27
Pedir 'volumne al 30%'; Tecla $w 13; Comprobar 'volumen con una errata' (Queda 'volumen' '30') (Clave $sitio 'volumen')
Pedir 'cambiar cada 15 minutos'; Tecla $w 13; Comprobar 'cambiar cada 15 minutos' (Queda 'rotar' '15') (Clave $sitio 'rotar')
Pedir 'gasta mucho'; Tecla $w 13; Comprobar 'modo ahorro' (Queda 'fps' '24') (Clave $sitio 'fps')
Pedir '60 fps'; Tecla $w 13; Comprobar '60 fps' (Queda 'fps' '60') (Clave $sitio 'fps')
Pedir 'papel recortado'; $null = Foto $w 'buscador_3fondo'; Tecla $w 13; Comprobar 'poner un fondo por su nombre' (Esperar { Test-Path "$sitio\fondos\Papel recortado.crea" } 8)
Pedir 'xqzw'; Comprobar 'sin resultados, ofrece la galería' (Sale $w '*en la Galería*') $leido; Tecla $w 27

# El teclado: ir de una página a otra, volver, y escribir en un cuadro con palabras enteras y deshacer
Juntas $w 0x36; Comprobar 'Ctrl+6 abre Ajustes' (Sale $w '*60 fps*') $leido
Tecla $w 27; Comprobar 'Escape vuelve a Inicio' ([bool](Buscar $w 'Ordenar')) (Textos $w); Tecla $w 27; Start-Sleep -Milliseconds 400; Comprobar 'y de más no cierra la ventana' (!$v.p.HasExited)
Juntas $w 0x35; $null = Sale $w '*Identificar*' 3; Mandar $w 0x104 0x25 0x20000000; Comprobar 'Alt+izquierda vuelve atrás' ([bool](Buscar $w 'Ordenar')) (Textos $w)
Juntas $w 0x46; Escribir $w 'mar azul'; $bien = Sale $w '*mar azul*'; Juntas $w 0x25 @(0x11, 0x10); Tecla $w 0x2E; Comprobar 'borrar una palabra entera' ($bien -and (Esperar { (Textos $w) -notlike '*mar azul*' }) -and (Textos $w) -like '*mar*') (Textos $w)
Juntas $w 0x5A; Comprobar 'Ctrl+Z la recupera' (Sale $w '*mar azul*') $leido; $null = Foto $w 'buscador_4teclado'; Tecla $w 27; Tecla $w 27; Comprobar 'Escape deja el cuadro y la ventana sigue' (!$v.p.HasExited)

# La guía del primer fondo: no deja pulsar fuera por error, avanza al pulsar lo iluminado y se puede terminar
$null = Pulsar $w 'Ajustes'; Tecla $w 112; Tecla $w 13; Comprobar 'la guía señala la galería' (Sale $w '*Pulsa «Galería»*') $leido; $null = Foto $w 'guia_1galeria'
$null = Pulsar $w 'Pantallas'; Comprobar 'fuera de la luz no se pulsa' ((Textos $w) -like '*Pulsa «Galería»*')
$null = Pulsar $w 'Galería'; Comprobar 'la guía avanza al pulsar el botón' (Sale $w '*el que más te guste*' 10) $leido; $null = Foto $w 'guia_2elegir'
Comprobar 'la guía ve que ya hay fondo nuevo' ((Pulsar $w 'Galaxia') -and (Sale $w '*Pulsa «Inicio»*' 10)) $leido
$null = Pulsar $w 'Inicio'; Comprobar 'la guía termina' (Sale $w '*Terminar*') $leido; $null = Foto $w 'guia_3fin'; Tecla $w 27; Comprobar 'Escape cierra la guía y no la ventana' ((Queda 'guiado' '1') -and !$v.p.HasExited)
Comprobar 'la ventana se cierra' (Cerrar $v)
Remove-Item $sitio -Recurse -Force -ErrorAction Ignore; Terminar 'Buscador y guías: todo bien.'
