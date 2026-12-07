# Updating the screen

Updates come as `DuetScreen.tar.gz` on the [releases page](https://github.com/Duet3D/DuetScreen/releases). Installing one takes a few seconds, then the screen restarts and says whether the update worked.

> [!WARNING]
> Some releases need a newer system image (Buildroot) and the whole microSD card reflashed. The release notes say when, and an update installed from **Files → USB drive** says so too. See [Flash the microSD card](SETUP.md#flash-the-microsd-card).
>
> ![The Buildroot version in a release's notes](images/buildroot_version.png)

## From the internet

When the screen is online it checks for updates and offers to install them. To check yourself, use **Settings → System → Update DuetScreen**.

## From a USB drive

- Put `DuetScreen.tar.gz` in the root of a USB drive and plug it into the screen. The screen offers to install it. On success it writes an empty file called `upgraded` to the drive.
- Or open **Files → USB drive**, tap any `.tar.gz` update file on the drive, then **Update screen**.

## If the UI won't start

Rename the file to `update.tar.gz` and put it in the root of a USB drive or of the microSD card, then power the screen on with it inserted. The file is deleted once the update has installed.

If that fails too, [reflash the microSD card](SETUP.md#flash-the-microsd-card).

## The internal flash (NAND)

Besides the microSD card, the screen has flash memory of its own (NAND). At power-on it starts from the microSD card if one is in the slot, otherwise from the NAND flash.

Each release also has `nand_update.tar.gz`, which writes the release's whole system, DuetScreen included, to the NAND flash. Only a screen started from a microSD card installs it: one running from the NAND flash deletes it without installing it.

1. Start the screen from a microSD card ([Flash the microSD card](SETUP.md#flash-the-microsd-card)).
2. Install `nand_update.tar.gz` from **Files → USB drive** as [any update on a USB drive](#from-a-usb-drive), or rename it to `update.tar.gz` and put it in the root of a USB drive or of the microSD card as when [the UI won't start](#if-the-ui-wont-start).
3. Leave the power on while it installs. The screen goes black and shows **NAND Flash Update**, then each part as it is written: the bootloader (awboot), the device tree (dtb), OP-TEE, the kernel and the system (ubi). A part the flash already holds is skipped ("is up to date"); the system is always written.
4. It ends with **Done!**, and 10 seconds later DuetScreen starts again, still from the microSD card.
5. Turn the screen off, take the microSD card out and turn it on again: it starts from the NAND flash.

The NAND flash gets a fresh system. Settings made on the screen stay on the microSD card, and the setup files read from the microSD card at first boot ([WiFi](SETUP.md#wifi), SSH, the other [boot options](../boot/README.md)) don't apply to it: set it up again from its settings. Later updates install as above, from the internet or a USB drive. When a release needs a newer system image, start the screen from a microSD card flashed with it and install that release's `nand_update.tar.gz`.

If it goes wrong:

- **Error: Failed to write …**: the flash was not fully written, and the screen stays on the message. Turn it off and on again with the microSD card in, and keep running it from the card.
- **Done with bad blocks in: …**: those parts had to be written over blocks of the flash marked bad, so they may not read back correctly. If the screen then won't start without its card, keep running it from the card.
