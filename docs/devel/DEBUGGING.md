# Debugging

> [!NOTE]
> Debugging can be used as an easy way to configure and build the program even if you don't want to use the breakpoint debugging.

The program can be debugged using gdb when running as a simulation or on the physical hardware. lldb can also be used instead of gdb for simulation debugging if preferred.

VSCode has been configured for both of these scenarios.
- To debug the simulation, select the `Debug DuetScreen` configuration in VSCode and start debugging.
- To debug the code running on the physical hardware, select the `Remote Debug DuetScreen` configuration in VSCode and start debugging.
  - This will start the code and attach gdb to it.
  - Deploy a `Debug` build first (`scripts/build.py --deploy <ip_address> --debug`). The configuration stops the code running on the screen before it starts it under gdbserver.

## When the screen does something the tests don't

First suspect a stale object file in Buildroot's build of DuetScreen: copying the sources keeps their modification times, so a file edited just after a build was copied can look older than its object file and is not rebuilt. Check the object file in `buildroot-duetscreen/output/build/duetscreen-HEAD/out/build/<preset>/` (with `objdump`) for the new code, and build with `scripts/build.py --clean --deploy <ip_address>`.

On a running screen (over SSH):

- Touches can be injected by writing 16-byte `input_event` structs to `/dev/input/event1` (the gt9xxnew touch panel, multitouch protocol A, 1024x600).
- The screen's contents are in `/dev/fb0`: 1024x1200 BGRA, a stride of 4096 bytes, the top half shown.
- `gdbserver --attach :3000 $(pidof DuetScreen)` attaches to it; on the host, `gdb-multiarch` on `output/target/usr/bin/DuetScreen` has its symbols but not its types.
- To compare a second build without replacing the installed one, run it with its assets and settings bind-mounted over `/etc/assets` and `/etc/duetscreen.json`, and `umount` them afterwards. The screen's busybox has no `timeout`.
- Never write the USB PHY attributes under `/sys/devices/platform/soc*/4200000.ehci1-controller/` on a running screen: doing so has hung it until it was power cycled.

Code built only for the screen (`T113`) can be syntax-checked without the cross toolchain by compiling it with the `Simulation` preset's `compile_commands.json`, adding `-DT113=1 -DSIMULATION=0` and dropping the precompiled header flags.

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
