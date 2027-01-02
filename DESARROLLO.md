# Cómo está hecho Light Wallpapers

Fondos animados para Windows 10 y 11 (vídeo y 3D) con el mínimo consumo posible. Un solo programa, sin instalación.

## Cuándo gasta

| Situación | Qué hace |
| --- | --- |
| Se ve el escritorio | Anima a 24, 30 o 60 fps, según el panel |
| Ventanas normales delante | Se detiene la pantalla tapada; las demás siguen. Reanuda al instante |
| Juego o vídeo a pantalla completa, PC bloqueado, escritorio remoto, batería, pausa manual | Cierra el reproductor y libera su memoria |

## Carpetas

- `dist\LightWallpapers.exe`: el programa, con las escenas y miniaturas dentro.
- Datos: si hay un `config.ini` junto al programa, `config.ini`, `fondos` y `registro.txt` (errores) van ahí. Si no, en `%LOCALAPPDATA%\Light Wallpapers`.
- `fondos`: un vídeo añadido es un enlace al original en el mismo disco (no ocupa más) o una copia si viene de otro. Si conviene optimizarlo, se crea `<nombre>.ligero.mp4` en segundo plano y el enlace se borra; tu archivo no se toca.
- `src` y `shaders`: código. `player.cpp` dibuja, `audio.cpp` escucha la música y hace sonar los vídeos, `red.cpp` es lo único que usa internet (`comunidad.cpp`, que habla con el servidor de cuentas, pasa por él), `instalar.cpp` instala y desinstala, `host.cpp` decide cuándo parar y `panel.cpp` es la ventana, `personal.h` su página «Personalizar», `galeria.h` su página «Galería» (con `cuenta.h`, las pantallas de la cuenta, y `resenas.h`, las de reseñas, denuncias, «Mis fondos» y la revisión), `creador.h` Light Creator (con `facil.h`, el modo fácil y su asistente, y `varias.h`, mover y alinear varias capas a la vez), `mandos.h` lo que comparten y `plantillas.h` las ideas. `temas.h` son los colores (todo se pinta con `C()` pensando en oscuro y en claro se da la vuelta solo; lo que no debe cambiar, con `Raw()`), `aire.h` el decorado y `aspecto.h` la página que los elige. `creacion.cpp` es el formato de los fondos creados y `video.h` el lector de vídeo. `compilar.cmd` crea el programa (`compilar.cmd rapido` omite los shaders).
- `recursos\efectos.py`: el catálogo de efectos. Genera `filtro_ps.hlsl`, `efectos.cpp` y `efectos_gen.h`; para añadir o cambiar uno se edita ahí y se ejecuta.
- Instalar: el propio programa (`instalar.cpp`). Recién descargado ofrece copiarse a `%LOCALAPPDATA%\Programs\Light Wallpapers`, con su ficha en Ajustes > Aplicaciones, sin administrador. `--instalar` lo hace sin preguntar y `--desinstalar callado` lo quita. Con un `config.ini` al lado se considera portátil y no lo ofrece. Si algo falla a medias, vuelve a dejarlo como estaba.
- Clic derecho en el Explorador: `SetContextMenu`, solo para el usuario. Un comando en el menú clásico y una entrada en «Abrir con», que en Windows 11 sale en el primer menú; no cambia el programa predeterminado. También con `--clic-derecho si` o `no`.
- Dos copias del programa: el arranque, el menú y el salvapantallas son de la que los activó. Otra solo los hereda si la primera ya no existe.
- Abrir con Windows: una tarea de inicio de sesión del propio usuario (`PutTask`), no la lista de inicio, que va en cola. Si el equipo no la admite, se usa la lista. El reproductor espera al Explorador (`FindDesktop`) mientras abre la gráfica, con prioridad alta solo hasta la primera imagen.
- Abrir la ventana: `Already` garantiza que solo haya una. Se enseña pintada con el procesador (`P.rough`) y pasa a la gráfica cuando el controlador termina de abrirla (`WMA_GPU`); pantallas, biblioteca y miniaturas se leen en otro hilo.
- Los ajustes se leen una vez y se repasan solo si el archivo ha cambiado (`IniAsk`); escribir lo hace Windows. Lo comparten varios procesos.
- Traer fondos de otros programas: `FindOthers`. Para probar, `FONDO_OTROS` apunta a una carpeta con la misma estructura. Actualizar: `GetUpdate`; con `FONDO_GALERIA` lee `version.json` del servidor local.
- `recursos\mini_*.jpg`: miniaturas del panel. Si cambia el aspecto de una escena, hay que rehacer la suya y borrar `fondos\_<escena>_*.jpg`.

- Escenas propias sin publicar: una carpeta aparte con `privado.h`, `privado.rc` y `sombreadores.cmd`, y la variable `PRIVADO` con su ruta al llamar a `compilar.cmd`.

- Copia de seguridad (`copia.h`): una carpeta con el programa, `config.ini` y `fondos`; por llevar el `config.ini` al lado, funciona sola. Al recuperarla solo se añade lo que falta. Lo propio de cada PC (arranque, salvapantallas, fondo original) no viaja.
- Escenas de Wallpaper Engine (`escenas.h`): del `scene.pkg` se saca la textura más grande que no sea un efecto (`.tex`: imagen, MP4, puntos o DXT, con o sin LZ4). No se ejecuta nada de la escena y cada medida se comprueba antes de reservar memoria.
- Ayudantes (FFmpeg, yt-dlp): `Run` los abre en la carpeta de Windows y nunca desde la de descargas; FFmpeg, con una lista cerrada de formatos. Las copias de este programa que abren archivos de fuera no pueden poner en marcha otros y tienen tope de memoria.
- Buscador («¿Qué quieres hacer?», Ctrl+K): `ordenes.h` dice cómo se llama cada orden y de qué otras formas lo pediría alguien; `entender.h` saca de una frase qué se busca, si es encender o apagar, y los números; `buscador.h` lo hace y lo enseña. Una orden nueva: su fila en `kOrders`, su caso en `SeekOrder` y un par de frases en `pruebas/entender`.
- Guías (`guia.h`, F1): cada paso lleva el texto del botón que ilumina, qué decir y cómo saber que ya está hecho. El botón se busca por lo que lleva escrito, así que **si cambias el texto de un botón, cámbialo también en su guía**. Un «_» delante busca el de más abajo cuando hay dos iguales.
- Selector de figuras (`selector.h`): una figura nueva necesita su fila en `kPieces`, con su clase y sus sinónimos.
- Lector de pantalla (`accesible.h`): cuando uno pregunta (`WM_GETOBJECT`) se apunta cada texto que se pinta, y cada zona pulsable se llama como lo que lleva escrito. Sin lector no se hace nada. Un botón con solo icono necesita su línea en `kTips`, que también es su ayuda al pasar el ratón.
- Editor de código (`codigo.h`): `CodeBox` lo dibuja y lo atiende; el texto es de quien lo llama.
- `winrt.cpp`: la canción que suena (`Song`) y la pantalla de bloqueo (`LockPicture`). `combase.dll` se carga solo al usarlo.
- Con una gráfica lenta siempre hay otra imagen esperando, y Windows deja los repintados para el final: `Frame` los atiende antes.
- `FONDO_CARPETA`, en las pruebas, responde por la ventana de elegir carpeta.

## Compilar, probar y publicar

- El código se cambia en el taller (`Light-Wallpapers-dev`, privado) y lo que ve la gente está en `calviciemaster52/Light-Wallpapers`, que además es el único que firma y publica. Los dos llevan los mismos archivos; `recursos/pasar.sh` copia del primero al segundo.
- `.github/workflows/compilar.yml` compila y prueba en un Windows limpio de GitHub. En el taller cada minuto se paga, así que una rama solo se prueba si el mensaje del cambio lleva `[probar]`, y al unirla a `main` no se repite si el contenido es el mismo. Los errores salen como notas en el propio cambio; con `[capturas]`, las fotos van también al registro.
- En tu PC, `pruebas\aparte.ps1` lanza las pruebas en un escritorio de Windows aparte: no salen ventanas en el tuyo y no se mueven ni el ratón ni el fondo. `aparte.ps1 raton,ajustes` lanza solo esas. Hace falta PowerShell 7 y el programa compilado en `dist`.
  - `probar`: dibuja las escenas, todos los generadores, los efectos y las ideas, exporta un vídeo y lo vuelve a leer, abre las ventanas, hace una copia y la recupera, y da archivos dañados. `hoja_ideas` y `hoja_ventanas` enseñan el resultado.
  - `raton`: pasa por encima, pulsa y arrastra de verdad, y recorre los estilos. `ajustes`: cambia cada ajuste y mira su efecto. `buscador` y `selector`: el buscador, las figuras y las guías.
  - `convertir`: vídeos dañados al proceso aparte (`--aparte`). `actualizar`: una versión nueva servida desde el propio PC. `firma`: la firma con una clave de usar y tirar.
- Dos pruebas necesitan el escritorio de verdad y se hacen en GitHub: `instalar` (instala la última versión publicada con nombres de prueba, pone la nueva encima y desinstala sin dejar rastro) y `escritorio` (el fondo puesto, sus pausas y su fluidez).
- Las pruebas de ventanas buscan cada botón por su nombre, el mismo que lee un lector de pantalla (`comun.ps1`). Si un botón cambia de nombre, se cambia en su prueba; si no tiene nombre, le falta a quien use un lector.
- `pruebas/lenguaje.sh` prueba en Linux lo que no necesita Windows. Las acciones de GitHub van fijadas por su huella: para subir de versión se cambia la huella y el comentario.
- Publicar una versión: subir el número en `common.h` y en `recursos\fondo.rc` y añadir `novedades\v<versión>.md`. Al llegar a `main` del repositorio público se compila y se prueba; cuando el dueño lo aprueba, se firma y se publica sola. El programa pregunta a la propia publicación (`LookNew`, en `red.cpp`), así que no hay que avisar en otro sitio.
- Desde la 7.3, cada versión lleva también certificado de origen: `gh attestation verify LightWallpapers.exe --repo calviciemaster52/Light-Wallpapers`.
- Añadir un generador: su caso en `shaders\generador_ps.hlsl`, su nombre en `kKinds` (`creacion.cpp`) y `NG` en `recursos\efectos.py`, que se ejecuta después. El 34 es «Hecho por ti» y los nuevos van detrás: el número se guarda en los fondos, así que no se cambia nunca. Por eso `NG` es el último número y no la cantidad.

## Firma de las versiones

La huella de GitHub dice que el archivo ha llegado entero; la firma (`firma.cpp`, ECDSA P-256) dice que la versión la ha publicado el dueño. Se firma un texto con la versión y la huella del programa, y va al final de las notas de la versión (`lw-firma:`), para publicar un solo archivo.

1. Antes de guardar nada, el dueño abre en el repositorio público de GitHub Ajustes > Environments > `publicar`. En «Required reviewers» se pone a sí mismo, para que cada versión espere su visto bueno, y en «Deployment branches and tags» elige «Selected branches» y añade solo `main`: así ningún cambio de otra rama puede pedir la clave.
2. Abre `recursos\crear-clave.cmd` en su PC con doble clic, una sola vez. Guarda la clave privada ahí mismo, en el secreto `CLAVE_FIRMA`, y una copia en su gestor de contraseñas.
3. La clave pública se escribe en `kSigner`, en `firma.cpp` (ya está puesta: la 7.2 es la primera firmada). Con ella puesta, sin el secreto no se publica.
4. La primera versión que la lleva solo anota en `registro.txt` lo que no cuadre. Cuando se haya actualizado bien de una versión firmada a otra, `kDemand` pasa a `true`: entonces lo que no lleve una firma buena no se instala.

Si se pierde la clave, las versiones que ya la exigen no se actualizan solas: hay que bajar la nueva a mano. La clave privada no va en el repositorio, ni en un registro, ni en un mensaje. `pruebas\firma.ps1` prueba todo con una de usar y tirar.

## Órdenes

`--poner "<título o identificador>"`, `--siguiente`, `--anterior`, `--pausa`, `--sonido [no]`, `--volumen <0 a 100>` y `--salir` sirven para Stream Deck, AutoHotkey o una tarea programada. `--video <id> "<salida.mp4>" <segundos> <ancho> <alto> <fps>` exporta cualquier fondo (a cero, lo habitual): escribe el avance, de 0 a 100, y funde el final con el principio para que el bucle no se note.

## Vídeo

`video.h` abre los MP4 y MOV con H.264 y le da cada imagen a la gráfica en el mismo hilo que dibuja (DXVA); el lector de Windows lo reparte entre varios hilos y despertarlos costaba más que descodificar. Si el vídeo va a más imágenes de las que se enseñan, las que nadie ve ni necesita no se descodifican. Lo que no entiende (entrelazado, 10 bits, HEVC, vídeos girados) va por el lector de Windows; si falla a mitad, también, y queda apuntado en `[lector]`. `--cotejar video:<nombre>` compara los dos punto a punto (`FONDO_PASO=2` prueba el salto).

## Tandas

Con un solo fondo en una pantalla se preparan tres imágenes seguidas y se duerme hasta que salen: se despierta un tercio de las veces. Con música son dos, para no retrasarse. Si nada se mueve (`Renderer::Calm`), no se dibuja.

## Memoria

A los dos segundos y medio de mostrar un fondo se devuelve a Windows la memoria que solo hizo falta para arrancar. Casi toda era del controlador de la gráfica. Con el fondo parado no se toca: despertaría al controlador para nada.

## Gráfica

Se usa la de la pantalla principal, salvo que `grafica` diga otra cosa: 1, la que menos gasta; 2, la más potente. Si no hay ninguna, dibuja el procesador y se mira de vez en cuando si ha aparecido una (un controlador recién instalado): entonces el reproductor se cierra con `EXIT_CARD` y el vigilante abre otro. Con `bateria=2` sigue a 15 imágenes por segundo en vez de parar.

## Cambiar de fondo

El vigilante avisa al reproductor que ya está en marcha (`WMA_SWAP`). Este prepara el fondo nuevo en otro hilo, con la misma conexión a la gráfica, mientras el anterior sigue moviéndose; cuando el nuevo tiene su primera imagen, se funden en 0,35 s. La imagen fija de Windows se rehace después, en segundo plano. Si algo de esto no se puede, se arranca un reproductor nuevo como siempre.

## Fondos creados

Un `.crea` es: `LWCREA1` y salto de línea, la longitud de la descripción (4 bytes), la descripción y, detrás, cada imagen con su longitud. La descripción es texto UTF-8: una línea por capa, `tipo<tab>propiedad=valor…`, con el fondo siempre primero.

- Los tipos y las propiedades salen de dos tablas de `creacion.cpp` (`kKinds` y `kProps`). De ahí se guarda, se valida y se dibujan los mandos: para añadir una propiedad basta una fila y usarla en `Renderer::DrawMade`.
- Al leer, lo desconocido se salta y lo demás se recorta a su margen. Límites: 128 capas, 48 imágenes, 24 efectos por capa, 12 zonas vivas y 60 MB. No hay sombreadores dentro. Las fórmulas son cuentas sin bucles: `Compile` las traduce a una lista de hasta 96 operaciones y nada más. Una que solo mira la hora (`hour`, `min`, `sec`) se dibuja una vez por segundo, no sin parar.
- Las capas que no cambian se pintan una vez y se guardan (`Study`, `Baked`).
- «Personalizar» guarda sus retoques como una creación aparte, `_r_<fondo>.crea`, cuyo fondo es «el original» (tipo 7). `Renderer::DrawTop` los pone sobre el fondo ya dibujado.
- Las imágenes se guardan recodificadas, sin datos ocultos.
- `shaders\capa.hlsli` explica los datos que recibe cada capa. Las vistas en directo usan el mismo dibujante que el escritorio, en su propio hilo (`Stage`) y con la misma gráfica que la ventana (`StageLend`): una segunda costaba decenas de megas. Las dos se turnan con el candado de Direct2D.
- La ventana guarda la interfaz ya pintada en una capa (`Frame`, `Compose` con `P.ghost`): con cada imagen nueva solo se pintan esa imagen y la capa encima. Lo que se mueve por su cuenta (barras, pulsos) va con `Pulse`.
- Sin nadie delante la ventana descansa (`Doze`): a los 12 s sin tocarla (60 en Light Creator), tapada o detrás de otra. Lo que lleva 3,5 s sin verse suelta su dibujante (`Sweep`); un rato minimizada, suelta también la gráfica.
- Si solo cambian los retoques de un fondo, el reproductor los cambia en caliente (`Redress`): un vídeo ni se detiene ni vuelve a empezar.

## Guiones

El lenguaje es propio, pequeño y bilingüe. Está en tres piezas que no dependen de Windows: `guion.cpp` (lee el texto y lo ejecuta), `guion_gpu.cpp` (traduce un efecto a HLSL) y `guion_arbol.h` (lo que comparten).

- **Un comportamiento** (`comportamientos.h`) es un guion corto con mandos. Para añadir uno basta una entrada en la tabla; `{es|en}` elige el texto según el idioma y `Translate` cambia el resto.
- **Una receta** (`recetas.h`) es un ejemplo para el taller.
- **Topes:** 500.000 pasos por imagen, 24 MB, 20.000 figuras y 64 KB de texto. Un guion que se pasa se para y lo dice; el fondo sigue.
- **Los efectos escritos a mano** nunca llegan tal cual a la gráfica: se genera HLSL nuevo a partir del árbol ya comprobado, con bucles de tamaño fijo y un coste máximo.
- Un guion solo ve las capas de su creación. No hay ninguna función que toque archivos, red ni programas.

## Mundos 3D

`malla.cpp` tiene las figuras y lee glTF, OBJ y STL; `modelos.cpp`, los demás formatos y los .zip; `mundo.h`, las cuentas de cámara, luz y sombras; `escena3d.h` y `World3D` (en `player.cpp`), el dibujo; `tresd.h`, el editor.

- Una capa «mundo» dibuja todas las figuras que tiene encima, hasta el mundo siguiente. Sin mundo debajo, se usa uno transparente.
- **Medidas:** 1 es el alto de la pantalla, y la pantalla queda en z = 0. Por eso una figura sin tocar cae justo donde dicen sus mandos, y los comportamientos y las animaciones de siempre le sirven.
- **Orden:** sombras, cielo, reflejo, suelo, figuras y cristales. Se dibuja aparte, con suavizado 4× (2× en 4K), y se pone en su sitio de una vez.
- **El reflejo** es la misma escena dada la vuelta bajo un suelo que deja ver parte de lo que hay debajo.
- **Las repeticiones** se colocan en la gráfica: mil copias son una sola orden. Con más de 40 se usa una versión más ligera, y hay un tope de 5 millones de triángulos.
- **Un modelo** viaja dentro de la creación en un formato propio de puntos y triángulos, comprobado al abrirlo. El archivo original se lee en el proceso aparte (`--aparte`), sin permisos, porque viene de internet: si está dañado, cae ese proceso y no la aplicación. `pruebas/malla` lo ataca con archivos rotos.

## Música

`audio.cpp` mira cada 0,4 s si suena algo. Mientras hay silencio no abre ningún canal, así que el PC puede suspenderse. Cuando suena, recibe una copia de lo que va a los altavoces, la separa en 64 bandas y se ajusta solo al volumen. Nada se graba.

## Sonido

- Un solo interruptor: `SoundOn`, `PutSound` y `PutVolume`, en `common.cpp`. Encendido es encendido y con volumen. Lo que se enseña sale del reproductor (`SoundState`), no de los ajustes, así que nunca dice que suena algo que no suena.
- Escuchar (`Ear`): solo si a la vista hay algo que siga a la música (`WantSound`). Un vídeo sin nada encima no escucha.
- Sonar (`Voice`): la pista se descodifica una vez y, si dura menos de 45 s, se queda en memoria y se suelta el descodificador; las largas van por trozos. Windows recibe dos segundos por adelantado, así que un pico de carga no la corta, y el volumen se cambia aparte, al instante.
- Sincronía: cada muestra sabe a qué instante del vídeo corresponde (`Part`) y el vídeo dice cuándo saldrá cada imagen (`link.at`, `link.when`). Una diferencia pequeña se corrige estirando el sonido menos de un 0,3 %; si es la imagen la que se retrasa, se salta un fotograma (`nudge`).
- Bucle: manda la duración del vídeo. Se descuenta el silencio que el códec AAC añade al principio y al final, y el empalme arranca desde la altura a la que acabó la onda.
- Los avisos de Windows (`Bell`) dicen cuándo cambian los altavoces o aparece otro programa sonando; no se pregunta a cada rato.
- Con varias pantallas, `link.covered` dice si el vídeo que suena está tapado aunque se vea otra. Si esa pantalla deja de tener un vídeo, suena el de la siguiente.
- `cede`: 1 calla cuando suena otra cosa; 2 solo baja.

## Galería

Tiene dos partes. Los fondos de la casa viven en otro repositorio, `Light-Wallpapers-Galeria`, y se ven aunque el servidor de cuentas no conteste:

- `indice.tsv`: una línea por fondo con 16 columnas separadas por tabuladores (identificador, tipo —`video`, `imagen` o `creado`—, título, autor, hasta tres categorías separadas por comas, licencia, ancho, alto, segundos, bytes, SHA-256, bytes y SHA-256 de la miniatura, fecha, y bytes y SHA-256 del sonido). La línea `#version<tab>6.1` avisa de versiones nuevas del programa.
- `miniaturas/<identificador>.jpg`, y los archivos en la publicación `fondos`.

Los fondos propios de la galería tienen su descripción en `recursos\galeria`, uno por archivo: la primera línea lleva las categorías y el resto es lo mismo que guarda un `.crea`. La prueba los dibuja todos. Los de la 7.4 en adelante se hacen en `Light-Wallpapers-Galeria-dev`, carpeta `taller`: `fondos.txt` es la lista, `hacer.py` saca los `.crea`, las miniaturas y el índice, y todo el dibujo es propio.

El programa no acepta direcciones del índice: construye las rutas a partir del identificador, solo por https y solo de GitHub, y rechaza lo que no coincida en tamaño y huella. Retirar uno de la casa exige permiso de escritura en ese repositorio y usa la sesión de GitHub CLI (`gh`); el programa no ve ninguna clave. Nada se sube tal cual: el vídeo se vuelve a comprimir, la imagen se vuelve a guardar y las imágenes de una creación se rehacen una a una, así que lo escondido dentro no pasa. Al subir y al bajar, `Looks` mira además los primeros bytes: un archivo que no sea por dentro lo que dice ser se descarta. El lector de creaciones solo admite PNG y JPEG dentro, y pone tope a las capas, al texto y a la memoria. Las descargas de cada fondo de la casa son las que cuenta GitHub.

Las cuentas, lo que sube la gente, los votos, las reseñas y las denuncias van por el servidor de `servidor/`, que está solo en el taller (`servidor\CONTRATO.md` dice qué se pide y qué se contesta; `servidor\README.md`, cómo probarlo y publicarlo). En el programa:

- `comunidad.cpp` es la conexión. La contraseña nunca sale del PC: se estira aquí con PBKDF2 y se rechaza un servidor que pida menos de 600.000 vueltas. La sesión se guarda en `cuenta.dat`, cifrada por Windows para ese usuario, y no entra en las copias. Con ese servidor no se sigue ninguna redirección, para que la clave de la sesión no acabe en otro sitio.
- `json.h` lee las respuestas con topes y `qr.h` dibuja el código de los dos pasos, los dos sin nada de fuera.
- Los códigos que solo se enseñan una vez viven en `G` y se borran con ceros en `Rinse`; `SecretClip` los copia sin que queden en el historial del portapapeles ni viajen a otros equipos.
- `guardado.h` es el guardado en la nube visto desde la ventana: la tarjeta de «Mi perfil», encenderlo, abrirlo en otro PC, traer y guardar solo cuando algo cambia, como mucho una vez cada cinco minutos. Nunca borra nada del PC. Los fondos de la galería no ocupan sitio en la nube: se apuntan y `Regain` los descarga otra vez, hasta 60 por vez. Si aquí faltan muchos de los guardados (`nube_menos`), se para y pregunta. Si el servidor no tiene nube (`nube_sin`), la tarjeta no sale.
- Si el servidor no contesta, `Sh.up` vale 2: se dice en una frase y quedan los fondos de la casa.
- Pruebas: `pruebas\cuentas` recorre todo lo que hace la conexión, `pruebas\json` el lector y `pruebas\qr` el dibujo. La primera necesita el servidor en marcha en el mismo PC (`node pruebas/local.mjs` dentro de `servidor`), recién arrancado, y `FONDO_SERVIDOR` con su dirección.

## Límites

- Windows no ofrece un método oficial para dibujar detrás de los iconos. Una actualización grande podría obligar a retocar `src\desktop.cpp`.
- Los formatos los lee Windows (MP4, MKV, WebM, MOV, AVI, WMV, TS, MPG, GIF, WebP, AVIF, HEIC, TIFF...; algunos dependen de extensiones de la Microsoft Store). Para el resto (FLV, ProRes...) hace falta FFmpeg: el panel ofrece instalarlo con winget.
- YouTube entrega el vídeo troceado (DASH) con una lista de edición, y Windows no lee esa combinación. `EditLists` y `DropEdits`, en `importer.cpp`, la anulan en la copia: no se convierte nada.
- Sin gráfica compatible el programa funciona con el procesador, a menor resolución y 24 fps.
- El programa no está firmado: en otros PC, Windows avisa la primera vez.
- Diagnóstico, con variables de entorno: `FONDO_PRUEBA=1` abre una copia aparte, sin tocar la que está en uso y sin que se oiga; `FONDO_APARTE=1` le dice que está en el escritorio de las pruebas, donde Windows da todas las ventanas por tapadas; `FONDO_TRAZA=1` anota los tiempos en `registro.txt`; `FONDO_PANTALLAS="x,y,ancho,alto,hz;..."` simula pantallas (no cambia la imagen de Windows); `FONDO_SIN_GRAFICA=1` y `FONDO_SIN_FFMPEG=1` simulan un PC sin ellas; `FONDO_IDIOMA=es` o `en` fuerza el idioma; `FONDO_GALERIA=http://127.0.0.1:puerto` usa una galería local; `FONDO_SERVIDOR=http://127.0.0.1:puerto` usa un servidor de cuentas local; `FONDO_VISIBLE=1`, junto a la primera, deja las ventanas a la vista (fuera de la pantalla Windows no enseña lo que pintan); `FONDO_PERFIL=1` apunta en qué se va el procesador; `FONDO_MUSICA=1` dibuja en `--captura` como si sonara música.
