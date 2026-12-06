# Development

How to work on DuetScreen. Each part has a page of its own:

| Page | Covers |
| --- | --- |
| [Getting started](GETTING_STARTED.md) | The devcontainer, VS Code, and working outside the container |
| [Simulator](SIMULATOR.md) | Building and running DuetScreen on a PC, and the simulated Duet |
| [The screen](SCREEN.md) | Building DuetScreen for the screen, deploying it, and the hardware tests |
| [Testing](TESTING.md) | What a change is tested with, the screenshot tests, tests with the simulated Duet, the showcase GIFs |
| [Debugging](DEBUGGING.md) | gdb on the simulator and the screen, logs, Tracy |
| [Assets](ASSETS.md) | Languages, icons, fonts, and putting assets on a screen |
| [SBOM](SBOM.md) | The Software Bill of Materials |
| [Code rules](CODE_RULES.md) | How the code is written |

## Scripts

Everything is done with the Python scripts in [scripts/](../../scripts); the VS Code tasks run them. Each explains itself with `--help`.

| Script | What it does |
| --- | --- |
| `build.py` | Builds a CMake preset: the simulator and test presets here, the screen's (`T113-*`) with Buildroot, `--image` its SD card image. `--deploy <ip>` puts it on a screen |
| `screen.py` | Starts and stops DuetScreen on a screen, runs it under gdbserver, pushes the assets or a configuration file |
| `run_tests.py` | Builds and runs the tests, then reviews the screenshots they changed (see [Testing](TESTING.md)) |
| `filter_logs.py` | Shows the logs, filtered, from the simulator or a screen (see [Filtering logs](DEBUGGING.md#filtering-logs)) |
| `format.py` | Formats the code with clang-format, or LVGL's with `--lvgl` |
| `create_upgrade.py` | Makes the update archive `out/DuetScreen.tar.gz` |
| `release_notes.py` | Prints a release's notes |
| `generate_gifs.py` | Films the storyboard tests and makes the GIFs of the screen in use in `docs/images/showcase/` (see [Showcase GIFs](TESTING.md#showcase-gifs)) |
| `manage_translations.py` | Checks the translations against `en-GB.json` |
| `generate_*.py` | Make the icon sets, the LVGL wrappers, the object model schema and the console's G-codes |
| `get_object_model_data.py` | Saves a Duet's object model for the tests |
| `install_prerequisites.py` | Installs what is needed outside the devcontainer |

What more than one script uses is in `scripts/common/`, and what the build runs, not a person, is in `scripts/internal/`. All of them are checked by pyright in strict mode (`pyright`, as CI does). With [argcomplete](https://github.com/kislyuk/argcomplete), installed with `requirements.txt`, the scripts tab-complete their options and values, such as the presets: source the file for your shell from its startup file, `scripts/completions/duetscreen.bash` from `.bashrc`, `scripts/completions/duetscreen.zsh` from `.zshrc` after `compinit`, or `scripts/completions/duetscreen.fish` from `config.fish`. The devcontainer does this for all three.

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
