# Getting started

DuetScreen is developed in the devcontainer in `.devcontainer/` (Ubuntu 24.04), with VS Code. CI builds and tests in the same image. Other setups may work, but only this one is documented and supported.

## What the host needs

- Linux, or Windows with WSL2. On Windows, use Docker Desktop's WSL2 backend and open the repository from inside the WSL2 filesystem: the devcontainer runs a `bash` script on the host before it starts, and the simulator's window needs the host's X11 socket, and neither is there when the folder is opened from Windows.
- Docker Engine (Linux) or Docker Desktop (Windows).
- VS Code with the [Dev Containers](https://marketplace.visualstudio.com/items?itemName=ms-vscode-remote.remote-containers) extension. The container installs the others it uses (C/C++, CMake Tools, LLDB, the XML and Python extensions).

## Getting the code

DuetScreen uses Git submodules (LVGL, helix-xml, Tracy), so clone it with them:

```bash
git clone --recursive https://github.com/Duet3D/DuetScreen.git
```

After checking out another branch or commit, run `git submodule update --init --recursive` so the submodules match it.

To build for the screen, deploy to it or debug on it, also clone [buildroot-duetscreen](https://github.com/Duet3D/buildroot-duetscreen) beside this repository, before opening the devcontainer:

```text
parent-folder/
├── DuetScreen/
└── buildroot-duetscreen/
```

## Opening the devcontainer

1. Open the `DuetScreen` folder in VS Code.
2. Run **Dev Containers: Reopen in Container**.
3. Wait for the post-create step to finish.

The image has the build tools, `gcc-15` and the Python requirements, installed in `/opt/venv`, which is first on `PATH`: `python3` and `cmake` are the venv's without activating anything. The scripts tab-complete in bash, zsh and fish ([Scripts](DEVELOPMENT.md#scripts)).

A `buildroot-duetscreen` folder beside the repository is mounted at `/workspaces/buildroot-duetscreen`, where the scripts look for it and where the `buildroot_path` setting the screen's debug configurations use points. Without it, building for the screen, deploying and remote debugging fail with an error about a missing working directory, and the post-create step warns about it: clone it beside the repository and rebuild the container.

The tasks and debug configurations that talk to a screen ask for its IP address when they run, and remember it.

## Working outside the devcontainer

- Create the virtualenv with [scripts/install_prerequisites.py](../../scripts/install_prerequisites.py), which also installs the native dependencies and `gcc-15`, and activate it (`source env/bin/activate`) before starting VS Code, so the tasks and presets find its `python3` and `cmake`.
- The scripts look for Buildroot beside the repository, or where `BUILDROOT_WORKSPACE` says.
- The debug configurations for the screen use `${config:buildroot_path}`, which only the devcontainer sets. Set it in `.vscode/settings.json`, or they stop with an unresolvable-variable error:

  ```json
  {
      "buildroot_path": "/absolute/path/to/buildroot-duetscreen"
  }
  ```
