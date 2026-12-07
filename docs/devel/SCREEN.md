# The screen

DuetScreen for the screen (a T113) is cross-compiled by [buildroot-duetscreen](https://github.com/Duet3D/buildroot-duetscreen), which builds the screen's whole firmware and has the toolchain.

## Setting up, once

1. Clone buildroot-duetscreen beside this repository, on its `master` branch, and reopen the devcontainer, which mounts it ([Getting started](GETTING_STARTED.md#getting-the-code)).
2. Build Buildroot once, by building the SD card image: `scripts/build.py --image`. The first build takes a long time. Until then there is no cross toolchain, nor the `arm-none-linux-gnueabihf-gdb` that remote debugging of a release build uses: the post-create step only configures Buildroot (`make duet3d_duetscreen_defconfig`).
3. Enable SSH on the screen: put a file called `ssh` in the root of the microSD card before its first boot, and set a password or an `authorized_keys` file ([BOOT.md](https://github.com/Duet3D/buildroot-duetscreen/blob/master/BOOT.md#ssh)).

## Building and deploying

```bash
scripts/build.py --deploy <ip_address>
```

builds DuetScreen with Buildroot, copies it (without its debug symbols) and the assets to the screen, and restarts it there. Only the files that differ from the screen's are copied, and assets no longer in `assets/` are removed from it. The **Deploy DuetScreen - SSH** task does the same, asking for the build type and the address.

| Option | Builds |
| --- | --- |
| none | `T113-Release` |
| `--debug` | `T113-Debug` |
| `--profiling` | `T113-Release_with_profiling`, with Tracy ([Debugging](DEBUGGING.md#tracing)) |
| `--screen` | for the screen, without deploying |
| `--no-start` | deploys, leaving DuetScreen stopped |
| `--clean` | from clean ([when the screen does something the tests don't](DEBUGGING.md#when-the-screen-does-something-the-tests-dont)) |

`scripts/screen.py <ip_address>` controls DuetScreen on a screen: `start`, `stop`, `gdbserver` (for remote debugging, see [Debugging](DEBUGGING.md)), `push assets` (only the assets) and `push config` (replaces its settings with `config.json`).

`scripts/create_upgrade.py` makes the update archive, `out/DuetScreen.tar.gz`, from what Buildroot last built, which a screen installs from its settings or a USB drive; `--skip-binary` leaves DuetScreen out, to update only the assets. Other ways to put assets on a screen are in [Assets](ASSETS.md#putting-assets-on-a-screen).

Building the SD card image also makes buildroot-duetscreen's `output/images/update.tar.gz`, which releases carry as `nand_update.tar.gz`: it writes the screen's whole system to its NAND flash ([The internal flash](../UPDATING.md#the-internal-flash-nand)). buildroot-duetscreen's [genimage.sh](https://github.com/Duet3D/buildroot-duetscreen/blob/master/board/duet3d/duetscreen/scripts/genimage.sh) packs it, and its [post-update](https://github.com/Duet3D/buildroot-duetscreen/blob/master/board/duet3d/duetscreen/bin/post-update) script, run by the update service once the archive is unpacked, writes the NAND partitions `/dev/mtd0` to `/dev/mtd4` (the layout is in [genimage.cfg](https://github.com/Duet3D/buildroot-duetscreen/blob/master/board/duet3d/duetscreen/scripts/genimage.cfg)), and only on a screen started from the microSD card. The archive has no `buildroot_version`, so neither the update service nor DuetScreen's check compares it with the screen's system.

## Hardware tests

The hardware tests check a screen's board works:

- **Touch calibration:** touches land where expected.
- **Dead or stuck pixels:** red, green, blue and white screens.
- **Memory:** the internal NAND flash.
- **WiFi:** the WiFi module is recognised.
- **USB-A:** writes and reads a flash drive.
- **Buzzer and speaker:** each plays a sound.

They start from the developer settings. A build that boots straight into them is made with the CMake option `DUETSCREEN_HARDWARE_TEST=ON`, which also turns on `DUETSCREEN_DEVELOPER_MODE` (needed for ADB); `DUETSCREEN_HARDWARE_TEST_SERIAL_NUMBER` sets the serial number they show first. For the screen, `scripts/build.py --image --hardware-test <serial_prefix>` sets both. CI builds a hardware test `sdcard.img` and `DuetScreen.tar.gz` when the **Build Hardware Test** workflow ([build-hardware-test.yml](../../.github/workflows/build-hardware-test.yml)) is run by hand.
