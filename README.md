# 3DS Sound Scrobbler

English | [Español](README.es.md) | [Français](README.fr.md)

Adds three things to Nintendo 3DS Sound on a console with Luma3DS:

- **ListenBrainz:** the console sends the songs you play to your [ListenBrainz](https://listenbrainz.org) profile by itself. Without Wi-Fi they wait on the SD card and are sent later.
- **Sleep timer:** press SELECT and choose 15, 30, 45, 60 or 90 minutes. The music keeps playing, then the console turns off.
- **Discoteca 3DS** (optional app): your ListenBrainz stats, playlists made for you, song previews and downloads to the `Music` folder. Press START in 3DS Sound to open it, and START to go back.

Everything is in English, Spanish or French, following the console's language. Any other language shows English.

## You need

- A **European** console. The plugin only works with the European Nintendo 3DS Sound (`0004001000022500`) and does nothing if the app's code is different.
- Luma3DS 13.2 or later.
- For ListenBrainz, a free account.

## Install

1. Download `3ds-sound-scrobbler-v0.4.0.zip` from [Releases](../../releases) and extract it to the root of the SD card.
2. Copy your token from [ListenBrainz settings](https://listenbrainz.org/settings/) into a text file: `/3ds/3ds-sound-scrobbler/token.txt`. Discoteca uses it too. The timer works without it.
3. In the Luma menu (L + Down + SELECT), check that **Plugin Loader** says `[Enabled]`.
4. Optional: install `/cias/Discoteca.cia` with FBI and open it once.

To uninstall, delete `/luma/plugins/0004001000022500/scrobbler.3gx` and, if you installed it, Discoteca.

## Good to know

- A song counts after half of it or 4 minutes, whichever comes first. It must last at least 30 seconds and have title and artist tags.
- Leaving 3DS Sound cancels the timer. Going to Discoteca and back doesn't.
- Luma loads one plugin per app, so this can't be combined with another 3DS Sound plugin.
- Luma flashes the screen when a plugin loads. To hide it, copy [`extras/user_param.bin`](extras/user_param.bin) to `/luma/plugins/`. It hides the flash for every plugin.
- The token is stored on the SD card as plain text. Don't share that file.
- To load a big SD card faster, see the [music folder patch](https://github.com/ctos57/3ds-sound-music-folder-patch). They work together.

**Downloads:** they come from YouTube Music, which doesn't offer them officially. They may break its terms, stop working at any time or be refused (`YT-…` codes). Only download music you have the right to copy.

## If something fails

In 3DS Sound, press **L + R + SELECT**. The first part of the code is the ListenBrainz status:

| Code | Meaning |
|---|---|
| `OK` | Sent |
| `0` | Nothing sent yet |
| `K` | `token.txt` is missing |
| `T` | ListenBrainz rejects the token |
| `W`, `S`, `D`, `C`, `R` | Connection problem; it retries by itself |
| `X` | Certificate problem: check the console's date |

Include the whole code if you open an issue.

## Status

Tested on a New Nintendo 2DS XL with Luma3DS 13.5: sending to ListenBrainz, the timer panel, and going to Discoteca and back. Version 0.4.0 adds the languages, and so far that part has only run in an emulator. Other models are untested.

## Build

You need devkitARM, libctru, citro2d, `3ds-mbedtls`, `3ds-curl`, `3ds-zlib`, bannertool, makerom, Python 3 and [3gxtool](https://gitlab.com/thepixellizeross/3gxtool) **v1.3**. Plugins made with its master branch don't load on Luma 13.5 or earlier.

```
make -C plugin T3GX=/path/to/3gxtool
make -C discoteca
```

bannertool and makerom are expected in `$DEVKITPRO/tools/bin`. Technical notes, in Spanish: [plugin](plugin/NOTAS.md), [Discoteca](discoteca/NOTAS.md).

## License

[MIT](LICENSE). Third-party parts keep their own licenses: see [THIRD_PARTY.md](THIRD_PARTY.md).

Unofficial. Not affiliated with Nintendo, ListenBrainz, YouTube or Deezer. Use at your own risk.
