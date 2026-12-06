# Getting started

This project is developed and tested in the included devcontainer on Ubuntu 24.04 LTS. The supported setup is VS Code + Docker via the files in `.devcontainer/`.

It might be possible to develop on other Linux distributions or operating systems, or to work outside the devcontainer, but that is not the primary workflow documented here.

Clone the project and the related sub modules:

```bash
git clone --recursive https://github.com/Duet3D/DuetScreen.git
```
or
```bash
git clone --recursive git@github.com:Duet3D/DuetScreen.git
```

> [!WARNING]
> The project uses Git Submodules. When cloning the project or checking out a branch/commit, make sure to run `git submodule update --init --recursive` to ensure that the submodules are checked out to the correct commit.

The devcontainer installs the required build tools, Python dependencies, and `gcc-15` automatically. You only need to install `gcc-15` yourself if you deliberately build the simulation outside the devcontainer.

## Setting up VSCode

The project is set up to use VS Code as the development environment. The project uses CMake and can be built entirely from a CLI, but the intended workflow is to do that from inside the devcontainer.

The following host tools are required:
- A Linux host, or Windows with WSL2
  - On Windows, use Docker Desktop with the WSL2 backend and open this repository from inside the WSL2 filesystem. The devcontainer setup runs a `bash` script on the host before the container is created, and the GUI simulation needs the host X11 socket, neither of which are available when opening the folder from Windows directly.
- Docker Engine (Linux) or Docker Desktop with the WSL2 backend (Windows)
- VS Code

The following VS Code extensions are required on the host:
- [C/C++](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools)
- [CMake Tools](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cmake-tools)
- [Dev Containers](https://marketplace.visualstudio.com/items?itemName=ms-vscode-remote.remote-containers)

These extensions are recommended but not required:
- [Smart File Templates](https://marketplace.visualstudio.com/items?itemName=TrevorNesbitt.smart-file-templates)
- [LLDB](https://marketplace.visualstudio.com/items?itemName=vadimcn.vscode-lldb)

If you want to upload or debug code running on the physical screen, clone [buildroot-duetscreen](https://github.com/Duet3D/buildroot-duetscreen) as a sibling of this repository before opening the devcontainer:

```text
parent-folder/
├── DuetScreen/
└── buildroot-duetscreen/
```

When the folder layout matches this structure, the devcontainer automatically bind mounts `../buildroot-duetscreen` to `/workspaces/buildroot-duetscreen` and the existing T113 tasks work without extra VS Code settings.

## Devcontainer

This repository includes a devcontainer under `.devcontainer/` for Linux development in Docker.

1. Clone this repository with submodules.
2. Optionally clone `buildroot-duetscreen` next to it if you need T113 build, deploy, or remote debug tasks.
3. Open the `DuetScreen` folder in VS Code.
4. Run `Dev Containers: Reopen in Container`.
5. Wait for the post-create setup to finish.

The image installs the Python requirements into `/opt/venv`, which the image puts first on `PATH`. `python3`, `cmake` and `astyle` therefore resolve to it without activating a virtualenv; there is no `env/` in the workspace.

If a folder named `buildroot-duetscreen` exists in the parent directory of this repository, the devcontainer setup automatically bind mounts it at `/workspaces/buildroot-duetscreen`.

The scripts find it there, beside this repository, and the remote debug configurations through `${config:buildroot_path}`, which is set to `/workspaces/buildroot-duetscreen`.

If the sibling checkout is missing, `buildroot_path` still points at `/workspaces/buildroot-duetscreen`, which will not exist. The T113 build, deploy and remote debug tasks then fail with an error about a missing working directory. The post-create step prints a warning when this happens — clone `buildroot-duetscreen` next to this repository and rebuild the devcontainer to fix it.

You do not need to run `scripts/install_prerequisites.py` when using the devcontainer. It also sets up tab completion of the scripts in bash, zsh and fish (see [Scripts](DEVELOPMENT.md#scripts)).

### Working outside the devcontainer

The scripts look for Buildroot beside this repository, or where `BUILDROOT_WORKSPACE` says. The launch configurations that debug the physical screen reference `${config:buildroot_path}`. The devcontainer sets this automatically; outside the container you must set it yourself or they abort with an unresolvable-variable error. Create `.vscode/settings.json` with at least:

```json
{
    "buildroot_path": "/absolute/path/to/buildroot-duetscreen"
}
```

The tasks and presets call `python3` and `cmake` from `PATH`. Outside the container, create the virtualenv with [scripts/install_prerequisites.py](../../scripts/install_prerequisites.py) and activate it (`source env/bin/activate`) before starting VS Code, so they resolve to it.

The screen's IP address is no longer a setting — the tasks and launch configurations prompt for it when they run, and remember it.
