# Setting up the screen

## Flash the microSD card

1. Download `sdcard.img` from the [latest release](https://github.com/Duet3D/DuetScreen/releases/latest).
2. Write it to a microSD card with [balenaEtcher](https://etcher.balena.io/) or [Rufus](https://rufus.ie/), or with `dd` on Linux:

   ```bash
   sudo dd if=sdcard.img of=/dev/sdX bs=4M
   ```

   Replace `sdX` with the card's device. Check it first: `dd` overwrites whatever drive you name.
3. Before the first boot you can add files to the card that set the screen up: [WiFi credentials](#wifi), a [static IP address](https://github.com/Duet3D/buildroot-duetscreen/blob/master/BOOT.md#static-ip-address) and [settings](CONFIGURATION.md).
4. Put the card in the screen and power it on.

## Power

| Input | Use |
| --- | --- |
| **5V_IN** | Recommended. |
| **USB-C** | Only if the connected device can supply enough power. Some smart chargers won't power the screen while it is a USB host. A Duet mainboard can't power the screen over USB-C. |
| **UART5** | Legacy PanelDue wiring. Not for new installations. |

> [!WARNING]
> The screen takes **5 V only**. Use a buck converter on a 12 V or 24 V supply, or you will likely damage the screen and anything connected to it.
>
> No input is isolated. If the screen is connected to a mainboard, power both from the same supply.

## Connect to the Duet

Choose the method in **Settings → Connection → Connect by**. USB is recommended: it is the fastest and the simplest to set up.

### USB

1. Connect the screen's USB-A or USB-C port to the mainboard. If you use USB-C, set **USB-C port** to **USB-C Host** (an advanced setting: turn on **Settings → Developer → Show advanced settings**).
2. Choose **USB**.

The screen sends `M575 P0 S0` when it finds a Duet on USB, so the mainboard needs no setup.

### Network (WiFi or Ethernet)

1. Join the screen to the same network as the mainboard: see [WiFi](#wifi), or plug a USB-Ethernet adapter into a USB port.
2. Choose **Network**.
3. Enter the mainboard's IP address, and its password if it has one.

For a Duet with an SBC, enter the SBC's address: the screen talks to DSF.

### UART (legacy)

For PanelDue users upgrading. Not recommended for new installations.

1. Wire the screen's **UART Duet** connector to the mainboard.
2. Choose **UART (legacy)**.
3. Set the mainboard's baud rate to 115200 in `config.g`: `M575 P1 S4 B115200`. This is the same as for a PanelDue, except for the baud rate.

Wiring to a Duet 3 IO0 port:

| Duet 3 IO0 | Screen UART Duet |
| --- | --- |
| 5V | 5V |
| io0.out | U5-R |
| GND | GND |
| io0.in | U5-T |

## WiFi

The screen has built-in WiFi. To use it, set **USB-C port** to **Internal WiFi** (an advanced setting) and reboot if the network list stays empty. External adapters with the `RTL8188FU` chipset also work; other `RTL8188` variants are unlikely to. Plug one into USB-A, or into USB-C set to **USB-C Host**.

Join a network from **Settings → Connection → WiFi**, or before the first boot put a `wpa_supplicant.conf` in the root of the microSD card. The file suits setting up several screens at once:

```
ctrl_interface=/var/run/wpa_supplicant
update_config=1
ap_scan=1

network={
    ssid="your-SSID"
    psk="your-PASSWORD"
    key_mgmt=WPA-PSK
}
```

The screen reads the file on its first boot only. After that it is ignored, for security.

## USB ports

| Port | Modes | Use |
| --- | --- | --- |
| **USB-A** | Host | Duet mainboard, WiFi adapter, USB-Ethernet adapter, USB drive, USB keyboard/mouse |
| **USB-C** | Host, Device or Internal WiFi | As USB-A in host mode; a PC for debugging in device mode. Can power the screen in either mode although **some smart chargers will refuse to power the screen if it is in host mode**. |

USB hubs work only if they need no driver. Most USB-A hubs are fine; most USB-C hubs are not. If in doubt, use a USB-A hub.
