# Tides

A wallpaper rotation for [Omarchy](https://omarchy.org). Tides rotates your
moving (video) wallpapers by season and time of day. Presets hold the
wallpapers for each season (Fall, Thanksgiving, Christmas, or any you make),
with their own lists for sunrise, sunset and night and how long each one shows.
Pick a wallpaper by hand and it stays for an hour, then the rotation carries on.
It pauses while a game is running.

On the first run, one preset ("Every day") plays every moving wallpaper in your
Omarchy themes, and the Fall, Thanksgiving and Christmas seasons start empty:
add wallpapers to a season and it takes over on its dates. No wallpapers come
with Tides; it plays the ones in `~/.config/omarchy/themes/*/backgrounds/`.

Only moving wallpapers (videos) rotate. A still picture you pick by hand
stays up until you pick a moving one again.

## Parts

- `tides daemon`: the rotation, run by `tides.service` (systemd user unit).
  It writes `~/.local/state/tides/status.json` on every change and listens
  on `$XDG_RUNTIME_DIR/tides.sock`.
- `tides open`: the window, from the app launcher or the bar card.
- `plugin/`: the bar button (`alleriel.tides`), installed to
  `~/.config/omarchy/plugins/alleriel.tides`. Left click opens the card, right
  click skips to the next wallpaper, middle click pauses.

Presets live in `~/.config/tides/config.json`; the rotation reloads it when it
changes. Sunrise and sunset are worked out on the machine from the weather
location, with no network.

## Shortcuts

| Key | Action |
| --- | --- |
| Space | Pause or carry on |
| N / P | Next / previous wallpaper |
| K | Keep this one for the hold time |
| R | Back to the rotation now |
| H | Now page |
| L | All wallpapers |
| , | Settings |
| Up / Down | Previous / next preset |
| 1–4 | All day, sunrise, sunset, night list (preset page) |
| A | Add wallpapers to the list (preset page) |
| Ctrl+N | New preset |
| Ctrl+Z / Ctrl+Shift+Z | Undo / redo |
| ? | All shortcuts |
| Q | Quit the window (the rotation keeps going) |

## Command line

```
tides status [--json]      What is playing and what comes next
tides next | previous
tides pause | resume | toggle
tides keep [minutes]       Keep what is showing
tides play <wallpaper> [minutes]   By number (26), file or id
tides release              End a hold
tides mode <auto|preset>   Follow the seasons, or play one preset
tides list [--json]
```

## Installing

You need Qt 6 (`qt6-base`, `qt6-declarative`, `qt6-multimedia`, `qt6-svg`),
FFmpeg for the wallpaper previews, and CMake; Node.js runs the bar button's tests.

```
sudo pacman -S --needed base-devel cmake qt6-base qt6-declarative qt6-multimedia qt6-svg ffmpeg nodejs
git clone https://github.com/Alleriel/tides.git
cd tides
bin/build
bin/test
cmake --install build --prefix ~/.local
systemctl --user daemon-reload && systemctl --user enable --now tides.service
rsync -a --delete plugin/ ~/.config/omarchy/plugins/alleriel.tides/
```

Then add the Tides button to the bar from the bar's settings, or open Tides
from the app launcher.

## Removing

```
systemctl --user disable --now tides.service
rm -f ~/.local/bin/tides ~/.local/share/applications/tides.desktop \
  ~/.local/share/icons/hicolor/scalable/apps/tides.svg \
  ~/.local/share/systemd/user/tides.service
rm -rf ~/.local/share/licenses/tides ~/.config/omarchy/plugins/alleriel.tides \
  ~/.config/tides ~/.local/state/tides ~/.cache/tides
```

## License

MIT, see [LICENSE](LICENSE).
