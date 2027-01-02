# El ratón de verdad: pasar por encima, pulsar y arrastrar. La 6.2 salió con un clic en el lienzo de Light Creator que cerraba el editor y con los
# deslizadores quietos, y hasta la 7.2 las tarjetas parpadeaban al dejar el ratón quieto: ninguna prueba lo vio porque solo se pulsaban botones.
param([string]$Exe = "dist\LightWallpapers.exe")
$ErrorActionPreference = 'Stop'; . "$PSScriptRoot\comun.ps1"; $sitio = Join-Path $PSScriptRoot 'sitio_raton'; Sitio $sitio 'creador_facil=0'

# Quieto sobre una tarjeta: se enciende una vez y ahí se queda. Si parpadea, el registro lo apunta una y otra vez. (Solo en el escritorio aparte: en otro, Windows avisa de que el ratón no está ahí)
$env:FONDO_TRAZA = '1'; $v = Abrir $sitio '--panel'; $w = $v.w; $sobre = { @(Get-Content "$sitio\registro.txt" -Encoding utf8 -ErrorAction Ignore | Where-Object { $_ -match 'ratón sobre: (?!ninguno)' }).Count }
if ($aparte) {
  $quieto = @(); foreach ($n in 'Esfera', 'Lluvia de noche') { $q = Buscar $w $n; if (!$q) { $quieto += "$n no está"; continue }; $antes = & $sobre; Raton $w 0x200 ($q.x + $q.an / 2) ([Math]::Min($q.y + $q.al / 2, $v.al - 12)); Start-Sleep 3; $quieto += (& $sobre) - $antes }
  Comprobar 'el ratón quieto no hace parpadear la tarjeta' (($quieto -join ' ') -eq '1 1') "($($quieto -join ', ') cambios)"; $null = Foto $w 'raton_encima'
}
# En Personalizar, arrastrar «Acercar» tiene que quedar guardado: cada fondo cambiado deja su archivo
$hechos = { @(Get-ChildItem "$sitio\fondos" -Filter '_r_*.crea' -ErrorAction Ignore).Count }; $null = Pulsar $w 'Personalizar'; $null = Pulsar $w 'Forma' 10; $q = Buscar $w 'Acercar*' 10; $antes = & $hechos
if ($q) { Arrastrar $w ($q.x + $q.an * .3) ($q.y + $q.al / 2) ($q.x + $q.an * .85) ($q.y + $q.al / 2) }; Comprobar 'el deslizador «Acercar» se arrastra y se guarda' ($q -and $antes -eq 0 -and (Esperar { (& $hechos) -eq 1 })) "($antes, $(& $hechos))"
Comprobar 'la ventana sigue abierta tras arrastrar' (Cerrar $v); $env:FONDO_TRAZA = $null

# Light Creator: pulsar y arrastrar sobre el lienzo, y pasar por las pestañas de los dos lados
$v = Abrir $sitio @('--creador', 'idea:2') $CREADOR; $w = $v.w; $medio = [int]($v.an / 2)
foreach ($q in @(@('pulsar el lienzo', { Punto $w $medio 360; $true }), @('arrastrar en el lienzo', { Arrastrar $w $medio 360 ($medio + 120) 300; $true }), @('pestañas de la izquierda', { (Pulsar $w 'Añadir') -and (Pulsar $w 'Capas') }), @('pestañas de la derecha', { (Pulsar $w 'Efectos') -and (Pulsar $w 'Vida') -and (Pulsar $w 'Ajustes') }))) {
  if ($v.p.HasExited) { Comprobar "Light Creator: $($q[0])" $false '(ya se había cerrado)'; continue }; $bien = & $q[1]; Start-Sleep -Milliseconds 400; Comprobar "Light Creator: $($q[0])" ($bien -and !$v.p.HasExited) $(if ($v.p.HasExited) { '(salida 0x{0:X8})' -f $v.p.ExitCode })
}
$null = Foto $w 'creador'; if (!$v.p.HasExited) { $null = Cerrar $v }

# Un modelo con dos texturas: el editor las junta en una. Tiene que verse un cuadrado rojo a la izquierda y otro azul a la derecha
$v = Abrir $sitio @('--creador', "`"$(Join-Path $PSScriptRoot 'malla\dos.glb')`"") $CREADOR; $dos = { $b = Retrato $v.w
  $rn = 0; $rx = 0; $an = 0; $ax = 0; for ($y = 90; $y -lt $b.Height - 70; $y += 4) { for ($x = 270; $x -lt $b.Width - 270; $x += 4) { $c = $b.GetPixel($x, $y); if ($c.R -gt 90 -and $c.R -gt 1.6 * [Math]::Max($c.G, $c.B)) { $rn++; $rx += $x } elseif ($c.B -gt 100 -and $c.B -gt 1.9 * $c.R -and $c.B -gt 1.5 * $c.G) { $an++; $ax += $x } } }; $b.Dispose()
  $script:visto = "($rn puntos rojos, $an azules)"; $rn -gt 34 -and $an -gt 34 -and $rx / $rn -lt $ax / $an }
Comprobar 'modelo con dos texturas' (!$v.p.HasExited -and (Esperar $dos 10)) $visto; $null = Foto $v.w 'modelo_dos'; if (!$v.p.HasExited) { $null = Cerrar $v }

# El aspecto: cada estilo se pone con un clic, se guarda y se ve. Con «Papel» la ventana es clara de verdad y con «Neón», oscura
$v = Abrir $sitio '--panel'; $w = $v.w; $luz = @{}; $null = Pulsar $w 'Ajustes'; $null = Pulsar $w 'Aspecto'
foreach ($e in @(@('Aurora boreal', 9), @('Noche estrellada', 23), @('Atardecer', 8), @('Chicle', 22), @('Papel', 1), @('Neón', 15))) {
  $ok = (Pulsar $w $e[0]) -and (Esperar { (Clave $sitio 'tema') -eq "$($e[1])" }); $f = 'estilo_' + $e[0].ToLower().Replace(' ', '_').Replace('ó', 'o'); $luz[$e[0]] = Foto $w $f 900; Comprobar "estilo $($e[0])" ($ok -and $luz[$e[0]] -ge 0 -and !$v.p.HasExited) "(tema $(Clave $sitio 'tema'), luz $([Math]::Round($luz[$e[0]], 2)))"
  if ($e[0] -in 'Papel', 'Neón') {
    foreach ($q in 'Inicio', 'Galería', 'Personalizar') { $null = Pulsar $w $q; $null = Foto $w "${f}_$($q.ToLower().Replace('í', 'i'))" 900 }
    if ($e[0] -eq 'Papel') { $null = Pulsar $w 'Inicio'; $ok = (Pulsar $w 'Ajustes rápidos') -and (Sale $w '*Escritorio de Windows*'); $null = Foto $w 'estilo_rapidos'; Comprobar 'cambiar de color desde los ajustes rápidos' ($ok -and (Pulsar $w 'Océano') -and (Esperar { (Clave $sitio 'tema') -eq '10' })) "(tema $(Clave $sitio 'tema'))"; Punto $w 300 300 }
    $null = Pulsar $w 'Ajustes'; $null = Pulsar $w 'Aspecto'
  }
}
Comprobar 'claro y oscuro' ($luz['Papel'] -gt .6 -and $luz['Neón'] -lt .35); Comprobar 'la ventana aguanta todos los estilos' (Cerrar $v)
Remove-Item $sitio -Recurse -Force -ErrorAction Ignore; Terminar 'Ratón: todo bien.'
