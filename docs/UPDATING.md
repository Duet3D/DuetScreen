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
