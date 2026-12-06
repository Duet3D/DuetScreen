# Simulator

It is possible to simulate the GUI on PC without access to the physical hardware. This can be beneficial for testing and development purposes as it allows for debugging using gdb. 

The easiest way to set up the simulation environment is to use VS Code inside the devcontainer with the provided configurations.

The simulation is only setup to run on Linux or WSL2 on Windows.

The following steps are required to run the GUI on PC:

## Setup udev rules for USB communications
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

### *WSL2 only* Setup USBIPD:
- Attach the Duet as a USB device using usbipd

> [!NOTE]
> The https://marketplace.visualstudio.com/items?itemName=thecreativedodo.usbip-connect extension for VSCode can be used to make this easier.

## Configure the project:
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

## Build the project:
Building is the same command, also the `Build` task, which builds the active CMake preset (`--preset <preset>`). `cmake --preset <preset>` and `cmake --build --preset <preset>` do the same by hand.

## Run the simulation:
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

## The simulated Duet

Without a Duet to hand, connect to the simulated one: **Settings > Connection > Connect by > Simulator**. It answers the screen as a Duet does (the object model with its seqs, file lists and information, G-code replies), and behaves like a machine: heaters trend towards their targets at their heating and cooling rates (their readings a little noisy once there), axes travel at the feed rate, G28 homes and M18 unhomes, a job warms up, prints its layers, pauses, resumes and is cancelled, tools change, M291 shows message boxes, M112 halts it until M999. Its SD card holds its jobs, with thumbnails (unless a job is set without), a few macros and filaments, and example heightmaps made for its bed (tilted, warped, one probed only in a circle); G29 probes a new heightmap.csv and uses it, G29 S1/S2 use one or stop.

While connected to it, **Settings > Connection > Simulated Duet** opens its page, where you choose what it is: a preset to start from (single tool printer, IDEX, tool changer, CNC mill, laser cutter), then each axis, heater, extruder, tool (its heaters, extruders and fans), fan, sensor, spindle and job on its SD card, to edit, add or remove. It can also misbehave, to see how the screen copes: stop answering, be unplugged, answer late, report a status it isn't in (halted, off, …), or show a message box of any mode. What it is is kept with the settings (`simulator` in the settings file); how it behaves starts afresh each time.

It is built only with the `DUETSCREEN_DUET_SIMULATOR` CMake option, which is on by default in simulation, developer mode and test builds, and off in a release build for the screen; without it, its connection method and page are hidden. Its code is in [src/Simulator](../../src/Simulator) (`Config` what it is, `Machine` the machine, `Simulator` the connection); the page is [settings_simulator.xml](../../assets/ui/components/settings/settings_simulator.xml), with `source.simulator.*`, `source.settings.simulator_*` and `actions.simulator.*` (see [XML_UI_API.md](../XML_UI_API.md)).
