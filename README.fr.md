# 3DS Sound Scrobbler

[English](README.md) | [Español](README.es.md) | Français

Ajoute trois choses à Nintendo 3DS Sound sur une console équipée de Luma3DS :

- **ListenBrainz :** la console envoie elle-même les morceaux que vous écoutez à votre profil [ListenBrainz](https://listenbrainz.org). Sans Wi-Fi, ils restent sur la carte SD et sont envoyés plus tard.
- **Minuterie d'arrêt :** appuyez sur SELECT et choisissez 15, 30, 45, 60 ou 90 minutes. La musique continue, puis la console s'éteint.
- **Discoteca 3DS** (application facultative) : vos statistiques ListenBrainz, des playlists créées pour vous, des extraits à écouter et des téléchargements vers le dossier `Music`. START l'ouvre depuis 3DS Sound, et START permet d'y revenir.

Tout est en français, en anglais ou en espagnol, selon la langue de la console. Pour toute autre langue, l'anglais est utilisé.

## Il vous faut

- Une console **européenne**. Le plugin ne fonctionne qu'avec le Nintendo 3DS Sound européen (`0004001000022500`) et ne fait rien si le code de l'application est différent.
- Luma3DS 13.2 ou plus récent.
- Pour ListenBrainz, un compte gratuit.

## Installation

1. Téléchargez `3ds-sound-scrobbler-v0.4.0.zip` depuis [Releases](../../releases) et extrayez-le à la racine de la carte SD.
2. Copiez votre jeton depuis les [paramètres ListenBrainz](https://listenbrainz.org/settings/) dans un fichier texte : `/3ds/3ds-sound-scrobbler/token.txt`. Discoteca l'utilise aussi. La minuterie fonctionne sans lui.
3. Dans le menu Luma (L + bas + SELECT), vérifiez que **Plugin Loader** indique `[Enabled]`.
4. Facultatif : installez `/cias/Discoteca.cia` avec FBI et ouvrez-la une fois.

Pour désinstaller, supprimez `/luma/plugins/0004001000022500/scrobbler.3gx` et, le cas échéant, Discoteca.

## Bon à savoir

- Un morceau compte à la moitié ou après 4 minutes, selon ce qui arrive en premier. Il doit durer au moins 30 secondes et avoir un titre et un artiste dans ses étiquettes.
- Quitter 3DS Sound annule la minuterie. Aller dans Discoteca et revenir ne l'annule pas.
- Luma ne charge qu'un plugin par application : celui-ci ne peut pas être combiné avec un autre plugin de 3DS Sound.
- Luma affiche un flash au chargement d'un plugin. Pour le masquer, copiez [`extras/user_param.bin`](extras/user_param.bin) dans `/luma/plugins/`. Cela concerne tous les plugins.
- Le jeton est enregistré en clair sur la carte SD. Ne partagez pas ce fichier.
- Pour accélérer le chargement avec une grande carte SD, voyez le [patch du dossier de musique](https://github.com/ctos57/3ds-sound-music-folder-patch). Ils fonctionnent ensemble.

**Téléchargements :** ils proviennent de YouTube Music, qui ne les propose pas officiellement. Ils peuvent enfreindre ses conditions, cesser de fonctionner à tout moment ou être refusés (codes `YT-…`). Ne téléchargez que la musique que vous avez le droit de copier.

## En cas de problème

Dans 3DS Sound, appuyez sur **L + R + SELECT**. La première partie du code est l'état de ListenBrainz :

| Code | Signification |
|---|---|
| `OK` | Envoyé |
| `0` | Rien n'a encore été envoyé |
| `K` | `token.txt` est absent |
| `T` | ListenBrainz refuse le jeton |
| `W`, `S`, `D`, `C`, `R` | Problème de connexion ; un nouvel essai se fait tout seul |
| `X` | Problème de certificat : vérifiez la date de la console |

Si vous ouvrez un ticket, indiquez le code complet.

## État

Testé sur une New Nintendo 2DS XL avec Luma3DS 13.5 : l'envoi à ListenBrainz, le panneau de la minuterie et l'aller-retour vers Discoteca. La version 0.4.0 ajoute les langues ; cette partie n'a pour l'instant été testée que dans un émulateur. Les autres modèles n'ont pas été testés.

Pour la compilation et les licences, voyez le [README en anglais](README.md#build).

Projet non officiel, sans lien avec Nintendo, ListenBrainz, YouTube ou Deezer. À utiliser à vos risques.
