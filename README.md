<p align="center"><img src="store/banner_720x320.png" alt="Slashimi on Pebble Time 2 and Pebble Round 2"></p>

<p align="center"><b>English</b> · <a href="README.it.md">Italiano</a></p>

# Slashimi

Time, freshly sliced. An animated pastel watchface for **Pebble Time 2** and **Pebble Round 2**: every minute, six diagonal blades cut the screen and the new time slams into place.

| Pebble Time 2 | Pebble Round 2 | Dark theme |
|:-:|:-:|:-:|
| <img src="store/emery_0_animation.gif" alt="The slash on Pebble Time 2" width="200"> | <img src="store/gabbro_0_animation.gif" alt="The slash on Pebble Round 2" width="228"> | <img src="store/emery_3.png" alt="Dark theme with date and heart rate" width="200"> |

## Install

Get it from the [Pebble appstore](https://apps.repebble.com/5e5d187fe46243f9985c65aa), or download `slashimi.pbw` from the [latest release](https://github.com/Syax89/slashimi/releases/latest) and open it on your phone with the Pebble app.

## Settings

- **Colours**: a new palette every minute, or one of six
- **Dark theme**
- **Two panels**: date, battery, steps, heart rate (Pebble Time 2 only) or nothing
- **Animation**: every minute, every hour or never, at three speeds
- **Shake to replay** and **vibrate when the phone disconnects**, both off by default

The weekday is in Italian when the watch is, otherwise in English. 12h or 24h time follows the watch.

## Build

With the [Pebble SDK](https://developer.repebble.com/sdk/):

```sh
npm install
pebble build
pebble install --emulator emery    # or gabbro
```

| Path | What it is |
|---|---|
| `src/c/slashimi.c` | the watchface |
| `src/pkjs/` | the settings page on the phone (Clay) |
| `resources/images/` | digits and lettering, already slanted; generated |
| `tools/bake.py` | generates those images and `src/c/glyphs.h` |
| `tools/engine.js` | the browser prototype the shapes come from |
| `store/` | screenshots, icons and banner for the appstore |

The digits are bitmaps because Pebble cannot tilt text. For the slash, the old screen is copied once, then every frame decides pixel by pixel whether it shows the new scene, a blade or the old copy.

## Releasing

1. Raise `version` in `package.json` and add a section with the same number to [`CHANGELOG.md`](CHANGELOG.md).
2. Push to `main`.

[`publish.yml`](.github/workflows/publish.yml) builds the package, creates the GitHub release and sends the update to the [Pebble appstore](https://apps.repebble.com/5e5d187fe46243f9985c65aa), live at once. Pushes that keep the version are only built.

## Licence

[PolyForm Noncommercial 1.0.0](LICENSE): use it, study it, change it and share it for any noncommercial purpose. Third-party parts keep their own licences, see [THIRD_PARTY.txt](THIRD_PARTY.txt).
