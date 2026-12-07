# DuetScreen

[![C/C++ CI](https://github.com/Duet3D/DuetScreen/actions/workflows/test.yml/badge.svg)](https://github.com/Duet3D/DuetScreen/actions/workflows/test.yml)
[![Verify i18n Translations](https://github.com/Duet3D/DuetScreen/actions/workflows/check-i18n.yml/badge.svg)](https://github.com/Duet3D/DuetScreen/actions/workflows/check-i18n.yml)

The touchscreen UI for the [Duet3D screen](https://docs.duet3d.com/Duet3D_hardware/Accessories/DuetScreen). It drives 3D printers, CNC machines and lasers running RepRapFirmware, and builds for Linux and macOS for development.

![A tour of DuetScreen while a job prints: the dashboard, each of Control's tabs (Move, Tools, Bed, Objects, Fans), the Files page, the console and Settings](docs/images/showcase/tour.gif)

## Features

- **Your own dashboard.** Add, move and resize widgets on the screen itself. Widgets fit their content to the space they get. Save layouts by name, and put buttons in the status bar and sidebar. Custom widgets can be created and shared via XML.
- **Jobs.** Start a job from the dashboard and follow it there. Change speed, babystep, pause or cancel from the job status.
- **Control.** Move and jog, tools and heaters with material presets, spindles, fans, bed meshes and object cancelling. Tabs appear only for parts the machine has.
- **Files.** Browse and search jobs and macros. Upload files from a USB drive to the printer.
- **Console.** Send G-code, with a searchable G-code reference.
- **Printer prompts and E-stop.** M291 prompts and the E-stop work from any page.
- **Your look.** Eight themes with light and dark modes, most with editable colours. Three icon styles, portrait mode, a larger UI size and seven languages. Custom themes can be created and shared via XML.
- **Connections.** USB, WiFi, Ethernet or UART to a standalone Duet; the DSF API to a Duet with an SBC.

<img src="docs/images/showcase/customise.gif" width="49%" alt="Customising a tool changer's dashboard: the temperature graph removed, the tools list resized, and heater gauges added beside it"> <img src="docs/images/showcase/job_controls.gif" width="49%" alt="The speed factor, babystepping, pausing, resuming and cancelling from the job status">

<img src="docs/images/showcase/move.gif" width="49%" alt="Homing, jogging and setting Z from its tile on the Move tab"> <img src="docs/images/showcase/spindle.gif" width="49%" alt="A CNC spindle: its tool selected, a speed chosen, started, stopped and run in reverse">

<img src="docs/images/showcase/files.gif" width="49%" alt="Jobs shown as tiles and a list, sorted by date, searched for by name, and one opened"> <img src="docs/images/showcase/console.gif" width="49%" alt="M115 sent and the printer's reply, then the G-code reference searched for FAN and M106 sent">

<img src="docs/images/showcase/themes.gif" width="49%" alt="The Industrial theme chosen and switched to dark, its colours changed, then the Filled icons"> <img src="docs/images/showcase/portrait.gif" width="49%" alt="The screen turned to portrait, with the sidebar along the bottom">

## Requirements

- A Duet3D screen
- RepRapFirmware 3.6.3 or later

## Quick start

1. Flash `sdcard.img` from the [latest release](https://github.com/Duet3D/DuetScreen/releases/latest) to a microSD card and put it in the screen.
2. Power the screen with 5 V through **5V_IN**, from the same supply as the mainboard.
3. Connect the screen to the mainboard with a USB cable and choose **Settings → Connection → Connect by → USB**.

> [!WARNING]
> The screen takes 5 V only, and its power inputs are not isolated. Read [Power](docs/SETUP.md#power) before wiring it.

To update, put `DuetScreen.tar.gz` from a release on a USB drive and plug it in. An online screen offers updates itself.

## Documentation

| Document | Covers |
| --- | --- |
| [Setup](docs/SETUP.md) | Flashing, power, connecting by USB, network or UART, WiFi, USB ports |
| [Updating](docs/UPDATING.md) | Online, USB drive and recovery updates; when to reflash; installing to the internal flash (NAND) |
| [Configuration](docs/CONFIGURATION.md) | Setting the screen up from `duetscreen.json`; copying settings between screens |
| [Known issues](docs/KNOWN_ISSUES.md) | Bugs and limits not yet fixed, and ways around them |
| [Development](docs/devel/DEVELOPMENT.md) | Setting up, the simulator, building for the screen, tests, debugging, assets, commit messages |
| [XML UI](docs/XML_UI.md) | How the UI is written, and how to change or add screens, widgets and themes |

## Contributing

Contributions are welcome. Start with [Development](docs/devel/DEVELOPMENT.md) and follow its [commit message format](docs/devel/DEVELOPMENT.md#commit-messages). Agents, and the people working with them, also follow [AGENTS.md](AGENTS.md).

## License

[GPL-3.0](LICENSE)
