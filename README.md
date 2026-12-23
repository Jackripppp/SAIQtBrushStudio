# SAI Qt Brush Studio (development prototype)

An independent Qt 6 / C++17 painting prototype created as the foundation for a Windows 10 64-bit application inspired by the workflow of PaintTool SAI 1.

**This is not a finished PaintTool SAI replacement and does not contain SYSTEMAX source code.** The UI is a basic development workspace, not yet a recreation of SAI's original interface.

## Latest maintenance update (0.2.1)

- Fixed preset opacity persistence and synchronized the Size/Opacity controls
  when switching presets.
- Filtered synthesized mouse events from the mouse drawing path to reduce
  duplicate tablet strokes.
- Added the resource directory placeholders required by the CMake post-build
  copy step.

These are source-level fixes. This environment does not have Qt 6 available,
so a Windows/MSVC build and physical tablet test are still required.

## Current features

- Qt Widgets desktop application.
- CPU raster brush renderer using `QImage`.
- Mouse drawing and Qt tablet-event pressure input (hardware/driver dependent).
- Pressure-controlled brush size and opacity.
- Adjustable dab spacing and an exponential stroke stabilizer.
- Optional bitmap brush masks and tiled grayscale textures.
- Brush preset loading from simple INI files.
- Open common raster images; save/export PNG, JPEG and BMP.
- White 1200×800 starter canvas.

## Not implemented yet

- Exact SAI 1.1.0 brush equations or `prsfeel` curve.
- SAI-equivalent wet paint, blend, water and stretch algorithms.
- Layer stack, groups, masks, selections, transforms or undo/redo.
- PSD import/export.
- Native `.sai` document support.
- Color management, GPU rendering, brush dynamics (tilt/rotation/jitter), pressure calibration UI.
- Exact SAI interface, shortcuts, palettes and tool behavior.

Values named `blend`, `water`, `stretch`, `quality`, etc. were found in SAI preset data but are not represented as fully working effects yet. Do not treat the prototype's current output as pixel-identical to SAI.

## Build on Windows 10

### Requirements

- Visual Studio 2022 with the Desktop development with C++ workload (MSVC x64).
- CMake 3.21 or newer.
- Qt 6.2+ installed with the matching MSVC 64-bit kit.

### Configure and build

Open **x64 Native Tools Command Prompt for VS 2022**, then run (adjust the Qt path and kit folder):

```bat
cmake -S . -B build -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
cmake --build build --config Release
```

Run:

```bat
build\Release\SAIQtBrushStudio.exe
```

If using Ninja:

```bat
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
cmake --build build
```

Use a Qt version and compiler kit actually installed on your computer; the example path is illustrative.

## Repository layout

```text
SAIQtBrushStudio/
  CMakeLists.txt
  README.md
  LICENSE
  .gitignore
  presets/                 # original, independently authored sample presets
  resources/
    brushforms/            # put licensed/user-owned masks here
    textures/              # put licensed/user-owned textures here
  docs/
    RESEARCH_NOTES.md
    ROADMAP.md
  src/
    BrushEngine.*
    BrushPreset.*
    StrokeProcessor.*
    CanvasWidget.*
    MainWindow.*
    main.cpp
```

## Using your own brush images

Use **Load brush mask…** and **Load texture…** in the right-side panel. Add only images you own or have permission to redistribute if committing them to a public repository.

The SAI installation files you supplied are useful as private reference material. They are not copied into this GitHub-ready source package because their redistribution rights are not established.

## Accuracy and research notes

The original SAI preset files expose settings such as `brsize`, `depth`, `f_prs2sz`, `f_prs2dp`, `prsfeel`, `bfval`, `txval`, `blend`, `water`, `stretch`, `smooth`, and `edgehdns`. The project retains this knowledge in the research notes, but the exact renderer equations must be measured experimentally. No claim of exact SAI compatibility is made.
