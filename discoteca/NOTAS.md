# Discoteca 3DS (nombre provisional)

ListenBrainz y descarga de música en la propia consola, con el aspecto de Nintendo 3DS Sound.

- `make -j9` → `build/Discoteca.cia` y `build/Discoteca.3dsx`. Id 0xF7D5C.
- Clave de ListenBrainz: `3ds/discoteca/token.txt`; si no está, usa la del scrobbler (`3ds/3ds-sound-scrobbler/token.txt`). Sin clave, buscar y bajar funciona.
- La música queda en `Music/Artista/Álbum/NN - Título.m4a` (AAC de 128 kb/s tal como lo da YouTube, sin recomprimir), con título, artista, disco, año y pista, y sin carátula.
- Límites de 3DS Sound: 100 canciones por carpeta y 3000 en total; la app avisa del segundo.
- La cola se guarda: lo que quede a medias sigue la próxima vez. Con descargas pendientes no se duerme al cerrar la tapa.

- START vuelve a Nintendo 3DS Sound (si está). `make OCULTA=1 B=build-oculta` la deja sin icono en el menú HOME: mismo identificador, sustituye a la normal.
- «Escuchar un trozo»: 30 s de la API pública de Deezer (`muestra.c`, minimp3), sin YouTube.
- Error de descarga `YT-xyz`: una letra por intento (los dos primeros, como FourthTube; el tercero, el cliente antiguo): R robot, 4 petición rechazada, V sin identificador, N no disponible, H otro error, C sin conexión, X sin AAC.

## Idiomas
Español, francés o inglés (cualquier otro), según el idioma de la consola. En el código los textos van en español dentro de `_("…")`; `src/idioma.c` tiene las otras dos columnas. Un texto que falte ahí sale en español. `EXTRA=-DIDIOMA=0|1|2` fuerza inglés, español o francés.

## Botones
A elegir, B volver, X descargas, Y lo que ponga abajo a la derecha, L/R cambiar de periodo o de canciones a discos, START a 3DS Sound.

## Código
`main.c` pantallas · `datos.c` hilo que pregunta · `cola.c` descargas · `yt.c` YouTube Music · `lb.c` ListenBrainz · `m4a.c` rehace el M4A · `biblio.c` lo que hay en la tarjeta · `portadas.c` · `herramientas/arte.py` dibujos.

## Pruebas
- `pruebas/prueba.c` en el PC, con servicios reales.
- Azahar: `make B=build-prueba EXTRA="-DSIN_ANCHO -DPRUEBA"`. Lee de la SD virtual `usuario.txt` (usuario público en vez de la clave), `guion.txt` (pulsaciones), `busca.txt` (en vez del teclado) y `audio.txt` («dirección bytes segundos»).
- YouTube no sirve audio a Azahar («not a bot») con ningún cliente, ni a FourthTube. En la consola, FourthTube sí reproduce con visionOS, que es el cliente que se usa aquí.
