# Assets

What DuetScreen loads at runtime is in [assets/](../../assets): the UI itself (`ui/`, see [XML_UI.md](../XML_UI.md)), languages (`i18n/`), icons (`icons/`), fonts (`fonts/`) and the object model's schema (`object_model/`). The simulator reads them from `assets/`, a screen from `/etc/assets/`, so they change without rebuilding DuetScreen.

## Languages

Each language is a file in `assets/i18n/`, named by its [IETF language tag](https://en.wikipedia.org/wiki/IETF_language_tag) (`en-GB.json`, `fr-FR.json`). It is JSON with comments: `readable` is the language's name as the language setting lists it, and `translations` holds the texts by key, nested to any depth (`state.idle` is `idle` inside `state`):

```json
{
  "readable": "English (UK)",
  "translations": {
    "state": { /* Printer states */
      "idle": "Idle"
    }
  }
}
```

`en-GB.json` is the reference: every key is there, with its formatting placeholders, formatted by [fmt](https://hackingcpp.com/cpp/libs/fmt.html). A language that needs the values in another order numbers them:

```json
"example": "First {:s}, then {:d}",
"example_reordered": "Then {1:d}, first {0:s}"
```

When a change adds, renames or removes a key in `en-GB.json`, it makes the same change in every other language file, keeping each translation's placeholders in step with the English, and checks them with `scripts/manage_translations.py --show-keys`, which only reports (CI runs it too). An action offered to users needs its `tr.actions.*` title in every language. `--interactive` asks for the translations of missing keys, and `--remove-extra` deletes keys the reference no longer has.

To add a language, copy `en-GB.json` to the new tag's name and translate it.

The console's G-codes and their descriptions (`gcodes`) are made by `scripts/generate_gcodes.py` from [MonacoTokens](https://github.com/Duet3D/MonacoTokens), the G-code dictionary of Duet Web Control's editor; it keeps a language's own translations of the descriptions.

## Icons

An icon set is a folder of `assets/icons/` (other than `examples/` and `hardware_test/`), chosen in **Settings > Display > Icons**. Every set has the same icons under the same names, each a white 90x90 PNG whose shape is its alpha channel: icons are recoloured to the theme at runtime. An icon is named for what it means where it is used (`fan.png`, `estop.png`, `heightmap.png`), not for its picture. The tests check that every icon the UI names is in every set.

The sets are made by `scripts/generate_icons.py`, from icon fonts it downloads at pinned versions (Material Symbols, Phosphor), and a few pictures it draws for what no font has (a nozzle, extruding, a heated bed, a bed mesh, babystepping down and up):

- To change or add an icon, change `ICONS` in the script and run it; it writes every set. `--sheet <png>` also writes a contact sheet of every icon in every set to look over.
- To add a set, add it to `SETS` in the script, and its name to the language files under `theme.icon_sets.<folder>`.

## Fonts

A font is a `.ttf` file, or an LVGL `.bin` font, in `assets/fonts/`, chosen in **Settings > Display > Font**. Themes that give different parts of the UI different weights need a variable-weight `.ttf`, which holds every weight in one file ([Google Fonts](https://fonts.google.com/?categoryFilters=Technology:%2FTechnology%2FVariable) has many).

## Putting assets on a screen

Assets go out with DuetScreen in each update archive. To change a screen's assets without rebuilding:

- `scripts/screen.py <ip_address> push assets` syncs them over SSH, copying only the changed files, and restarts DuetScreen.
- `scripts/create_upgrade.py --skip-binary` makes an update archive of only the assets, installed from the screen's settings. It deletes the screen's assets before copying the new ones.
- Or copy them to `/etc/assets/` on the screen's SD card from a PC that reads ext4.

## Certificate authorities

`assets/certs/ca-certificates.crt` lists the certificate authorities the screen trusts when it looks for updates on GitHub, as its own system has none. It is Mozilla's list (licensed under MPL 2.0), as Ubuntu's `ca-certificates` package gives it. Authorities change over the years, and the screen can't update itself from GitHub once GitHub uses one that isn't there (a USB drive still can), so bring it up to date before a release. In the devcontainer, once its image has been rebuilt:

```sh
cp /etc/ssl/certs/ca-certificates.crt assets/certs/
```
