// Comportamientos: lo que una capa sabe hacer con un clic. Cada uno es un guion corto con sus mandos; quien quiera lo abre y lo cambia.
// {es|en} elige según el idioma; lo demás lo traduce guion::Translate. Es parte de panel.cpp.
struct Deed { const wchar_t *icon, *es, *en; int group; const char* code; };      // group: 0 ratón, 1 clic, 2 música, 3 movimiento, 4 tiempo, 5 dibujo
static const wchar_t* const kDeedGroups[][2] = {{L"Con el ratón", L"With the mouse"}, {L"Al hacer clic", L"On click"}, {L"Con la música", L"With music"}, {L"Se mueve solo", L"Moves by itself"}, {L"Con el tiempo", L"Over time"}, {L"Dibuja a su alrededor", L"Draws around it"}};
static const Deed kDeeds[] = {
    {L"\xE962", L"Sigue al ratón", L"Follows the mouse", 0, R"(// {Persigue el ratón, con suavidad|Chases the mouse, smoothly}
mando {rapidez|quickness} = 3 de 0.2 a 12
siempre {
  esta.x = hacia(esta.x, raton_x, {rapidez|quickness})
  esta.y = hacia(esta.y, raton_y, {rapidez|quickness})
})"},
    {L"\xE890", L"Mira al ratón", L"Looks at the mouse", 0, R"(// {Gira para apuntar hacia el ratón|Turns to point at the mouse}
mando {desvio|offset} = 90 de -180 a 180
siempre {
  esta.giro = angulo((raton_x - esta.x) * aspecto, raton_y - esta.y) + {desvio|offset}
})"},
    {L"\xE7BA", L"Huye del ratón", L"Runs from the mouse", 0, R"(// {Se aparta si te acercas y luego vuelve a su sitio|Moves away when you get close, then returns}
mando {miedo|fear} = 0.25 de 0.05 a 0.8
mando {vuelve|returns} = 2 de 0.2 a 10
al empezar { {casa|home}_x = esta.x; {casa|home}_y = esta.y }
siempre {
  dx = esta.x - raton_x
  dy = esta.y - raton_y
  d = max(distancia(0, 0, dx * aspecto, dy), 0.001)
  {meta|goal}_x = {casa|home}_x
  {meta|goal}_y = {casa|home}_y
  si d < {miedo|fear} {
    {meta|goal}_x = esta.x + dx / d * {miedo|fear}
    {meta|goal}_y = esta.y + dy / d * {miedo|fear}
  }
  esta.x = hacia(esta.x, limita({meta|goal}_x), {vuelve|returns})
  esta.y = hacia(esta.y, limita({meta|goal}_y), {vuelve|returns})
})"},
    {L"\xE71E", L"Crece al acercarte", L"Grows as you get close", 0, R"(mando {cuanto|amount} = 0.5 de 0 a 2
mando {alcance|reach} = 0.3 de 0.05 a 1
al empezar { {base|base} = esta.escala; w = esta.ancho; h = esta.alto }
siempre {
  cerca = 1 - suave(0, {alcance|reach}, distancia(esta.x * aspecto, esta.y, raton_x * aspecto, raton_y))
  k = 1 + cerca * {cuanto|amount}
  esta.escala = hacia(esta.escala, {base|base} * k, 8)
  esta.ancho = hacia(esta.ancho, w * k, 8)
  esta.alto = hacia(esta.alto, h * k, 8)
})"},
    {L"\xE706", L"Se enciende al acercarte", L"Lights up when close", 0, R"(mando {apagada|resting} = 0.25 de 0 a 1
mando {alcance|reach} = 0.35 de 0.05 a 1
siempre {
  cerca = 1 - suave(0, {alcance|reach}, distancia(esta.x * aspecto, esta.y, raton_x * aspecto, raton_y))
  esta.opacidad = hacia(esta.opacidad, mezcla({apagada|resting}, 1, cerca), 6)
})"},
    {L"\xE7C9", L"Salta", L"Jumps", 1, R"(// {Haz clic en el escritorio y pega un salto|Click the desktop and it jumps}
mando {fuerza|power} = 0.9 de 0.2 a 2
mando {gravedad|gravity} = 2.6 de 0.5 a 8
al empezar { {suelo_|ground} = esta.y; v = 0 }
al pulsar { v = -{fuerza|power} }
siempre {
  v += {gravedad|gravity} * dt
  esta.y += v * dt
  si esta.y > {suelo_|ground} {
    esta.y = {suelo_|ground}
    v = abs(v) > 0.15 ? -v * 0.45 : 0
  }
})"},
    {L"\xE790", L"Cambia de color", L"Changes colour", 1, R"(// {Cada clic, un color nuevo|Every click, a new colour}
mando {brillo|brightness} = 1 de 0.2 a 1
al empezar { {tono_|shade} = 0; c = esta.color }
al pulsar {
  {tono_|shade} += 47
  c = hsv({tono_|shade} % 360, 0.7, {brillo|brightness})
}
siempre { esta.color = mezcla_color(esta.color, c, limita(dt * 6)) })"},
    {L"\xE7E8", L"Ondas donde pulsas", L"Ripples where you click", 1, R"(// {Cada clic deja unas ondas|Each click leaves ripples}
mando {tamano|reach} = 0.3 de 0.05 a 1
tinte {color_|paint} = #9AD8FF
ondas = []
al pulsar { agrega(ondas, [raton_x, raton_y, 0]) }
siempre {
  para cada o en ondas {
    o[2] += dt
    repetir 3 como i {
      edad = o[2] - i * 0.18
      si edad > 0 and edad < 1.6 {
        aro(o[0], o[1], edad / 1.6 * {tamano|reach}, 0.003, {color_|paint}, 1 - edad / 1.6)
      }
    }
  }
  si cuantos(ondas) > 0 and ondas[0][2] > 2.2 { quita(ondas, 0) }
})"},
    {L"\xE945", L"Chispas donde pulsas", L"Sparks where you click", 1, R"(// {Una explosión de chispas en cada clic|A burst of sparks on every click}
mando {cuantas|sparks} = 60 de 10 a 200
tinte {color_|paint} = #FFC060
p = []
al pulsar {
  repetir {cuantas|sparks} {
    a = azar(0, 2 * pi)
    f = azar(0.05, 0.6)
    agrega(p, [raton_x, raton_y, cos(a) * f, sin(a) * f, azar(0.5, 1.3)])
  }
  mientras cuantos(p) > 800 { quita(p, 0) }
}
siempre {
  {quedan|left} = []
  para cada q en p {
    q[3] += 0.9 * dt
    q[0] += q[2] * dt / aspecto
    q[1] += q[3] * dt
    q[4] -= dt
    si q[4] > 0 {
      punto(q[0], q[1], 0.008, {color_|paint}, q[4], 1)
      agrega({quedan|left}, q)
    }
  }
  p = {quedan|left}
})"},
    {L"\xE95E", L"Late con los graves", L"Beats with the bass", 2, R"(mando {cuanto|amount} = 0.35 de 0 a 1.5
al empezar { e = esta.escala; w = esta.ancho; h = esta.alto }
siempre {
  k = 1 + graves * {cuanto|amount}
  esta.escala = e * k
  esta.ancho = w * k
  esta.alto = h * k
})"},
    {L"\xE7AD", L"Gira con la música", L"Spins with the music", 2, R"(mando {vueltas|spin} = 120 de -720 a 720
siempre { esta.giro += {vueltas|spin} * volumen * dt })"},
    {L"\xE790", L"Cambia de color con la música", L"Music changes its colour", 2, R"(mando {tono_|shade} = 200 de 0 a 360
mando {recorrido|range} = 140 de 0 a 360
siempre { esta.color = hsv(({tono_|shade} + graves * {recorrido|range} + agudos * 60) % 360, 0.65, 0.6 + 0.4 * volumen) })"},
    {L"\xE9D9", L"Tiembla con los golpes", L"Shakes on the beat", 2, R"(mando {fuerza|power} = 0.02 de 0 a 0.1
al empezar { x0 = esta.x; y0 = esta.y }
siempre {
  {golpe|hit} = suave(0.45, 0.9, graves)
  esta.x = x0 + azar(-1, 1) * {golpe|hit} * {fuerza|power}
  esta.y = y0 + azar(-1, 1) * {golpe|hit} * {fuerza|power}
})"},
    {L"\xE8D6", L"Aro de música", L"Music ring", 2, R"(// {Barras alrededor de la capa que siguen la música|Bars around the layer that follow the music}
mando {radio|radius} = 0.2 de 0.05 a 0.5
mando {largo_|length_} = 0.15 de 0.02 a 0.5
tinte {color_|paint} = #FFFFFF
siempre {
  repetir 64 como i {
    a = i / 64 * 2 * pi
    r = {radio|radius} + 0.005 + banda(i < 32 ? i * 2 : (63 - i) * 2) * {largo_|length_}
    linea(esta.x + cos(a) * {radio|radius} / aspecto, esta.y + sin(a) * {radio|radius}, esta.x + cos(a) * r / aspecto, esta.y + sin(a) * r, 0.003, {color_|paint}, 0.9)
  }
})"},
    {L"\xE753", L"Flota", L"Floats", 3, R"(mando {altura|height_} = 0.02 de 0 a 0.2
mando {calma|calm} = 3 de 0.5 a 12
al empezar { x0 = esta.x; y0 = esta.y }
siempre {
  esta.y = y0 + sin(t * 2 * pi / {calma|calm}) * {altura|height_}
  esta.x = x0 + sin(t * pi / {calma|calm}) * {altura|height_} * 0.4
})"},
    {L"\xE7AD", L"Gira sin parar", L"Keeps spinning", 3, R"(mando {grados|degrees} = 40 de -360 a 360
siempre { esta.giro += {grados|degrees} * dt })"},
    {L"\xE81E", L"Da vueltas", L"Orbits", 3, R"(mando {radio|radius} = 0.15 de 0.01 a 0.6
mando {segundos_|seconds_} = 6 de 0.5 a 60
al empezar { x0 = esta.x; y0 = esta.y }
siempre {
  a = t / {segundos_|seconds_} * 2 * pi
  esta.x = x0 + cos(a) * {radio|radius} / aspecto
  esta.y = y0 + sin(a) * {radio|radius}
})"},
    {L"\xE8AB", L"Rebota por la pantalla", L"Bounces around", 3, R"(// {Como el logo de los DVD: cambia de color en cada golpe|Like the DVD logo: new colour on every hit}
mando {rapidez|quickness} = 0.15 de 0.02 a 1
mando {margen|margin} = 0.08 de 0 a 0.4
al empezar { vx = 1; vy = 0.8; c = esta.color }
siempre {
  esta.x += vx * {rapidez|quickness} * dt
  esta.y += vy * {rapidez|quickness} * aspecto * dt
  {toca|hit} = 0
  si esta.x < {margen|margin} { vx = 1; {toca|hit} = 1 }
  si esta.x > 1 - {margen|margin} { vx = -1; {toca|hit} = 1 }
  si esta.y < {margen|margin} { vy = 0.8; {toca|hit} = 1 }
  si esta.y > 1 - {margen|margin} { vy = -0.8; {toca|hit} = 1 }
  si {toca|hit} { esta.color = hsv(azar(0, 360), 0.7, 1) }
})"},
    {L"\xE805", L"Pasea a su aire", L"Wanders", 3, R"(mando {rapidez|quickness} = 0.3 de 0.02 a 2
mando {espacio|room} = 0.25 de 0.02 a 0.5
al empezar { x0 = esta.x; y0 = esta.y; s = azar(0, 1000) }
siempre {
  esta.x = x0 + (ruido(s + t * {rapidez|quickness}) - 0.5) * 2 * {espacio|room}
  esta.y = y0 + (ruido(s + 50 + t * {rapidez|quickness}) - 0.5) * 2 * {espacio|room}
})"},
    {L"\xE74B", L"Cae y rebota", L"Falls and bounces", 3, R"(// {Cae, rebota y al rato vuelve a caer|Falls, bounces and then starts again}
mando {gravedad|gravity} = 1.6 de 0.2 a 6
mando {rebote|bounce} = 0.7 de 0 a 0.95
mando {repite_|again} = 6 de 1 a 30
al empezar { {suelo_|ground} = esta.y; v = 0 }
cada {repite_|again} { esta.y = -0.1; v = 0 }
siempre {
  v += {gravedad|gravity} * dt
  esta.y += v * dt
  si esta.y > {suelo_|ground} {
    esta.y = {suelo_|ground}
    v = -v * {rebote|bounce}
  }
})"},
    {L"\xE7B3", L"Aparece poco a poco", L"Fades in", 4, R"(mando {tarda|takes} = 3 de 0.2 a 20
mando {espera|waits} = 0 de 0 a 20
al empezar { {final|end} = esta.opacidad }
siempre { esta.opacidad = suave({espera|waits}, {espera|waits} + {tarda|takes}, t) * {final|end} })"},
    {L"\xE708", L"Solo de noche", L"Only at night", 4, R"(// {Se ve entre estas dos horas|Seen between these two hours}
mando {desde|starts} = 20 de 0 a 24
mando {hasta|ends} = 7 de 0 a 24
siempre {
  h = hora + minuto / 60
  {toca|on_} = {desde|starts} < {hasta|ends} ? (h >= {desde|starts} and h < {hasta|ends}) : (h >= {desde|starts} or h < {hasta|ends})
  esta.opacidad = hacia(esta.opacidad, {toca|on_}, 2)
})"},
    {L"\xE793", L"Color según la hora", L"Colour by time of day", 4, R"(tinte {manana|morning} = #FFC890
tinte {tarde|afternoon} = #7AB8FF
tinte {noche|night} = #5A5AC8
siempre {
  h = hora + minuto / 60
  c = mezcla_color({noche|night}, {manana|morning}, suave(5, 8, h))
  c = mezcla_color(c, {tarde|afternoon}, suave(9, 14, h))
  esta.color = mezcla_color(c, {noche|night}, suave(18, 21, h))
})"},
    {L"\xE765", L"Se escribe letra a letra", L"Types itself", 4, R"(// {Para una capa de texto|For a text layer}
mando {rapidez|quickness} = 10 de 1 a 60
mando {descansa|rests} = 4 de 0 a 20
al empezar { {frase|phrase} = esta.texto; n = 0 }
siempre {
  n += {rapidez|quickness} * dt
  {largo_|size_} = cuantos({frase|phrase})
  si n > {largo_|size_} + {descansa|rests} * {rapidez|quickness} { n = 0 }
  s = ""
  repetir min(suelo(n), {largo_|size_}) como i { s += {frase|phrase}[i] }
  esta.texto = s + (t % 1 < 0.5 ? "|" : " ")
})"},
    {L"\xE8FD", L"Cambia de frase", L"Changes phrase", 4, R"(// {Escribe aquí tus frases|Write your own phrases here}
mando {segundos_|seconds_} = 8 de 1 a 120
{frases|phrases} = ["{Respira|Breathe}", "{Hoy es un buen día|Today is a good day}", "{Poco a poco|Step by step}"]
n = -1
cada {segundos_|seconds_} {
  n = (n + 1) % cuantos({frases|phrases})
  esta.texto = {frases|phrases}[n]
})"},
    {L"\xE7C2", L"Deja estela", L"Leaves a trail", 5, R"(// {Junto con «Sigue al ratón» o «Da vueltas» queda muy bien|Great together with «Follows the mouse» or «Orbits»}
mando {largo_|length_} = 40 de 5 a 150
tinte {color_|paint} = #8AC8FF
p = []
siempre {
  agrega(p, [esta.x, esta.y])
  mientras cuantos(p) > {largo_|length_} { quita(p, 0) }
  n = cuantos(p)
  repetir n - 1 como i {
    k = i / n
    linea(p[i][0], p[i][1], p[i + 1][0], p[i + 1][1], 0.012 * k, {color_|paint}, k * 0.8)
  }
})"},
    {L"\xEBD2", L"Red de puntos", L"Web of dots", 5, R"(// {Puntos que se unen cuando están cerca|Dots that link up when close}
mando {puntos|dots} = 45 de 10 a 90
mando {alcance|reach} = 0.16 de 0.05 a 0.4
tinte {color_|paint} = #9AC8FF
p = []
repetir 90 { agrega(p, [azar(0, 1), azar(0, 1), azar(-0.02, 0.02), azar(-0.03, 0.03)]) }
siempre {
  n = suelo({puntos|dots})
  repetir n como i {
    q = p[i]
    q[0] = (q[0] + q[2] * dt + 1) % 1
    q[1] = (q[1] + q[3] * dt + 1) % 1
    punto(q[0], q[1], 0.004, {color_|paint}, 0.9)
    repetir i como j {
      d = distancia(q[0] * aspecto, q[1], p[j][0] * aspecto, p[j][1])
      si d < {alcance|reach} { linea(q[0], q[1], p[j][0], p[j][1], 0.0012, {color_|paint}, 1 - d / {alcance|reach}) }
    }
    d = distancia(q[0] * aspecto, q[1], raton_x * aspecto, raton_y)
    si d < {alcance|reach} * 1.5 { linea(q[0], q[1], raton_x, raton_y, 0.0015, {color_|paint}, 1 - d / {alcance|reach} / 1.5) }
  }
})"},
    {L"\xE734", L"Estrellas fugaces", L"Shooting stars", 5, R"(mando {cada_cuanto|interval} = 2 de 0.3 a 20
tinte {color_|paint} = #FFFFFF
e = []
cada {cada_cuanto|interval} { agrega(e, [azar(0.1, 1.1), azar(-0.05, 0.4), 0, azar(0.6, 1.1)]) }
siempre {
  para cada s en e {
    s[2] += dt
    k = s[2] * s[3]
    f = sin(limita(k) * pi)
    x = s[0] - k * 0.45
    y = s[1] + k * 0.32
    repetir 12 como i { linea(x + i * 0.008, y - i * 0.0057, x + (i + 1) * 0.008, y - (i + 1) * 0.0057, 0.0022, {color_|paint}, f * (1 - i / 12)) }
    punto(x, y, 0.008, {color_|paint}, f, 1)
  }
  si cuantos(e) > 0 and e[0][2] * e[0][3] > 1 { quita(e, 0) }
})"},
    {L"\xE734", L"Fuegos artificiales", L"Fireworks", 5, R"(mando {cada_cuanto|interval} = 1.5 de 0.3 a 10
mando {chispas|sparks} = 70 de 20 a 150
p = []
{estalla|burst} = 0
funcion {explota|burst_at}(x, y) {
  c = hsv(azar(0, 360), 0.65, 1)
  repetir {chispas|sparks} {
    a = azar(0, 2 * pi)
    f = raiz(azar(0, 1)) * 0.35
    agrega(p, [x, y, cos(a) * f, sin(a) * f, azar(0.9, 1.8), c])
  }
}
cada {cada_cuanto|interval} { {explota|burst_at}(azar(0.15, 0.85), azar(0.12, 0.5)) }
al pulsar { {explota|burst_at}(raton_x, raton_y) }
siempre {
  {quedan|left} = []
  para cada q en p {
    q[2] *= 1 - 1.1 * dt
    q[3] = q[3] * (1 - 1.1 * dt) + 0.12 * dt
    q[0] += q[2] * dt / aspecto
    q[1] += q[3] * dt
    q[4] -= dt
    si q[4] > 0 {
      punto(q[0], q[1], 0.006, q[5], limita(q[4]), 1)
      agrega({quedan|left}, q)
    }
  }
  p = {quedan|left}
})"},
};
// El código de un comportamiento en el idioma de la ventana.
static std::string DeedCode(const char* c, bool es) { std::string r; for (; *c; c++) { if (*c == '{') { auto bar = strchr(c, '|'), end = strchr(c, '}'); bool two = bar && end && bar < end && !memchr(c, '\n', end - c) && !memchr(c + 1, '{', end - c - 1); if (two) { { const char *from = es ? c + 1 : bar + 1, *to = es ? bar : end; r.append(from, to - from); } c = end; continue; } } r += *c; } return es ? r : guion::Translate(r, true); }
