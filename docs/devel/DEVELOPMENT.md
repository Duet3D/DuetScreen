# Development

How to work on DuetScreen. Each part has a page of its own:

| Page | Covers |
| --- | --- |
| [Getting started](GETTING_STARTED.md) | The devcontainer and VS Code |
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
| `install_prerequisites.py` | Installs what the devcontainer has on a machine without it (CI's macOS build) |

What more than one script uses is in `scripts/common/`, and what the build runs, not a person, is in `scripts/internal/`. All of them are checked by pyright in strict mode (`pyright`, as CI does). With [argcomplete](https://github.com/kislyuk/argcomplete), installed with `requirements.txt`, the scripts tab-complete their options and values, such as the presets: source the file for your shell from its startup file, `scripts/completions/duetscreen.bash` from `.bashrc`, `scripts/completions/duetscreen.zsh` from `.zshrc` after `compinit`, or `scripts/completions/duetscreen.fish` from `config.fish`. The devcontainer does this for all three.

## Commit messages

The release notes are made from the commit messages (`scripts/release_notes.py`), so each subject is written:

```
<type>(<scope>): <what changed>
```

- `<type>` is one of `feat` (a new feature), `fix` (a bug fix), `perf` (faster, or less memory), `refactor` (neither, the behaviour unchanged), `docs`, `test` or `chore` (build, CI, scripts, anything else). The release notes list each type under its own heading.
- `<scope>` is the area changed, in lower case, as the release notes show it in bold: a part of the UI (`move`, `dialogs`, `settings`), a part of the code (`comm`, `xml-ui`, `simulator`) or of the repository (`scripts`, `devel`).
- `<what changed>` is in the imperative: "add", not "added" or "adds".
- The body, after a blank line, says why.

Pull requests whose commits don't follow this may be rejected. How agents commit and merge is in [AGENTS.md](../../AGENTS.md#how-work-is-organised).
