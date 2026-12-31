# 3DS Sound Scrobbler

Plugin 3GX de Luma que envía a ListenBrainz lo que se escucha en Nintendo 3DS Sound (solo EUR, `0004001000022500`). Además, SELECT abre un temporizador de apagado. No cambia el código de la aplicación (solo desvía tres punteros mientras el panel está abierto) y convive con el `code.ips` de la carpeta Music.

## Instalar
1. Copiar el zip de la publicación a la raíz de la SD.
2. Guardar el token (listenbrainz.org > Settings) en `/3ds/3ds-sound-scrobbler/token.txt`.
3. Rosalina (L + abajo + SELECT) > Plugin Loader: [Enabled].

Quitar: borrar `/luma/plugins/0004001000022500/`.

## Temporizador de apagado
SELECT solo, al soltarlo, abre el panel en la pantalla de abajo; la música sigue. 15, 30, 45, 60, 90 min o Desactivar: cruceta y A, o tocando. La opción se aplica al momento. B, SELECT o «Volver» cierran; también se cierra solo a los 30 s sin tocarlo o si la aplicación deja de dibujar (tapa, menú HOME).
El color es el que haya elegido el usuario en 3DS Sound: se toma de la pantalla cada vez que se abre.

- **Al vencer:** cierra el panel, intenta enviar lo pendiente (25 s como mucho), espera a que termine cualquier escritura en la SD, impide que empiece otra y pide el apagado. La cola se guarda en la SD al contar cada canción, así que cortar el envío no pierde nada.
- **Apagado:** `PTMSYSM_ShutdownAsync` con 14 s, lo mismo que hace el sistema (`NSS:ShutdownAsync`): PM avisa a todos los procesos, los cierra y el MCU corta la corriente. Pueden pasar hasta 14 s con la música sonando. Si a los 30 s sigue encendida: notificación 0x203 (el «Power off» de Rosalina) y después `ns:s`. Cada intento fallido queda en `log.txt` como `shutdown N código` (código 0 = aceptado, pero no se apagó).
- **Tapa cerrada:** cuenta con el reloj de la consola. Si 3DS Sound sigue sonando, se apaga a su hora. Si la consola se durmió y se abre más de 5 min tarde, no se apaga (`timer expired while asleep`).
- **Salir de 3DS Sound** lo cancela: el plugin se descarga con la aplicación. En el menú HOME con 3DS Sound en pausa sigue contando y apaga igual; ahí SELECT no hace nada.
- **Sin panel:** `make SIN_PANEL=1` usa el mensaje de Luma. SELECT avanza por las opciones; si ya hay uno en marcha, la primera pulsación solo enseña lo que queda. Ese mensaje **para la aplicación y la música** mientras se ve (`menuEnter` de Rosalina bloquea los hilos de aplicación y DSP). También es lo que sale si el panel no puede abrirse.

## START: a Discoteca 3DS y vuelta
Sin Discoteca instalada no hace nada. `make SIN_DISCOTECA=1` lo quita. START solo, al soltarlo, enseña «Abriendo Discoteca...», espera a que acabe cualquier escritura en la SD y pide al sistema el cambio de aplicación (`src/salto.c`, el mismo salto de `aptSetChainloader`, con el turno de APT cogido). En Discoteca, START vuelve. El temporizador en marcha se guarda en `temporizador.txt` y sigue al volver; mientras se está en Discoteca nadie apaga. 3DS Sound también lee START (`0x2C1A64` lo traduce a 0x40); no se sabe para qué, y lo recibe igual antes del salto. Aceptado el salto, el plugin cierra 3DS Sound a los 1,2 s: el sistema espera a que se cierre y ella sola tarda más de 15 s. Si falla: `S` y el código. Confirmado en consola (0.3.x).

### Panel por dentro
La aplicación entrega cada imagen en la memoria compartida de GSP a través de un puntero (`0x3C0010+0x60`, función `0x2D5AAC`) y lee botones y toques por otros dos (`0x3BB67C` y `0x3BB684`). Con el panel abierto apuntan a copias del plugin: la aplicación sigue a su ritmo, pero no pinta abajo ni recibe pulsaciones. El panel se entrega a GSP como lo haría ella, con memoria lineal suya (304 KiB, pedida la primera vez). Antes se comprueban nueve instrucciones y constantes del código (`firma` en `src/ui.c`).
SELECT está libre: la única función que lee los botones (`0x2C1A64`) traduce A, B, X, Y, L, R, START, cruceta y botón deslizante, y descarta SELECT.
Letra: M PLUS Rounded 1c (SIL OFL 1.1), ya convertida en `src/fuente.h` con `herramientas/genera_fuente.py`.

## Idiomas
`src/idioma.c`: español, francés o inglés (cualquier otro), según el bloque `0xA0002` de `cfg:u`. Los mensajes de Luma van sin acentos porque su letra solo tiene ASCII. El registro va en inglés.

## Diagnóstico
L+R+SELECT dentro de 3DS Sound: `estado-Hhttp-Qpendientes-Nenviadas-Usin etiquetas-Pcanción (D = ya contada)-Rmotivo-Aminutos-Gpanel`.
Estados: `0` sin intentos aún, `OK`, `K` falta token, `T` token no válido, `V`/`P` ListenBrainz respondió mal, `W` wifi, `S` sockets, `D` DNS, `C` conexión, `A` números aleatorios, `X` certificado (o reloj mal puesto), `H` cifrado, `R` lectura/escritura, `M` memoria, `G` SD.
Motivos: 0 bien, 1 sin reproductor, 2 memoria, 3 nada abierto, 4 no es archivo, 5 ruta, 6 cambiando.
A: minutos para apagarse (0 = desactivado). G, último intento de abrir el panel: 0 bien, 1 código distinto, 2 cerrándose o en HOME, 3 memoria de GSP, 4 memoria de botones, 5 la aplicación no dibuja, 6 sin memoria, 7 sin servicio gráfico.
También en `log.txt`; `queue.tsv` son las pendientes y `rejected.tsv` las que ListenBrainz no admitió.

## Regla
Mitad de la canción o 4 minutos escuchados; mínimo 30 s de duración. La hora se corrige con la del servidor.

## Memoria del reproductor
Puntero en `0x3723EC`: `+0x20` posición ms, `+0x2C` duración ms, `+0x48` ruta UTF-16, `+0x538` canción abierta (`+0x53E` no: es «rehacer efectos» y se apaga al sonar), `+0x54C` origen (0 = archivo). El hilo comprueba la palabra de `0x232E00` y no hace nada si la versión es otra.

## Compilar y probar
`make T3GX=/ruta/3gxtool`, con 3gxtool **v1.3 (57e3160)**: la rama master genera `3GX$0003`, que ninguna versión publicada de Luma (hasta 13.5) admite. Hace falta Luma 13.2 o posterior.
La versión está en `src/version.h` y en `plugin.plgInfo`.
Lógica en PC: `gcc -fsanitize=address,undefined test/test.c src/tags.c src/tracker.c src/queue.c`.
Temporizador: `gcc -fsanitize=address,undefined test/timer_test.c src/timer.c src/panel.c src/idioma.c -lm`.
Ver el panel: `gcc test/panel_png.c src/panel.c src/idioma.c -lm`, y `./a.out salida.ppm 2870E0 30 28 1 -1 2` (color, elegido, quedan, cursor, pulsado, idioma).

## Quitar el destello de Luma al abrir

Opcional: `extras/user_param.bin` (396 bytes) va en `/luma/plugins/` de la SD. Son los
parámetros persistentes del cargador de plugins de Luma 13.5 (`plgloader.c`): magia `PERS`,
`noFlash = 1`, título `0x00022500` y la ruta del plugin. Quita el destello de **todos** los plugins,
pero solo cambia el archivo que se carga en 3DS Sound. Para volver atrás, se borra. Sin probar en consola.
