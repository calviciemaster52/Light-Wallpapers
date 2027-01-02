# Dos tipos globales distintos con el mismo nombre en dos archivos: el enlazador mezcla sus funciones sin avisar y la app se cierra sola. Aquí se para antes.
import re, sys, glob, collections
LIMPIA = re.compile(r'//[^\n]*|/\*.*?\*/|R"(\w*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|(?<![0-9A-Fa-f])\'(?:\\.|[^\'\\\n])+\'', re.S)
TROZO = re.compile(r'\bnamespace\b\s*([\w:]*)\s*\{|\b(?:struct|class|union|enum(?:\s+class)?)\s+(\w+)(?:\s+final)?\s*(?::[^;{}()]*)?\{|[{}]')
visto = collections.defaultdict(set)
for f in sorted(glob.glob('src/*.cpp') + glob.glob('src/*.h')):
    with open(f, encoding='utf-8-sig') as a: t = LIMPIA.sub(' ', a.read())
    pila = []      # lo que está abierto: un espacio de nombres, o None si es otra cosa
    for m in TROZO.finditer(t):
        if m[0] == '}':
            if not pila: sys.exit(f'{f}: llaves que no cuadran; la comprobación no vale')
            pila.pop(); continue
        if m[2] and None not in pila and '' not in pila: visto['::'.join(pila + [m[2]])].add(f)      # los de un espacio sin nombre son de cada archivo
        pila.append(m[1] if m[0].startswith('namespace') else None)
    if pila: sys.exit(f'{f}: llaves que no cuadran; la comprobación no vale')
malos = {n: fs for n, fs in visto.items() if len(fs) > 1}
for n, fs in malos.items(): print(f'::error::El tipo {n} está en {" y en ".join(sorted(fs))}: mételo en un «namespace {{ }}»')
print(f'{len(visto)} tipos globales, {len(malos)} repetidos.'); sys.exit(bool(malos))
