# The screen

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


## Hardware Testing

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

### Building

A version of the UI which boots straight into the hardware tests can be created by setting the cmake cache variable `DUETSCREEN_HARDWARE_TEST` to `ON`. This also enables `DUETSCREEN_DEVELOPER_MODE` (required for ADB). The default serial number shown in the test can be set with `DUETSCREEN_HARDWARE_TEST_SERIAL_NUMBER`.

> [!NOTE]
> `ccmake <path_to_build_dir>` can be used to change the CMake cache variables.
> Or `cmake -DDUETSCREEN_HARDWARE_TEST=ON --preset <preset_name>` can be used to set the variable.
> When building for the screen, `scripts/build.py --image --hardware-test <serial_prefix>` sets both.

A hardware test `sdcard.img` and `DuetScreen.tar.gz` can also be built in CI by manually running the **Build Hardware Test** GitHub Action (`.github/workflows/build-hardware-test.yml`).
