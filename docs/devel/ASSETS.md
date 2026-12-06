# Assets

## Adding a new language (i18n)
- Language files are located in the `assets/i18n/` directory.
- Each language file is a JSON file with the following structure:
```json
{
  "readable": "English (UK)",
  "translations": {
    "key": "translation",
    "parent_key": {
      "child_key": "child_translation",
      "child_key_2": "child_translation_2"
    }
    ...
}
```
- The `readable` field is the name of the language as it will appear in the language selection dropdown in the GUI.
- The `translations` field is a dictionary of key-value pairs where the key is the identifier used in the code and the value is the translation.
- The language file must be named using the [IETF language tag](https://en.wikipedia.org/wiki/IETF_language_tag) format. For example, `en-GB.json` for English (UK) or `fr-FR.json` for French (France).
- To add a new language, create a new JSON file in the `assets/i18n/` directory with the appropriate structure and name.
- Translation keys support nesting using objects of arbitrary depth. For example, the key `parent_key.child_key` can be used to access the translation for `child_key` under `parent_key`.
- Some translations may include formatting placeholders. The [fmt](https://github.com/fmtlib/fmt) library is used for string formatting. A good reference for the formatting syntax can be found [here](https://hackingcpp.com/cpp/libs/fmt.html).
  - The [en-GB.json](../../assets/i18n/en-GB.json) file contains the reference implementation for all formatting placeholders. If the order of the placeholders needs to be changed for a specific language, this can be done by changing the order of the placeholders in the translation string and adding the appropriate index to the placeholder.
  ```json
  {
    "example": "This is an example of a placeholder: {:s}, and another one: {:d}",
    "example_reordered": "This is an example of a placeholder: {1:d}, and another one: {0:s}"
  }
  ```

> [!NOTE]
> The language files are loaded at runtime without need to be compiled into the binary. When simulating on PC, the language files are loaded from the `assets/i18n/` directory in the project. When running on the Duet3D screen, the language files are loaded from the `/etc/assets/i18n/` directory.

Running `scripts/manage_translations.py` will check for missing translation keys in the language files and prompt the user to enter translations for any missing keys. This can be used to easily keep the language files up to date with the code.
Use `scripts/manage_translations.py --help` for more information on how to use the script.

When a change adds, renames or removes a key in `en-GB.json`, it makes the same change in every other language file, keeping each translation's formatting placeholders in step with the English, and is checked with `scripts/manage_translations.py --show-keys`, which only reports (CI runs it too). An action offered to users needs its `tr.actions.*` title in every language.

The console's G-codes and their descriptions (`gcodes` in the language files) are made by `scripts/generate_gcodes.py` from [MonacoTokens](https://github.com/Duet3D/MonacoTokens), the G-code dictionary of Duet Web Control's editor. It keeps a language's own translation of a description.

## Icons and icon sets
- Icon sets are the subdirectories of `assets/icons/` (other than `examples/` and `hardware_test/`). The user chooses one
  under `Settings > Display > Icons`.
- Every set has the same icons, under the same names, each a white 90x90 PNG whose shape is its alpha channel. The
  colour doesn't matter: icons are recoloured at runtime to match the theme.
- An icon is named for what it means where it is used (`fan.png`, `estop.png`, `heightmap.png`), not for its picture.
- The sets are made by `scripts/generate_icons.py`, from icon fonts it downloads at pinned versions (Material Symbols,
  Phosphor), plus a few pictures it draws itself for what no font has (a nozzle, extruding, a heated bed, a bed mesh,
  babystepping down and up).
  To change or add an icon, change `ICONS` in the script and run it; it writes every set. `--sheet <png>` also writes
  a contact sheet of every icon in every set to look over.
- To add a set, add it to `SETS` in the script, and a human readable name for it in the `i18n` language files under
  `theme.icon_sets.{icon_set_folder_name}` (e.g. `theme.icon_sets.example` for a set called `example`).
- The tests check that every icon the UI names exists, in every set.

## Adding a new font
- Fonts are located in the `assets/fonts/` directory.
- A font can be a `.ttf` or a compiled `.bin` lvgl font file.
- Some themes set different weights for different UI elements. For this to be supported, the font must be a variable weight `.ttf` font.
  - These fonts contain multiple weights in a single file and allow the weight to be changed at runtime.
  - https://fonts.google.com/?categoryFilters=Technology:%2FTechnology%2FVariable is a good source for variable weight fonts.
- To add a new font, add the font file to the `assets/fonts/` directory.
- The font can be selected in the GUI settings under `Settings > Display > Font`

## Adding assets to the DuetScreen
The above sections describe how to add assets to the project which will then be included in the `DuetScreen.tar.gz` file in the next release or manual build. If you want to add or update assets at runtime without needing to rebuild the project, you can do any of the following:
1. Remove the SD card from the DuetScreen and insert it into a PC that is capable of reading ext4 file systems. Then copy the new/updated assets to the appropriate directories under `/etc/assets/` on the SD card. Reinsert the SD card into the DuetScreen and reboot.
2. Sync the assets to the screen over the network with `scripts/screen.py <duetscreen_ip> push assets`, which copies only the changed files and restarts DuetScreen.
    - This requires SSH to be enabled on the DuetScreen.
3. Create a `DuetScreen.tar.gz` file with `scripts/create_upgrade.py --skip-binary`, and use it to update the screen via the GUI upgrade process.
    - This will only update the assets and not the binary.
    - Note that this process will first delete all existing assets on the screen before copying the new ones.
