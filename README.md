<p><img src="icons/harbour-swell.svg" alt="" width="96"></p>

# Swell

A Sailfish OS controller for BluOS players.

- See what's playing, with cover art, and control playback, seeking,
  shuffle, repeat and volume
- Play, add, rename, reorder and delete presets, also radio stations, and
  switch inputs
- View the play queue, reorder it, remove tracks and save it as a playlist
- Browse your music: library, playlists, radio and streaming services, and
  search
- Choose which inputs are shown, change their name, icon and audio settings, and
  set how Bluetooth behaves
- Change the player's audio settings: tone, balance, output mode, replay gain,
  volume limits and subwoofers
- Rename a player, and set its indicator brightness and how its display shows the
  volume
- Add and remove the network shares of the music library, reindex it, and set artwork
  optimization and server mode
- Group players, with group volume and each player's own volume
- Control playback from the cover and the lock screen
- Restart a player, and update its firmware

Players are found automatically, or added by their address.

<p>
<img src="screenshots/now-playing.png" alt="Now Playing" width="200">
<img src="screenshots/home.png" alt="Home: presets and inputs" width="200">
</p>

## Installing

Download the RPM for your phone from
[Releases](https://github.com/misja/swell/releases): aarch64 for most current
devices, armv7hl for older 32-bit ones.

## Building

Use the [Sailfish SDK](https://docs.sailfishos.org/Tools/Sailfish_SDK/):
open `harbour-swell.pro` in Qt Creator, or run `sfdk build` in the
repository.

## Privacy

Swell connects only to your players and to the servers their artwork comes
from. There is no account, and no data is collected or shared.

## Translations

Swell is available in English, Dutch and German. Translations are in
`translations/`.

## License

MIT. See [LICENSE](LICENSE).

Not affiliated with or endorsed by Lenbrook Industries. BluOS is a
trademark of Lenbrook Industries Limited.
