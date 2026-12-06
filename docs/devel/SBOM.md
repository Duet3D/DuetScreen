# Software Bill of Materials (SBOM)

CMake can write an [SPDX 3.0.1](https://spdx.dev/) Software Bill of Materials describing DuetScreen and every library linked into it. It is off by default; the `DUETSCREEN_GENERATE_SBOM` option turns it on:

```bash
cmake --preset Simulation-Release -DDUETSCREEN_GENERATE_SBOM=ON
cmake --build --preset Simulation-Release
cmake --install out/build/Simulation-Release
```

The documents are installed in `<install-prefix>/share/DuetScreen/sbom/`, which for the presets is `out/install/<preset>/share/DuetScreen/sbom/`:

```
DuetScreen.spdx.json      # DuetScreen, DuetScreen.lib, DuetScreen.themes
lvgl.spdx.json            # one document per third-party library,
spdlog.spdx.json          # each with its own version, licence and origin
...
```

`DuetScreen.spdx.json` is the root document: it records a `dependsOn` relationship for every library DuetScreen links, including system libraries found through `pkg-config` and `find_package`.

## Where the information comes from

- Only the libraries' **licences** are written by hand, in [cmake/DuetScreenSbom.cmake](../../cmake/DuetScreenSbom.cmake), as nothing upstream publishes them in a form a machine can read. Linking a new library without declaring its licence fails the configure step, rather than writing wrong metadata.
- **Versions and origins** are derived, so they can't go stale: fetched libraries read the `DUETSCREEN_<NAME>_GIT_TAG` and `_URL` variables beside their `FetchContent_Declare` in [libraries/](../../libraries/), so bumping one updates the SBOM in the same line; the submodules use `git describe` and their checkout's remote URL. A submodule's version is the number of its nearest release tag, and the exact checkout is kept in the document's `description`, since the forks run ahead of their releases.

## Limits

- It needs CMake 4.3 or newer: the version pinned in [requirements.txt](../../requirements.txt), which the devcontainer's `cmake` is. On CMake 4.3 and 4.4 the feature is experimental, so configuring prints a `CMake Warning (experimental)` per document; `-Wno-experimental` silences them.
- The option also adds install rules for the static libraries, in an `EXCLUDE_FROM_ALL` component, because `install(SBOM)` needs an export set to describe. A plain `cmake --install` still installs only DuetScreen and the SBOM; `cmake --install <build-dir> --component sbom-deps` lays the libraries out too.
- `DuetScreen.spdx.json` refers to each library by its export namespace, as a stub without metadata (`urn:lvgl:lvgl#Package`), while the library's own document names the same package `urn:lvgl#Package`, so a consumer matches the two by name. `libhv` exports itself without a namespace, so configuring warns that it will be "recorded by its bare target name without provenance"; its `hv_static.spdx.json` is complete regardless.
- The screen's build doesn't make one: Buildroot uses its own CMake, and its install step copies DuetScreen rather than running `cmake --install`. That needs Buildroot's CMake to be 4.3 or newer and [duetscreen.mk](https://github.com/Duet3D/buildroot-duetscreen/blob/master/package/duetscreen/duetscreen.mk) taught to copy the documents.
