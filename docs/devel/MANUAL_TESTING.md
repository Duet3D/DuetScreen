# Manual testing

What the automated tests can't judge, checked by a person before a change is merged: feel, flicker, the real screen and its touch panel, a real Duet, accessibility tools. Each check says how to set it up, what to look for, and when it is needed. A guided script that walks through the checks and writes a report to attach to the PR is better than a list here.

## Not yet checked on real hardware

These were built and tested against the simulated Duet and fakes only. Check each when changing the code it names, and move it into the checks below once it has been done.

- **Erasing**: Settings › System › Erase; check the settings, saved networks and the user UI folder's `local/` and `saved/` are gone and bundles copied there by hand remain.
- **Highlighting refreshed areas**: Settings › Developer › Highlight refreshed areas; check that highlights can be seen and go again, in each rotation, that the screen can still be used while a list is scrolled, and that turning it off leaves nothing behind.

## Checks

None are written down yet.
