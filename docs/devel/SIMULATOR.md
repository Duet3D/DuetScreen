# Simulator

The simulator is DuetScreen built for a PC (Linux, or WSL2 on Windows): the same code, showing the screen in a window. It connects to a real Duet over the network or USB, or to the simulated Duet built into it.

## Building and running it

`scripts/build.py` builds it, choosing the CMake preset from its options and configuring it the first time (`--fresh` configures it again from scratch):

| Command | Preset | Is |
| --- | --- | --- |
| `scripts/build.py` | `Simulation-Release` | Release, for trying changes |
| `scripts/build.py --debug` | `Simulation` | Debug, for breakpoints, with Tracy profiling ([Debugging](DEBUGGING.md#tracing)), debug borders, log timestamps and the console's shell |

The `Build` task builds the preset chosen in CMake Tools; `cmake --preset <preset>` and `cmake --build --preset <preset>` do the same by hand. Run the result from the repository root, where it finds `assets/`:

```bash
./out/build/Simulation-Release/DuetScreen
```

The **Debug DuetScreen** configuration builds the chosen preset and starts it under gdb in one step ([Debugging](DEBUGGING.md)).

## Connecting to a Duet over USB

Over the network needs nothing more. Over USB, the host has to let the container use the Duet's serial device:

1. **On the host**, not in the container (udev doesn't run there), install the udev rules and join `plugdev`:

   ```bash
   sudo bash -c 'cat ./config/99-usb.rules > /etc/udev/rules.d/99-usb.rules'
   sudo service udev restart
   sudo usermod -aG plugdev $USER
   ```

2. On WSL2, attach the Duet to WSL with usbipd first (the [USBIP Connect](https://marketplace.visualstudio.com/items?itemName=thecreativedodo.usbip-connect) extension does it from VS Code).
3. Pass the device to the container in `.devcontainer/docker-compose.yml`, then rebuild the container:

   ```yaml
   services:
     dev:
       devices:
         - /dev/ttyACM0:/dev/ttyACM0
   ```

The device must exist when the container starts: one plugged in later isn't seen until the container restarts. Alternatively, run the simulator on the host.

## The simulated Duet

Without a Duet to hand, connect to the simulated one: **Settings > Connection > Connect by > Simulator**. It answers the screen as a Duet does (the object model with its seqs, file lists and information, G-code replies), and behaves like a machine: heaters trend towards their targets at their heating and cooling rates (their readings a little noisy once there), axes travel at the feed rate, G28 homes and M18 unhomes, a job warms up, prints its layers, pauses, resumes and is cancelled, tools change, M291 shows message boxes, M112 halts it until M999. Its SD card holds its jobs, with thumbnails (unless a job is set without), a few macros and filaments, and example heightmaps made for its bed (tilted, warped, one probed only in a circle); G29 probes a new heightmap.csv and uses it, G29 S1/S2 use one or stop.

While connected to it, **Settings > Connection > Simulated Duet** opens its page, where you choose what it is: a preset to start from (single tool printer, IDEX, tool changer, CNC mill, laser cutter), then each axis, heater, extruder, tool (its heaters, extruders and fans), fan, sensor, spindle and job on its SD card, to edit, add or remove. It can also misbehave, to see how the screen copes: stop answering, be unplugged, answer late, report a status it isn't in (halted, off, …), or show a message box of any mode. What it is is kept with the settings (`simulator` in the settings file); how it behaves starts afresh each time.

It is built only with the `DUETSCREEN_DUET_SIMULATOR` CMake option, which is on by default in simulation, developer mode and test builds, and off in a release build for the screen; without it, its connection method and page are hidden. Its code is in [src/Simulator](../../src/Simulator) (`Config` what it is, `Machine` the machine, `Simulator` the connection); the page is [settings_simulator.xml](../../assets/ui/components/settings/settings_simulator.xml), with `source.simulator.*`, `source.settings.simulator_*` and `actions.simulator.*` (see [XML_UI_API.md](../XML_UI_API.md)). Tests use it too ([Testing](TESTING.md#tests-with-the-simulated-duet)).
