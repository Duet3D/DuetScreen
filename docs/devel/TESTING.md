# Testing

The tests are GoogleTest tests in [tests/src/test_cases/](../../tests/src/test_cases), a folder for each part of the code, with their helpers in [tests/src/test_utils/](../../tests/src/test_utils). They build with the `Test` preset, as CI runs them.

## Running the tests

```bash
scripts/run_tests.py                                         # configure, build and run every test
scripts/run_tests.py --skip-configure --filter 'TestBabyStep' # only these, without configuring
scripts/run_tests.py --coverage                              # then write tests/report/index.html
scripts/run_tests.py --lvgl --filter test_label              # LVGL's own tests instead
```

`run_tests.py` deletes the failed pictures the last run left, configures the preset (`Test`, or `--preset`) unless `--skip-configure`, builds `DuetScreen.tests` unless `--skip-build`, and runs the tests through CTest, each in a process of its own; `--filter` is a CTest regular expression. Then it opens the review of any screenshots the run changed ([below](#reviewing-changed-screenshots)). The **Run Tests** task does the same, and CMake Tools' test explorer runs and debugs single tests ([Debugging](DEBUGGING.md#with-gdb)).

## What a change is tested with

- New behaviour comes with tests in the same change, and a fixed bug with a test that failed before the fix. Cover the success case, the boundaries, and at least one failure or edge where the code has one.
- Aim for more than 80 % coverage of the changed code (`scripts/run_tests.py --coverage` writes `tests/report/index.html`). A change that falls short says why, and which paths are untested.
- Test UI with screenshots (`EXPECT_EQUAL_SCREENSHOT`, below), and every arrangement a layout or dialog can choose, not only the default.
- Look at every new or changed reference image before accepting it: nothing may be cut off, and compare it with the reference it replaces (`git show HEAD:<png>`), not only with what looks right.

## Screenshot tests

The UI is tested by drawing it and comparing it with reference images in [tests/ref_imgs/](../../tests/ref_imgs). `EXPECT_EQUAL_SCREENSHOT(path)` compares the whole screen; `EXPECT_EQUAL_PICTURE(path)` compares the display at whatever size it is, so to picture one widget, cut the display down to it with `lv_display_set_resolution()` first (as [ApiImages.cpp](../../src/UI/Xml/Api/ApiImages.cpp) does). A missing reference is written from what is drawn; a picture that differs, or whose size changed, is written beside its reference with an `_err` suffix, and the test fails.

A UI test derives from `UiTestSuite`, which gives it a screen, and shows a component in an `XmlView`, as [test_babystep.cpp](../../tests/src/test_cases/UI/test_babystep.cpp) does:

```cpp
class TestBabyStep : public UiTestSuite
{
  protected:
	TestBabyStep()
	{
		panel.setSize(135, 240);
		panel.show();
	}

	UI::Xml::XmlView panel{"babystep", screen, "babystep"};
};

TEST_F(TestBabyStep, Display)
{
	EXPECT_EQUAL_SCREENSHOT("babystep/panel.png");
}
```

### Reviewing changed screenshots

When a run writes new references or `_err` pictures, `run_tests.py` serves a review page on `127.0.0.1` and opens it in the browser (VS Code forwards the port from the container); the address is also printed. Each changed screenshot shows the reference, the new one, their difference, and the new one in grey with the differences in red:

- **Blink** [B] alternates the reference and the new screenshot; **Fit** [Z] switches between fitting the window and the real size.
- A changed screenshot can **update the reference** [Y] or **keep the old reference** [N]. A reference the run created can be **kept** [Y] or **deleted** [N], so the next run writes it again. **Accept all undecided** [A] says yes to the rest, and [U] clears a decision.
- Nothing changes on disk until **Finish**; anything left undecided stays as the run wrote it, and Ctrl+C cancels without changing anything.

![Example of a failed UI test](../images/DEVELOPMENT/ui_test_example.png)

`--compare-mode cli` reviews in the terminal instead (over SSH, or from an agent). `--compare-only` reviews the pictures the last run left, without running anything, and `--review-port <port>` fixes the page's port. Pillow, in the devcontainer, draws the differences; without it the page shows only the two screenshots.

## Tests with the simulated Duet

A test can connect to the simulated Duet ([Simulator](SIMULATOR.md#the-simulated-duet)) instead of feeding it recorded object models, when what matters is how the screen and a Duet work together. It runs only when the test says, so tests are repeatable: `TestSuite` ([TestSuite.h](../../tests/src/test_utils/TestSuite.h)) has `connectSimulator(config)` (a preset, or a `Sim::Config` of the test's own), `pollSimulator()` (poll it as the screen does, every key read), `sendToSimulator(gcode)` and `simulate(time)` (let time pass, then poll). Every test starts disconnected from it, as the default preset.

```cpp
connectSimulator();
sendToSimulator("G28\nM140 S60");
simulate(std::chrono::seconds(300));
EXPECT_NEAR(OM::Tree::get().root().at("heat.heaters[0].current").number(), 60.0, 0.5);
```

Recorded object models in `tests/object_model/` remain the way to test against a real Duet's exact replies. The simulator's own tests are in [test_simulator.cpp](../../tests/src/test_cases/Simulator/test_simulator.cpp), its page's in [test_simulator_settings.cpp](../../tests/src/test_cases/UI/test_simulator_settings.cpp).

## Showcase GIFs

The animated pictures of the screen in use, in `docs/images/showcase/` (the README and changelog show them), are made from storyboard tests in [tests/src/test_cases/UI/Showcase/](../../tests/src/test_cases/UI/Showcase), a file for each part of the UI: the dashboard, Control, Files, the console and Settings. Each uses the home screen as a person does, connected to the simulated Duet, with the UI's animations on: a finger (a pink ring) glides to what it taps, presses it and lets go, drags widgets and sliders, types on the keyboard and the number pad, and swipes or flicks lists to scroll them. Waiting for the printer (heating, printing) is a time-lapse. [Storyboard](../../tests/src/test_utils/Storyboard.h) runs the UI's time 40 ms (a frame) at a time.

Run as any other test, a storyboard films nothing and only checks that its story still works. With `DUETSCREEN_SHOWCASE` naming a folder, each frame that differs from the one before is written there, with how long it shows in `frames.json`. `scripts/generate_gifs.py` builds the tests, films every storyboard afresh into `out/showcase/`, emptied first (each in a process of its own, as CTest runs them, several at once), and makes a GIF of each. A storyboard whose screen turns has frames of both shapes; its GIF centres each on a canvas that holds either.

```bash
scripts/generate_gifs.py                       # build, film and make every GIF
scripts/generate_gifs.py --skip-configure      # without configuring CMake first
scripts/generate_gifs.py --skip-filming move   # only move.gif, from the frames last filmed
```

Run it again whenever the screens it shows change, and look at the GIFs before committing them. A new GIF is a new `TEST_F` on a showcase suite ([ShowcaseSuite](../../tests/src/test_utils/ShowcaseSuite.h)) that starts with `story("<name>")`; the fixture's `tap()`, `drag()`, `scrollTo()`, `type()`, `typeOnPad()` and `wait()` film as they go. What a test does before `story()` (starting a job to show, heating) isn't filmed. A storyboard can't film what LVGL's test display can't do: choosing a rotation in Settings rotates the display, so the portrait storyboard gives the display the portrait resolution instead.

Every picture of the UI in the docs is filmed like this, against the simulated Duet, and a GIF where it shows something being used. Tests fed recorded object models (`tests/object_model/`) make strange-looking screens, so user docs never link the screenshots in `tests/ref_imgs/`.

## Test pitfalls

- Run tests through `scripts/run_tests.py` or `ctest`, which give each test a process of its own. Several tests in one process (`DuetScreen.tests` run directly) leak state into each other: tabs, the simulated Duet's connection, settings (which then appear twice in `docs/XML_UI_API.md`). Regenerate pictures and docs only from such runs.
- `XmlUiApi.ReferenceIsUpToDate` rewrites `docs/XML_UI_API.md` and fails once when it differs, and can exceed CTest's 30 s timeout under load: run it alone.
- Test sources are found when CMake configures, in DuetScreen and in LVGL's own tests: configure again after adding a test file.
- `EXPECT_EQUAL_SCREENSHOT` returns from the test when it fails, so the rest of the test doesn't run.
- The app has an input group and tests don't. A crash about focus or deleting widgets needs one in the test to show up: see `TestHomeView.TappingASortOrderSortsByIt`.
- Change settings in tests with `SettingsSource::set`; a setting changed in storage directly isn't seen.
- Don't call `Model::get()` before `lv_init()` (for example in a fixture's constructor): the model loses its tick timer and graphs never sample.
- glibc reuses freed memory at once, so comparing widget pointers doesn't tell whether a widget was built again.
- Run UI tests from the repository root: assets are found relative to it.
- AddressSanitizer (`-DASAN=ON`) only applies to Debug builds. A Release build with it on isn't sanitised; use valgrind there.
- To prove a picture test can fail, replace its reference with a black PNG. To make a filesystem call fail, a symlink to itself gives `ELOOP` and `chmod 000` gives `EACCES`.
- Delete failed pictures with `find tests/ref_imgs -name "*_err.png" -delete`, never `*_err*`, which also matches references such as `bg_color_error.png`.
