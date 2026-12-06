# Development

## Get started

This project is developed and tested in the included devcontainer on Ubuntu 24.04 LTS. The supported setup is VS Code + Docker via the files in `.devcontainer/`.

It might be possible to develop on other Linux distributions or operating systems, or to work outside the devcontainer, but that is not the primary workflow documented here.

Clone the project and the related sub modules:

```bash
git clone --recursive https://github.com/Duet3D/DuetScreen.git
```
or
```bash
git clone --recursive git@github.com:Duet3D/DuetScreen.git
```

> [!WARNING]
> The project uses Git Submodules. When cloning the project or checking out a branch/commit, make sure to run `git submodule update --init --recursive` to ensure that the submodules are checked out to the correct commit.

The devcontainer installs the required build tools, Python dependencies, and `gcc-15` automatically. You only need to install `gcc-15` yourself if you deliberately build the simulation outside the devcontainer.

## Setting up VSCode

The project is set up to use VS Code as the development environment. The project uses CMake and can be built entirely from a CLI, but the intended workflow is to do that from inside the devcontainer.

The following host tools are required:
- A Linux host, or Windows with WSL2
  - On Windows, use Docker Desktop with the WSL2 backend and open this repository from inside the WSL2 filesystem. The devcontainer setup runs a `bash` script on the host before the container is created, and the GUI simulation needs the host X11 socket, neither of which are available when opening the folder from Windows directly.
- Docker Engine (Linux) or Docker Desktop with the WSL2 backend (Windows)
- VS Code

The following VS Code extensions are required on the host:
- [C/C++](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools)
- [CMake Tools](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cmake-tools)
- [Dev Containers](https://marketplace.visualstudio.com/items?itemName=ms-vscode-remote.remote-containers)

These extensions are recommended but not required:
- [Smart File Templates](https://marketplace.visualstudio.com/items?itemName=TrevorNesbitt.smart-file-templates)
- [LLDB](https://marketplace.visualstudio.com/items?itemName=vadimcn.vscode-lldb)

If you want to upload or debug code running on the physical screen, clone [buildroot-duetscreen](https://github.com/Duet3D/buildroot-duetscreen) as a sibling of this repository before opening the devcontainer:

```text
parent-folder/
├── DuetScreen/
└── buildroot-duetscreen/
```

When the folder layout matches this structure, the devcontainer automatically bind mounts `../buildroot-duetscreen` to `/workspaces/buildroot-duetscreen` and the existing T113 tasks work without extra VS Code settings.

## Devcontainer

This repository includes a devcontainer under `.devcontainer/` for Linux development in Docker.

1. Clone this repository with submodules.
2. Optionally clone `buildroot-duetscreen` next to it if you need T113 build, deploy, or remote debug tasks.
3. Open the `DuetScreen` folder in VS Code.
4. Run `Dev Containers: Reopen in Container`.
5. Wait for the post-create setup to finish.

The image installs the Python requirements into `/opt/venv`, which the image puts first on `PATH`. `python3`, `cmake` and `astyle` therefore resolve to it without activating a virtualenv; there is no `env/` in the workspace.

If a folder named `buildroot-duetscreen` exists in the parent directory of this repository, the devcontainer setup automatically bind mounts it at `/workspaces/buildroot-duetscreen`.

The scripts find it there, beside this repository, and the remote debug configurations through `${config:buildroot_path}`, which is set to `/workspaces/buildroot-duetscreen`.

If the sibling checkout is missing, `buildroot_path` still points at `/workspaces/buildroot-duetscreen`, which will not exist. The T113 build, deploy and remote debug tasks then fail with an error about a missing working directory. The post-create step prints a warning when this happens — clone `buildroot-duetscreen` next to this repository and rebuild the devcontainer to fix it.

You do not need to run `scripts/install_prerequisites.py` when using the devcontainer. It also sets up tab completion of the scripts in bash, zsh and fish (see [Scripts](#scripts)).

### Working outside the devcontainer

The scripts look for Buildroot beside this repository, or where `BUILDROOT_WORKSPACE` says. The launch configurations that debug the physical screen reference `${config:buildroot_path}`. The devcontainer sets this automatically; outside the container you must set it yourself or they abort with an unresolvable-variable error. Create `.vscode/settings.json` with at least:

```json
{
    "buildroot_path": "/absolute/path/to/buildroot-duetscreen"
}
```

The tasks and presets call `python3` and `cmake` from `PATH`. Outside the container, create the virtualenv with [scripts/install_prerequisites.py](../../scripts/install_prerequisites.py) and activate it (`source env/bin/activate`) before starting VS Code, so they resolve to it.

The screen's IP address is no longer a setting — the tasks and launch configurations prompt for it when they run, and remember it.

## Scripts

Everything is done with the Python scripts in [scripts/](../../scripts); the VS Code tasks run them. Each explains itself with `--help`.

| Script | What it does |
| --- | --- |
| `build.py` | Builds a CMake preset: the simulator and test presets here, the screen's (`T113-*`) with Buildroot, `--image` its SD card image. `--deploy <ip>` puts it on a screen |
| `screen.py` | Starts and stops DuetScreen on a screen, runs it under gdbserver, pushes the assets or a configuration file |
| `run_tests.py` | Builds and runs the tests, then reviews the screenshots they changed (see [Testing](#testing)) |
| `filter_logs.py` | Shows the logs, filtered, from the simulator or a screen (see [Filtering logs](#filtering-logs)) |
| `format.py` | Formats the code with clang-format, or LVGL's with `--lvgl` |
| `create_upgrade.py` | Makes the update archive `out/DuetScreen.tar.gz` |
| `release_notes.py` | Prints a release's notes |
| `generate_gifs.py` | Films the storyboard tests and makes the GIFs of the screen in use in `docs/images/showcase/` (see [Showcase GIFs](#showcase-gifs)) |
| `manage_translations.py` | Checks the translations against `en-GB.json` |
| `generate_*.py` | Make the icon sets, the LVGL wrappers, the object model schema and the console's G-codes |
| `get_object_model_data.py` | Saves a Duet's object model for the tests |
| `install_prerequisites.py` | Installs what is needed outside the devcontainer |

What more than one script uses is in `scripts/common/`, and what the build runs, not a person, is in `scripts/internal/`. All of them are checked by pyright in strict mode (`pyright`, as CI does). With [argcomplete](https://github.com/kislyuk/argcomplete), installed with `requirements.txt`, the scripts tab-complete their options and values, such as the presets: source the file for your shell from its startup file, `scripts/completions/duetscreen.bash` from `.bashrc`, `scripts/completions/duetscreen.zsh` from `.zshrc` after `compinit`, or `scripts/completions/duetscreen.fish` from `config.fish`. The devcontainer does this for all three.

## Simulating

It is possible to simulate the GUI on PC without access to the physical hardware. This can be beneficial for testing and development purposes as it allows for debugging using gdb. 

The easiest way to set up the simulation environment is to use VS Code inside the devcontainer with the provided configurations.

The simulation is only setup to run on Linux or WSL2 on Windows.

The following steps are required to run the GUI on PC:

### Setup udev rules for USB communications
> [!NOTE]
> This step is only required if you want to communicate between the PC and the Duet3D mainboard via USB. This is not required for simulating the GUI on PC.
> If you want to skip this step, you can communicate with the Duet3D mainboard via WiFi instead.

> [!IMPORTANT]
> These commands must be run **on the host**, not inside the devcontainer. udev does not run in the container, and the container is not given access to `/dev/ttyACM*` by default.

```bash
sudo bash -c 'cat ./config/99-usb.rules > /etc/udev/rules.d/99-usb.rules'
sudo service udev restart
sudo usermod -aG plugdev $USER
```

To then use the serial device from inside the devcontainer, add the device to `.devcontainer/docker-compose.yml` before rebuilding the container:

```yaml
services:
  dev:
    devices:
      - /dev/ttyACM0:/dev/ttyACM0
```

The device must exist on the host when the container starts; devices plugged in afterwards are not visible to the running container. Alternatively, run the simulation on the host rather than in the container when you need USB access.

#### *WSL2 only* Setup USBIPD:
- Attach the Duet as a USB device using usbipd

> [!NOTE]
> The https://marketplace.visualstudio.com/items?itemName=thecreativedodo.usbip-connect extension for VSCode can be used to make this easier.

### Configure the project:
> [!NOTE]
> Configuring and building the project can be skipped if you intend to debug the code since it can be done by running the `Debug DuetScreen` debug configuration in VSCode.

A number of CMake presets are provided for different configurations. The 2 main ones for simulation are: `Simulation` and `Simulation-Release`. If you want to have breakpoint debugging and performance/memory overlays enabled, use the `Simulation` preset, otherwise use the `Simulation-Release` preset.

`scripts/build.py` chooses the preset from its options, and configures it the first time it builds it (`--fresh` configures it again from scratch). `--debug` builds `Simulation`:
```bash
scripts/build.py --debug
```
or, without it, the release configuration `Simulation-Release`, without performance and memory overlays (breakpoint debugging won't work):
```bash
scripts/build.py
```

### Build the project:
Building is the same command, also the `Build` task, which builds the active CMake preset (`--preset <preset>`). `cmake --preset <preset>` and `cmake --build --preset <preset>` do the same by hand.

### Run the simulation:
The built binary can be found in the `out/build/<preset_name>/` directory. Run it using:
```bash
./out/build/Simulation/DuetScreen
```
or
```bash
./out/build/Simulation-Release/DuetScreen
```

If you are intentionally building outside the devcontainer, install the native dependencies first:

```bash
scripts/install_prerequisites.py
```

### The simulated Duet

Without a Duet to hand, connect to the simulated one: **Settings > Connection > Connect by > Simulator**. It answers the screen as a Duet does (the object model with its seqs, file lists and information, G-code replies), and behaves like a machine: heaters trend towards their targets at their heating and cooling rates (their readings a little noisy once there), axes travel at the feed rate, G28 homes and M18 unhomes, a job warms up, prints its layers, pauses, resumes and is cancelled, tools change, M291 shows message boxes, M112 halts it until M999. Its SD card holds its jobs, with thumbnails (unless a job is set without), a few macros and filaments, and example heightmaps made for its bed (tilted, warped, one probed only in a circle); G29 probes a new heightmap.csv and uses it, G29 S1/S2 use one or stop.

While connected to it, **Settings > Connection > Simulated Duet** opens its page, where you choose what it is: a preset to start from (single tool printer, IDEX, tool changer, CNC mill, laser cutter), then each axis, heater, extruder, tool (its heaters, extruders and fans), fan, sensor, spindle and job on its SD card, to edit, add or remove. It can also misbehave, to see how the screen copes: stop answering, be unplugged, answer late, report a status it isn't in (halted, off, …), or show a message box of any mode. What it is is kept with the settings (`simulator` in the settings file); how it behaves starts afresh each time.

It is built only with the `DUETSCREEN_DUET_SIMULATOR` CMake option, which is on by default in simulation, developer mode and test builds, and off in a release build for the screen; without it, its connection method and page are hidden. Its code is in [src/Simulator](../../src/Simulator) (`Config` what it is, `Machine` the machine, `Simulator` the connection); the page is [settings_simulator.xml](../../assets/ui/components/settings/settings_simulator.xml), with `source.simulator.*`, `source.settings.simulator_*` and `actions.simulator.*` (see [XML_UI_API.md](../XML_UI_API.md)).

## Building for the Duet3D screen
1. Clone the [buildroot-duetscreen](https://github.com/Duet3D/buildroot-duetscreen) project next to this repository.
2. Checkout the `master` branch.
3. Reopen `DuetScreen` in the devcontainer so the sibling buildroot checkout is mounted automatically.
4. Build buildroot at least once. The post-create step only runs `make duet3d_duetscreen_defconfig`; the cross toolchain itself (including `output/host/bin/arm-none-linux-gnueabihf-gdb`, which the `Remote Debug DuetScreen` configuration uses) does not exist until buildroot has been built.
    - From a terminal in the container, build the SD card image, which builds everything:
      ```bash
      scripts/build.py --image
      ```
    - This takes a long time on the first run.
5. Enable SSH on the Duet3D screen.
  - You can enable SSH by adding a file called `ssh` to the root of the microSD card on first boot and setting a password or `authorized_keys` file. https://github.com/Duet3D/buildroot-duetscreen/blob/master/BOOT.md#ssh
6. Build and deploy:
    ```bash
    scripts/build.py --deploy <ip_address>
    ```
  - Or run the `Deploy DuetScreen - SSH` task, which prompts for the build type (`Release`, `Release_with_profiling`, or `Debug`) and the screen's IP address.
  - `--debug` builds it as Debug (`T113-Debug`), `--profiling` as Release with profiling (`T113-Release_with_profiling`); without either it is `T113-Release`. `--screen` builds it without deploying it.
  - It builds DuetScreen with Buildroot, then copies it, without its debug symbols, and the assets to the screen, and restarts DuetScreen there. Only the files that differ from the screen's are copied, and assets that are no longer in `assets/` are removed from it.
  - `--no-start` leaves DuetScreen stopped; `scripts/screen.py <ip_address> start` starts it.
7. Alternatively, you can start a remote debug session using the `Remote Debug DuetScreen` configuration. This will start the code and attach gdb to it.

### When the screen does something the tests don't

First suspect a stale object file in Buildroot's build of DuetScreen: copying the sources keeps their modification times, so a file edited just after a build was copied can look older than its object file and is not rebuilt. Check the object file in `buildroot-duetscreen/output/build/duetscreen-HEAD/out/build/<preset>/` (with `objdump`) for the new code, and build with `scripts/build.py --clean --deploy <ip_address>`.

On a running screen (over SSH):

- Touches can be injected by writing 16-byte `input_event` structs to `/dev/input/event1` (the gt9xxnew touch panel, multitouch protocol A, 1024x600).
- The screen's contents are in `/dev/fb0`: 1024x1200 BGRA, a stride of 4096 bytes, the top half shown.
- `gdbserver --attach :3000 $(pidof DuetScreen)` attaches to it; on the host, `gdb-multiarch` on `output/target/usr/bin/DuetScreen` has its symbols but not its types.
- To compare a second build without replacing the installed one, run it with its assets and settings bind-mounted over `/etc/assets` and `/etc/duetscreen.json`, and `umount` them afterwards. The screen's busybox has no `timeout`.
- Never write the USB PHY attributes under `/sys/devices/platform/soc*/4200000.ehci1-controller/` on a running screen: doing so has hung it until it was power cycled.

Code built only for the screen (`T113`) can be syntax-checked without the cross toolchain by compiling it with the `Simulation` preset's `compile_commands.json`, adding `-DT113=1 -DSIMULATION=0` and dropping the precompiled header flags.

## Software Bill of Materials (SBOM)

CMake can emit an [SPDX 3.0.1](https://spdx.dev/) Software Bill of Materials describing the
executable and every library linked into it. It is off by default; turn it on with
`DUETSCREEN_GENERATE_SBOM`:

```bash
cmake --preset Simulation-Release -DDUETSCREEN_GENERATE_SBOM=ON
cmake --build --preset Simulation-Release
cmake --install out/build/Simulation-Release
```

The documents land in `<install-prefix>/share/DuetScreen/sbom/`, which for the presets means
`out/install/<preset>/share/DuetScreen/sbom/`:

```
DuetScreen.spdx.json      # DuetScreen, DuetScreen.lib, DuetScreen.themes
lvgl.spdx.json            # one document per third-party library,
spdlog.spdx.json          # each with its own version, licence and origin
...
```

`DuetScreen.spdx.json` is the root document; it records a `dependsOn` relationship for every
library the executable links, including system libraries found through `pkg-config` and
`find_package`.

Notes:

- This needs CMake 4.3 or newer. The pinned version is in [requirements.txt](../../requirements.txt)
  and the presets use whichever `cmake` is first on `PATH`: `/opt/venv/bin/cmake` in the
  devcontainer, or `env/bin/cmake` outside it once the virtualenv created by
  [scripts/install_prerequisites.py](../../scripts/install_prerequisites.py) is activated. On CMake 4.3 and 4.4
  the commands sit behind an experimental feature gate, so configuring prints a
  `CMake Warning (experimental)` per document; `-Wno-experimental` silences them.
- Only dependency **licences** are stated by hand, in
  [cmake/DuetScreenSbom.cmake](../../cmake/DuetScreenSbom.cmake) — nothing upstream publishes them in
  a machine-readable form. Versions and origins are always derived, so they cannot go stale:
  fetched libraries read the `DUETSCREEN_<NAME>_GIT_TAG` / `_URL` variables set next to their
  `FetchContent_Declare` in [libraries/](../../libraries/), and the `lvgl` and `tracy` submodules use
  `git describe` and the remote URL of the checkout. Bumping a dependency therefore updates the
  SBOM on the same line. Linking a new library without declaring its licence fails the configure
  step rather than putting wrong metadata in the SBOM.
- `lvgl` reports the version of its nearest tag, currently `9.3.0`, because the submodule tracks a
  fork that runs ahead of upstream releases — its own `lv_version.h` says `9.5.0`. The exact
  checkout (`v9.3.0-1183-ga2d39cecd`) is recorded in the document's `description` so the
  provenance is not lost to that rounding.
- Enabling the option also adds install rules for the static archives, in an `EXCLUDE_FROM_ALL`
  component, because `install(SBOM)` needs an export set to describe. A plain `cmake --install`
  still installs only the executable and the SBOM; use
  `cmake --install <build-dir> --component sbom-deps` if you want the archives laid out too.
- Two rough edges in the experimental feature, both cosmetic rather than wrong:
  `DuetScreen.spdx.json` refers to each dependency by its export namespace as a metadata-free stub
  (`urn:lvgl:lvgl#Package`), while the dependency's own document ids the same package as
  `urn:lvgl#Package`, so a consumer has to match the two up by name. And `libhv` exports itself
  without a namespace, so configuring warns that it will be "recorded by its bare target name
  without provenance"; its `hv_static.spdx.json` is complete regardless.
- The T113 build runs through buildroot, which uses its own CMake,
  and its install step copies the binary directly instead of running `cmake --install`. Producing
  an on-device SBOM through that path needs buildroot's CMake to be 4.3+ and
  [duetscreen.mk](https://github.com/Duet3D/buildroot-duetscreen/blob/master/package/duetscreen/duetscreen.mk)
  taught to copy the documents.

## Debugging / Running Simulation
> [!NOTE]
> Debugging can be used as an easy way to configure and build the program even if you don't want to use the breakpoint debugging.

The program can be debugged using gdb when running as a simulation or on the physical hardware. lldb can also be used instead of gdb for simulation debugging if preferred.

VSCode has been configured for both of these scenarios.
- To debug the simulation, select the `Debug DuetScreen` configuration in VSCode and start debugging.
- To debug the code running on the physical hardware, select the `Remote Debug DuetScreen` configuration in VSCode and start debugging.
  - This will start the code and attach gdb to it.
  - Deploy a `Debug` build first (`scripts/build.py --deploy <ip_address> --debug`). The configuration stops the code running on the screen before it starts it under gdbserver.

## Commit messages
Commit messages should be in the following format:
```
<type>(<scope>): <short description>
```

Where:
- `<type>` is the type of change being made. Valid types are:
  - `feat`: A new feature
  - `fix`: A bug fix
  - `perf`: A change that makes something faster or use less memory
  - `docs`: Documentation changes
  - `refactor`: Code changes that neither fix a bug nor add a feature
  - `test`: Adding or updating tests
  - `chore`: Changes that are neither a bug fix nor a feature (eg. build scripts, CI/CD, etc.)
- `<scope>` is the area of the code being changed. This can be a specific module
  - Typically this would be the name of a directory in `src/` or `assets/` (eg. `UI`, `Network`, `i18n`, etc.)
  - If the change affects multiple areas of the code, use the scope that is most relevant
- `<short description>` is a brief description of the change being made. This should be written in the imperative mood (eg. "Add feature" not "Added feature" or "Adds feature").
  - Multi-line descriptions are allowed but require a blank line between the short description and the long description.

> [!WARNING]
> The commit message format is used to automatically generate the changelog for the project. Pull Requests that do not follow this format may be rejected.

## Assets

### Adding a new language (i18n)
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

### Icons and icon sets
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

### Adding a new font
- Fonts are located in the `assets/fonts/` directory.
- A font can be a `.ttf` or a compiled `.bin` lvgl font file.
- Some themes set different weights for different UI elements. For this to be supported, the font must be a variable weight `.ttf` font.
  - These fonts contain multiple weights in a single file and allow the weight to be changed at runtime.
  - https://fonts.google.com/?categoryFilters=Technology:%2FTechnology%2FVariable is a good source for variable weight fonts.
- To add a new font, add the font file to the `assets/fonts/` directory.
- The font can be selected in the GUI settings under `Settings > Display > Font`

### Adding assets to the DuetScreen
The above sections describe how to add assets to the project which will then be included in the `DuetScreen.tar.gz` file in the next release or manual build. If you want to add or update assets at runtime without needing to rebuild the project, you can do any of the following:
1. Remove the SD card from the DuetScreen and insert it into a PC that is capable of reading ext4 file systems. Then copy the new/updated assets to the appropriate directories under `/etc/assets/` on the SD card. Reinsert the SD card into the DuetScreen and reboot.
2. Sync the assets to the screen over the network with `scripts/screen.py <duetscreen_ip> push assets`, which copies only the changed files and restarts DuetScreen.
    - This requires SSH to be enabled on the DuetScreen.
3. Create a `DuetScreen.tar.gz` file with `scripts/create_upgrade.py --skip-binary`, and use it to update the screen via the GUI upgrade process.
    - This will only update the assets and not the binary.
    - Note that this process will first delete all existing assets on the screen before copying the new ones.

## Testing

The project is setup to use Google Test (gtest) for unit testing.

### What a change is tested with

- New behaviour comes with tests in the same change, and a fixed bug with a test that failed before the fix. Cover the success case, the boundaries, and at least one failure or edge where the code has one.
- Aim for more than 80 % coverage of the changed code (`scripts/run_tests.py --coverage` writes `tests/report/index.html`). A change that falls short says why, and which paths are untested.
- Test UI with screenshots (`EXPECT_EQUAL_SCREENSHOT`, below), and every arrangement a layout or dialog can choose, not only the default.
- Look at every new or changed reference image before accepting it: nothing may be cut off, and compare it with the reference it replaces (`git show HEAD:<png>`), not only with what looks right.

### Test pitfalls

- Run tests through `scripts/run_tests.py` or `ctest`, which give each test a process of its own. Several tests in one process (`DuetScreen.tests` run directly) leak state into each other: tabs, the simulated Duet's connection, settings (which then appear twice in `docs/XML_UI_API.md`). Regenerate pictures and docs only from such runs.
- `XmlUiApi.ReferenceIsUpToDate` rewrites `docs/XML_UI_API.md` and fails once when it differs, and can exceed CTest's 30 s timeout under load: run it alone.
- Test sources are found when CMake configures, in DuetScreen and in LVGL's own tests: configure again after adding a test file.
- `EXPECT_EQUAL_SCREENSHOT` returns from the test when it fails, so the rest of the test doesn't run.
- The app has an input group and tests don't. A crash about focus or deleting widgets needs one in the test to show up: see `TestHomeView.TappingASortOrderSortsByIt`.
- Change settings in tests with `SettingsSource::set`; a setting changed in storage directly isn't seen.
- Don't call `Model::get()` before `lv_init()` (for example in a fixture's constructor): the model loses its tick timer and graphs never sample.
- glibc reuses freed memory at once, so comparing widget pointers doesn't tell whether a widget was built again.
- Run UI tests from the repository root: assets are found relative to it.
- AddressSanitizer (`-DASAN=ON`) only applies to Debug builds. A Release build with it on isn't sanitised; use valgrind there.
- To prove a picture test can fail, replace its reference with a black PNG. To make a filesystem call fail, a symlink to itself gives `ELOOP` and `chmod 000` gives `EACCES`.
- Delete failed pictures with `find tests/ref_imgs -name "*_err.png" -delete`, never `*_err*`, which also matches references such as `bg_color_error.png`.

### UI testing (image comparison)
The UI has image-based regression tests that render components/views and compare them against validated reference images.

- Test sources: `tests/src/test_cases/UI/`
- Reference images: `tests/ref_imgs/`
- On mismatch, a new image is created next to the reference with the suffix `_err`.
- A missing reference is created from what is drawn.
- `EXPECT_EQUAL_SCREENSHOT(path)` compares the whole screen. `EXPECT_EQUAL_PICTURE(path)` compares the display at whatever size it is: to picture one widget, cut the display down to it with `lv_display_set_resolution()` first (see `src/UI/Xml/Api/ApiImages.cpp`). A picture whose size changed is written as `_err` too.

A test suite would look like this:
```cpp
#include "test_utils/UiTestSuite.h"
#include <gtest/gtest.h>

class MyTestSuite : public UiTestSuite
{
  public:
	MyTestSuite() // run before each test in suite
		: btn("test_button", lv_screen_active())
	{
	}

  ~MyTestSuite() = default; // run after each test in suite

	UI::Button btn;
};

TEST_F(MyTestSuite, Basic) {
    EXPECT_EQUAL_SCREENSHOT("button_basic.png");
}

TEST_F(MyTestSuite, WithText) {
    btn.setText("Click Me");
    EXPECT_EQUAL_SCREENSHOT("button_with_text.png");
}
```

#### How to run
You can run the tests via VS Code or from the terminal.

- VS Code task: Terminal > Run Task… > `Run Tests`
- CLI:
```bash
scripts/run_tests.py
scripts/run_tests.py --filter 'XmlUi.*' --skip-configure
```

The script will:
1) Delete any existing `*_err.*` files in `tests/ref_imgs/`
2) Configure CMake (preset `Test`, or `--preset`), unless `--skip-configure`
3) Build the test binary (`DuetScreen.tests`), unless `--skip-build`
4) Run the tests (via `ctest`)
5) If the run created any reference images or produced any `*_err` images, open a review page in your browser

#### Review UI
The script serves the review page on `127.0.0.1` and opens it with your browser; the address is also printed in the terminal. Nothing needs a display inside the devcontainer: VS Code opens the page on the host and forwards the port.

- Each changed screenshot shows the reference, the new screenshot, the difference, and the new screenshot in grey with the differences in red. **Blink** [B] alternates the reference and the new screenshot in one frame; **Fit** [Z] switches between scaling to the window and the real size.
- A changed screenshot can **update the reference** [Y] or **keep the old reference** [N]. A reference the run created (because none existed) can be **kept** [Y] or **deleted** [N] so the next run writes it again. **Accept all undecided** [A] says yes to the rest, and [U] clears a decision.
- Nothing changes on disk until you press **Finish**. Anything left undecided stays as the test run wrote it. Ctrl+C in the terminal cancels the review without changing anything.

![Example of a failed UI test](../images/DEVELOPMENT/ui_test_example.png)

To answer in the terminal instead, for example over SSH or from an agent, pass `--compare-mode cli`. `--compare-only` skips configuring, building and running, and reviews the `*_err` images already in `tests/ref_imgs/`. `--review-port <port>` fixes the page's port, if you forward it yourself.

#### Prerequisites
- Build tools: cmake, ninja, SDL2, etc. (see Simulating section above)
- Pillow, for the difference images. It is in `requirements.txt` and installed in the devcontainer; without it the page shows only the reference and the new screenshot.

#### Troubleshooting
- If tests fail to run, check that `DuetScreen.tests` exists in `out/build/<preset>/tests/` and that `ctest` is available in PATH.
- If no browser opens, open the address the script prints. Over SSH, forward the port first (fix it with `--review-port`), or use `--compare-mode cli`.


### Tests with the simulated Duet

A test can connect to the simulated Duet (see above) instead of feeding it recorded object models, when what matters is how the screen and a Duet work together. It runs only when the test says, so tests are repeatable: `TestSuite` ([TestSuite.h](../../tests/src/test_utils/TestSuite.h)) has `connectSimulator(config)` (a preset, or a `Sim::Config` of the test's own), `pollSimulator()` (poll it as the screen does, every key read), `sendToSimulator(gcode)` and `simulate(time)` (let time pass, then poll). Every test starts disconnected from it, as the default preset.

```cpp
connectSimulator();
sendToSimulator("G28\nM140 S60");
simulate(std::chrono::seconds(300));
EXPECT_NEAR(OM::Tree::get().root().at("heat.heaters[0].current").number(), 60.0, 0.5);
```

Recorded object models in `tests/object_model/` remain the way to test against a real Duet's exact replies. The simulator's own tests are in [test_simulator.cpp](../../tests/src/test_cases/Simulator/test_simulator.cpp), its page's in [test_simulator_settings.cpp](../../tests/src/test_cases/UI/test_simulator_settings.cpp).

### Showcase GIFs

The animated pictures of the screen in use, in `docs/images/showcase/` (the README and changelog show them), are made from storyboard tests in [tests/src/test_cases/UI/Showcase/](../../tests/src/test_cases/UI/Showcase), a file for each part of the UI: the dashboard, Control, Files, the console and Settings. Each uses the home screen as a person does, connected to the simulated Duet, with the UI's animations on: a finger (a pink ring) glides to what it taps, presses it and lets go, drags widgets and sliders, types on the keyboard and the number pad, and swipes or flicks lists to scroll them. Waiting for the printer (heating, printing) is a time-lapse. [Storyboard](../../tests/src/test_utils/Storyboard.h) runs the UI's time 40 ms (a frame) at a time.

Run as any other test, a storyboard films nothing and only checks that its story still works. With `DUETSCREEN_SHOWCASE` naming a folder, each frame that differs from the one before is written there, with how long it shows in `frames.json`. `scripts/generate_gifs.py` builds the tests, films every storyboard afresh into `out/showcase/`, emptied first (each in a process of its own, as CTest runs them, several at once), and makes a GIF of each. A storyboard whose screen turns has frames of both shapes; its GIF centres each on a canvas that holds either.

```bash
scripts/generate_gifs.py                       # build, film and make every GIF
scripts/generate_gifs.py --skip-configure      # without configuring CMake first
scripts/generate_gifs.py --skip-filming move   # only move.gif, from the frames last filmed
```

Run it again whenever the screens it shows change, and look at the GIFs before committing them. A new GIF is a new `TEST_F` on a showcase suite ([ShowcaseSuite](../../tests/src/test_utils/ShowcaseSuite.h)) that starts with `story("<name>")`; the fixture's `tap()`, `drag()`, `scrollTo()`, `type()`, `typeOnPad()` and `wait()` film as they go. What a test does before `story()` (starting a job to show, heating) isn't filmed. A storyboard can't film what LVGL's test display can't do: choosing a rotation in Settings rotates the display, so the portrait storyboard gives the display the portrait resolution instead.

Every picture of the UI in the docs is filmed like this, against the simulated Duet, and a GIF where it shows something being used. Tests fed recorded object models (`tests/object_model/`) make strange-looking screens, so user docs never link the screenshots in `tests/ref_imgs/`.

### Hardware Testing

Hardware testing is used to verify that the PCB hardware is functioning correctly. The following tests are conducted:
- Touchscreen calibration
  - Comparison of touch input coordinates with expected values
- Dead/stuck pixel test
  - Shows Red, Green, Blue, and White screens to check for dead/stuck pixels
- Memory test
  - Validates the internal NAND flash
- WiFi test
  - Validates the internal WiFi module is recognised
- USB-A test
  - Writes and reads data to a flash drive via USB-A port
- Buzzer test
  - Plays a sound through the buzzer to verify functionality
- Speaker test
  - Plays a sound through the speaker to verify functionality

The hardware tests can be started from the developer settings screen.

#### Building

A version of the UI which boots straight into the hardware tests can be created by setting the cmake cache variable `DUETSCREEN_HARDWARE_TEST` to `ON`. This also enables `DUETSCREEN_DEVELOPER_MODE` (required for ADB). The default serial number shown in the test can be set with `DUETSCREEN_HARDWARE_TEST_SERIAL_NUMBER`.

> [!NOTE]
> `ccmake <path_to_build_dir>` can be used to change the CMake cache variables.
> Or `cmake -DDUETSCREEN_HARDWARE_TEST=ON --preset <preset_name>` can be used to set the variable.
> When building for the screen, `scripts/build.py --image --hardware-test <serial_prefix>` sets both.

A hardware test `sdcard.img` and `DuetScreen.tar.gz` can also be built in CI by manually running the **Build Hardware Test** GitHub Action (`.github/workflows/build-hardware-test.yml`).

## Logs
The code generates logs that are output to 3 places:
1. The console
2. A log file:
    - The log file is located in the `/var/log/` directory on the Duet3D screen.
    - The log file is located in the working directory when starting the simulation on PC.
    - The log file is called `DuetScreen.log`.
    - The log file is rotated after it exceeds a certain size (~5-10MB).
3. The GUI:
  - This needs to be enabled in the GUI settings.
  - Only `WARN` and `ERROR` messages are shown in the GUI to prevent lag.

### Log levels
The log levels are as follows:
- `VERBOSE`: All messages are shown. This is useful for very fine grained debugging but should generally not be needed.
- `DEBUG`: Debug messages are shown. This is useful for general debugging.
- `INFO`: Informational messages are shown. This is useful for general information.
- `WARN`: Warning messages are shown. These represent issues that may require attention.
- `ERROR`: Error messages are shown. These represent when something has failed unexpectedly (ie a network request).
- `FATAL`: Fatal messages are shown. These represent events that the program cannot recover from.

All messages more severe than the selected log level are shown. For example, if the log level is set to `WARN`, then all `WARN` and `ERROR` messages are shown.


### Filtering logs
If you want to view the logs with a GUI, you can follow the instructions in [Tracing](#tracing) to use the tracy profiler. The logs are available under the "Messages" tab in tracy. This works for both simulation and code running on the Duet3D screen (if `DUETSCREEN_ENABLE_PROFILING` is `ON`). Comma separated filters can be applied to the logs in tracy.

If you want to filter the logs and have the output as text, you can use the `scripts/filter_logs.py` script.

When using `DEBUG` and `VERBOSE` log levels, the logs are generated too fast to be useful. Since you generally only want to see the logs from a part of the code, you can use the `scripts/filter_logs.py` script to filter the logs.

This script works for both the simulation and code running on the Duet3D screen.

Arguments:
- `--follow`, `-f`: Follow the log file. This will show new log messages as they are added to the file. The code will not exit until the user presses `Ctrl+C`.
- `--remote`, `-r`: The IP address of a Duet3D screen to read the log files from, over SSH.
- `--output`, `-o`: An optional output file. If not specified, the output will be printed to the console.
- `filters`: all remaining arguments are used as filters. Multiple filters can be used. The filters are case insensitive and space separated. To use a filter with spaces, use quotes. For example: `"My Filter"`.

Examples:
```bash
# Follow the log file from a Duet3D screen with IP address 192.168.0.20, filter the logs for "My Filter" and "Another Filter", and output to a file called filtered.log
scripts/filter_logs.py --follow --remote 192.168.0.20 --output filtered.log "My Filter" "Another Filter"

# Filter the local log files for "My Filter" and "Another Filter", output just to the console
scripts/filter_logs.py "My Filter" "Another Filter"
```

### Download logs from the Duet3D screen
1. Enable SSH on the Duet3D screen
2. Run `scp root@<ip_address>:/var/log/DuetScreen.log .` to download the log file to the current directory.

### Tracing
Tracing support has been incorporated into the program using [tracy](https://github.com/wolfpld/tracy.git).

This allows the performance and timing of the program to be analysed in real time without using breakpoints or pausing the program. The tracy profiler adds minimal overhead to the DuetScreen program and is only active when a tracy server is connected.

All log messages are also sent to tracy for easy viewing and filtering.

![alt text](../images/DEVELOPMENT/tracy.png)

Tracy can be used when simulating on PC or when running on the physical Duet3D screen.

> [!NOTE]
> The screen must be connected to the same network as the machine running the tracy server.

> [!NOTE]
> Tracy support is only enabled in `Debug` builds by default. For remote deployment, use the `Release_with_profiling` build type in the `Deploy DuetScreen - SSH` task — this uses the `T113-Release_with_profiling` preset which enables both `DUETSCREEN_ENABLE_PROFILING` and `DUETSCREEN_ENABLE_LV_PROFILING`. To enable profiling manually in any other build, set those cmake cache variables to `ON`.

#### Running the tracy profiler
The tracy profiler (the server that DuetScreen connects to) must be the same version as the tracy client built into DuetScreen, currently **0.15.0** (the [libraries/tracy/](../../libraries/tracy/) submodule). Prebuilt copies of the matching profiler are included in [tools/](../../tools/):

| Platform | Profiler |
|---|---|
| Windows | [tools/win32/tracy-profiler.exe](../../tools/win32/tracy-profiler.exe) |
| Linux (x86_64) | [tools/linux/tracy-profiler-x86_64.AppImage](../../tools/linux/tracy-profiler-x86_64.AppImage) |

On Linux run the AppImage directly:
```bash
./tools/linux/tracy-profiler-x86_64.AppImage
```

A macOS build, and the command line tools (`tracy-capture`, `tracy-csvexport`, ...), can be downloaded from the [tracy releases page](https://github.com/wolfpld/tracy/releases). When the submodule is updated, replace the binaries in [tools/](../../tools/) with the ones from the matching release.

The profiler can also be built from source in the [libraries/tracy/](../../libraries/tracy/) directory, following the [tracy build instructions](../../libraries/tracy/manual/tracy.md#buildingserver):
```bash
cd libraries/tracy
cmake -B ./profiler/build -S ./profiler -DCMAKE_BUILD_TYPE=Release -DLEGACY=1
cmake --build ./profiler/build --config Release --parallel
./profiler/build/tracy-profiler
```