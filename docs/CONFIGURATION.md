# Configuring the screen without the UI

The screen keeps its settings in `duetscreen.json`. Put one in the root of the microSD card before the first boot and the screen starts with those settings. For security it is read on the first boot only: after that, change settings on the screen.

To copy one screen's settings to another, use **Settings → System → Back up settings to the Duet** on the first. It writes `duetscreen.json` to the Duet's system folder (`0:/sys/`). Copy that file to the new screen's card. The Duet's password is left out of it, as anyone who can open the Duet's web interface can read the file: type it on the new screen, or add it to the file on the card.

## Keys

[Storage.cpp](../src/Storage.cpp) lists every key and its default. A few keys are named at runtime, mostly for themes: search the code for `StorageKeyRunTime` to find them. A key the file leaves out keeps its default.

A `:` in a key name is a level of nesting. The keys `duet:hostname`, `duet:password` and `ui:theme` are written:

```json
{
  "duet": {
    "hostname": "192.168.1.50",
    "password": "secret"
  },
  "ui": {
    "theme": "industrial"
  }
}
```
