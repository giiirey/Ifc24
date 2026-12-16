# IFC24 — IFC Model Visualizer

A desktop application for opening and exploring IFC (Industry Foundation Classes) building model files. The app is built with [Tauri 2](https://tauri.app), Rust, and React, and uses [IfcOpenShell](https://ifcopenshell.org/) on the back end to parse IFC models and extract geometry.

![3D viewport with a loaded IFC model](viewer.png)

## Features

- Open `.ifc` files through a native file dialog
- 3D visualization of the model in a WebGL viewer (Three.js / react-three-fiber)
- Entity tree with the IFC object hierarchy
- Search entities by name and filter by IFC type (walls, slabs, columns, beams, doors, windows, spaces, …)
- Per-entity properties panel (properties, placement, bounding box, materials)
- Fast entity lookups backed by an index stored next to the model file

## Architecture

```
┌─────────────────────────────────────────────────────┐
│  Front end (React 19 + TypeScript + Vite)           │
│  • 3D viewer (three / @react-three/fiber)           │
│  • entity tree, search & filters, properties panel  │
│  • state management (zustand)                       │
├─────────────────────────────────────────────────────┤
│  Tauri IPC (commands)                               │
├─────────────────────────────────────────────────────┤
│  Back end (Rust)                                    │
│  • IfcOpenShell (C++) via bindgen FFI               │
│  • IFC parsing, hierarchy building, geometry        │
│    extraction, placement resolution, bounding boxes │
│  • entity index (.idx files)                        │
│  • geometry cache                                   │
└─────────────────────────────────────────────────────┘
```

## Repository layout

```
├── app/                Front end (React + Vite)
├── src/                Rust back end
│   ├── commands/       Tauri IPC commands
│   ├── services/       IFC parsing, geometry, hierarchy, caching
│   ├── models/         Shared data types (IPC, entities, geometry)
│   ├── bindings/       IfcOpenShell C++ wrapper
│   └── state.rs        Global app state
├── build.rs            Builds the C++ IfcOpenShell wrapper via CMake and generates bindings
├── cmake/              CMake project for the shared IfcOpenShell wrapper
├── scripts/            Runtime library staging and release packaging scripts
├── .github/workflows/  GitHub Actions release pipeline
└── start.sh            Dev launcher with Wayland/KDE workarounds
```

## Prerequisites

- Rust 1.76+
- Node.js (npm workspaces are used)
- CMake 3.20+
- IfcOpenShell C++ SDK. The recommended way is conda-forge
  `ifcopenshell=0.8.5` (it ships headers, static libraries and a CMake config):
  ```bash
  micromamba create -n ifctauri -c conda-forge \
    python=3.12 ifcopenshell=0.8.5 "occt=*=*novtk*" \
    cxx-compiler cmake ninja libboost-devel eigen cgal-cpp \
    libxml2 rocksdb zstd mpfr gmp hdf5
  micromamba activate ifctauri

  # Linux
  export IFCOPENSHELL_ROOT="$CONDA_PREFIX"
  export CMAKE_PREFIX_PATH="$CONDA_PREFIX"
  ```
  On Windows use the MSVC developer environment and point the build at the
  conda `Library` prefix:
  ```powershell
  $env:IFCOPENSHELL_ROOT = "$env:CONDA_PREFIX\Library"
  $env:CMAKE_PREFIX_PATH = "$env:CONDA_PREFIX\Library"
  ```
  Without `IFCOPENSHELL_ROOT` the build looks in `/usr/local` and `/usr`;
  if no SDK is found there it falls back to the stub wrapper with limited
  functionality. CI always requires the real SDK.
- The Tauri CLI: `npm install --global @tauri-apps/cli@2.11.2` (provides
  `tauri`) or `cargo install tauri-cli` (provides `cargo tauri`).

On Linux, Tauri also needs the WebKitGTK 4.1/GTK3 development packages (for
Ubuntu 22.04 the full list is in `.github/workflows/release.yml`).

## Setup

```bash
npm install          # install front-end dependencies (npm workspaces)
```

## Development

```bash
# Recommended on Linux (KDE/Wayland): sets environment workarounds
./start.sh

# Or directly:
cargo tauri dev
```

`cargo tauri dev` starts the Vite dev server at `http://localhost:5173` automatically (see `beforeDevCommand` in `tauri.conf.json`).

To run only the front-end dev server:

```bash
npm run dev          # runs `vite` inside app/
```

## Building

```bash
tauri build --no-bundle      # release binary in target/release/ifctauri
```

`build.rs` compiles the C++ wrapper as a shared library
(`libifc_wrapper.so` / `ifc_wrapper.dll`) with CMake and places it next to the
application binary. If you use `cargo tauri`, replace `tauri` above with
`cargo tauri`.

To package the release artifacts locally on Linux (after building the binary):

```bash
scripts/stage_linux_libs.sh
scripts/build_linux_appimage.sh
scripts/package_linux_targz.sh
scripts/verify_linux_appimage.sh dist/IFC24-*-linux-x86_64.AppImage
scripts/verify_linux_targz.sh dist/IFC24-*-linux-x86_64.tar.gz
```

On Windows:

```powershell
.\scripts\stage_windows_libs.ps1
.\scripts\package_windows.ps1
```

The headless IfcOpenShell smoke test can be run directly:

```bash
target/release/ifctauri --ifc-self-test tests/fixtures/minimal.ifc
```

## Releases

Pushing a tag matching `v*` triggers `.github/workflows/release.yml`. It builds
on Ubuntu 22.04 and Windows, stages all IfcOpenShell/OCCT runtime libraries,
packages a Windows portable ZIP, a Linux AppImage and a Linux tar.gz, verifies
each artifact with the headless IFC smoke test, and attaches the archives to
the GitHub release for that tag.

## Lint & formatting

```bash
cargo clippy   # Rust lint checks
cargo fmt      # format the Rust code
```

## Troubleshooting

- **Blank viewer on KDE/Wayland** — run via `./start.sh`; it sets `GDK_BACKEND=x11`, `GSK_RENDERER=ng`, and `WEBKIT_DISABLE_DMABUF_RENDERER=1` to fix the `BadMatch` protocol error.
- **`cargo` not found** — make sure the rustup toolchain is on your `PATH` (e.g. `~/.cargo/bin`).
- **Build uses the stub** — check that `IFCOPENSHELL_ROOT` points to the conda
  prefix (on Windows: `...\Library`) and that `IfcOpenShellConfig.cmake` exists
  under `lib/cmake`, `lib64/cmake` or `share/cmake`.
