# Debugging

## With gdb

| Configuration | Debugs |
| --- | --- |
| **Debug DuetScreen** | the simulator: builds the preset chosen in CMake Tools and starts it under gdb (**Debug DuetScreen - LLDB** under lldb) |
| **Debug GTest**, **Debug GTest (filter prompt)** | the tests, all of them or those a filter picks |
| **Remote Debug DuetScreen** | DuetScreen on a screen: starts it there under gdbserver (`scripts/screen.py <ip_address> gdbserver`) and attaches `gdb-multiarch` to it. Deploy a Debug build first: `scripts/build.py --deploy <ip_address> --debug --no-start` |
| **Remote Debug DuetScreen - Release** | a release build on a screen, with Buildroot's `arm-none-linux-gnueabihf-gdb` |

Breakpoints need a Debug build: the `Simulation` preset (`scripts/build.py --debug`) or `T113-Debug`.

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

DuetScreen logs to:

- **The terminal** it runs in.
- **A file**, `DuetScreen.log`: in the working directory for the simulator, in `/var/log/` on a screen. It is rotated at 10 MB (5 MB on a screen), keeping `DuetScreen.1.log` and `DuetScreen.2.log`. Copy a screen's with `scp root@<ip_address>:/var/log/DuetScreen.log .`.
- **The console page**, from `INFO` up, when **Settings > Developer > Log system messages to the console** is on. It can slow the screen down.
- **Tracy**, in builds with profiling ([Tracing](#tracing)), under its Messages tab, filtered there with comma-separated filters.

**Settings > Developer > Log level** sets the least severe level logged, from `VERBOSE`, `DEBUG`, `INFO`, `WARN`, `ERROR` and `FATAL`: `WARN` logs warnings, errors and fatal errors.

### Filtering logs

At `DEBUG` and `VERBOSE` lines come too fast to read, so filter them with `scripts/filter_logs.py`. Each filter is a case-insensitive regular expression, and a line matching any of them is shown, coloured by level with the matches highlighted. It reads the simulator's logs in the working directory, oldest first, or a screen's over SSH:

```bash
scripts/filter_logs.py Connection Model                 # lines mentioning either
scripts/filter_logs.py --follow "\[ERROR\]"             # errors as they are logged
scripts/filter_logs.py -r <ip_address> -f -o out.log    # follow a screen's log into a file
```

## Seeing what is redrawn

**Settings > Developer > Highlight refreshed areas** outlines and tints each area of the screen for a moment when it is redrawn, in every build: on the simulator, and on a screen without deploying anything else. Use it to find what is redrawn for nothing, or more of the screen than changed. The colour changes with each refresh, so an area that is redrawn all the time flickers.

- An area is what LVGL redraws, which is often larger than what looks different. Areas that overlap may be joined into one, and when more than 32 change at once the whole screen is redrawn.
- Highlighting costs time of its own, since each area is redrawn again to remove its highlight. Turn it off before measuring anything ([Tracing](#tracing)) or reading the system monitor.
- The system monitor and the mouse cursor are drawn on the screen too, so they are highlighted as they change and move.

## Tracing

[Tracy](https://github.com/wolfpld/tracy) shows what DuetScreen spends its time on, live, without stopping it, and every log message (its Messages tab). It costs little, and only while a profiler is connected. It is built in by the presets with profiling, which turn on `DUETSCREEN_ENABLE_PROFILING` and `DUETSCREEN_ENABLE_LV_PROFILING`: `Simulation`, `T113-Debug` and `T113-Release_with_profiling` (`scripts/build.py --deploy <ip_address> --profiling`). Measure timings with the release one: Tracy's zones inflate a debug build's.

![Tracy profiling DuetScreen](../images/DEVELOPMENT/tracy.png)

To profile a screen, the PC running the profiler must be on the same network.

### Running the profiler

The profiler must be the same version as the Tracy client built into DuetScreen, currently **0.15.0** (the [libraries/tracy/](../../libraries/tracy/) submodule). [tools/](../../tools/) has prebuilt copies of it: [tools/linux/tracy-profiler-x86_64.AppImage](../../tools/linux/tracy-profiler-x86_64.AppImage), run directly, and [tools/win32/tracy-profiler.exe](../../tools/win32/tracy-profiler.exe). When the submodule is updated, replace them with the matching release's.

A macOS build and the command line tools (`tracy-capture`, `tracy-csvexport`, …) are on Tracy's [releases page](https://github.com/wolfpld/tracy/releases).

The profiler can also be built from the submodule, following *Building the server* in Tracy's manual ([tracy.tex](../../libraries/tracy/manual/tracy.tex), or the `tracy.pdf` of each release):

```bash
cd libraries/tracy
cmake -B ./profiler/build -S ./profiler -DCMAKE_BUILD_TYPE=Release -DLEGACY=1
cmake --build ./profiler/build --config Release --parallel
./profiler/build/tracy-profiler
```
