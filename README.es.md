# 3DS Sound Scrobbler

[English](README.md) | Español | [Français](README.fr.md)

Añade tres cosas a Nintendo 3DS Sound en una consola con Luma3DS:

- **ListenBrainz:** la consola envía ella sola las canciones que escuchas a tu perfil de [ListenBrainz](https://listenbrainz.org). Sin wifi, se guardan en la SD y se envían después.
- **Temporizador de apagado:** pulsa SELECT y elige 15, 30, 45, 60 o 90 minutos. La música sigue sonando y, al acabar, la consola se apaga.
- **Discoteca 3DS** (aplicación opcional): tus estadísticas de ListenBrainz, listas hechas para ti, fragmentos para escuchar y descargas a la carpeta `Music`. Con START se abre desde 3DS Sound y con START se vuelve.

Todo está en español, inglés o francés, según el idioma de la consola. Con cualquier otro idioma sale en inglés.

## Qué necesitas

- Una consola **europea**. El plugin solo funciona con el Nintendo 3DS Sound europeo (`0004001000022500`) y no hace nada si el código de la aplicación es otro.
- Luma3DS 13.2 o posterior.
- Para ListenBrainz, una cuenta gratuita.

## Instalar

1. Descarga `3ds-sound-scrobbler-v0.4.0.zip` de [Releases](../../releases) y extráelo en la raíz de la SD.
2. Copia tu token de los [ajustes de ListenBrainz](https://listenbrainz.org/settings/) en un archivo de texto: `/3ds/3ds-sound-scrobbler/token.txt`. Discoteca también lo usa. El temporizador funciona sin él.
3. En el menú de Luma (L + abajo + SELECT), comprueba que **Plugin Loader** pone `[Enabled]`.
4. Opcional: instala `/cias/Discoteca.cia` con FBI y ábrela una vez.

Para quitarlo, borra `/luma/plugins/0004001000022500/scrobbler.3gx` y, si la instalaste, Discoteca.

## Conviene saber

- Una canción cuenta al llegar a la mitad o a los 4 minutos, lo que ocurra antes. Tiene que durar al menos 30 segundos y llevar título y artista en las etiquetas.
- Salir de 3DS Sound cancela el temporizador. Ir a Discoteca y volver, no.
- Luma carga un solo plugin por aplicación, así que no se puede combinar con otro de 3DS Sound.
- Luma muestra un destello al cargar un plugin. Para quitarlo, copia [`extras/user_param.bin`](extras/user_param.bin) en `/luma/plugins/`. Lo quita en todos los plugins.
- El token se guarda en la SD sin cifrar. No compartas ese archivo.
- Para que cargue antes con una SD grande, mira el [parche de la carpeta de música](https://github.com/ctos57/3ds-sound-music-folder-patch). Funcionan juntos.

**Descargas:** salen de YouTube Music, que no las ofrece oficialmente. Pueden incumplir sus condiciones, dejar de funcionar en cualquier momento o ser rechazadas (códigos `YT-…`). Descarga solo música que tengas derecho a copiar.

## Si algo falla

En 3DS Sound, pulsa **L + R + SELECT**. La primera parte del código es el estado de ListenBrainz:

| Código | Significado |
|---|---|
| `OK` | Enviado |
| `0` | Aún no se ha enviado nada |
| `K` | Falta `token.txt` |
| `T` | ListenBrainz rechaza el token |
| `W`, `S`, `D`, `C`, `R` | Problema de conexión; lo vuelve a intentar solo |
| `X` | Problema con el certificado: mira la fecha de la consola |

Si abres una incidencia, incluye el código entero.

## Estado

Probado en una New Nintendo 2DS XL con Luma3DS 13.5: el envío a ListenBrainz, el panel del temporizador y la ida y vuelta a Discoteca. La versión 0.4.0 añade los idiomas, y esa parte solo se ha probado por ahora en un emulador. No se ha probado en otros modelos.

Para compilarlo y ver las licencias, consulta el [README en inglés](README.md#build).

No es oficial ni tiene relación con Nintendo, ListenBrainz, YouTube o Deezer. Úsalo bajo tu responsabilidad.
