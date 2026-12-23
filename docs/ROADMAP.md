# Development roadmap

## Milestone 0 — source foundation (current)
- [x] Qt 6 / C++17 project structure
- [x] CPU brush dab renderer
- [x] Basic pressure size/opacity
- [x] Distance-based dab resampling
- [x] Adjustable stroke stabilization
- [x] Bitmap mask and texture sampling
- [x] Simple preset loader and starter presets
- [x] Basic canvas, tablet events, raster open/save

## Milestone 1 — drawing correctness
- [ ] Build and run on Windows/MSVC + Qt 6
- [ ] Test actual pen pressure on target tablet
- [ ] Fix pressure event ordering/coordinate mapping for supported devices
- [ ] Add undo/redo stroke command model
- [ ] Add brush preview and brush settings editor
- [ ] Add configurable pressure response curves
- [ ] Add proper mask alpha/grayscale interpretation and texture scale/offset controls

## Milestone 2 — painting workflow
- [ ] Layers, groups, visibility, opacity and blend modes
- [ ] Selection and transform tools
- [ ] PSD import/export
- [ ] Color picker, foreground/background colors, palettes
- [ ] Zoom, pan, rotate canvas, rulers and guides
- [ ] Save/load native project format

## Milestone 3 — SAI behavior research
- [ ] Controlled reference strokes in SAI 1.1.0
- [ ] Measure pressure curves and dab spacing
- [ ] Compare brush forms and texture response
- [ ] Research blend/water/stretch behavior
- [ ] Validate color blending and edge hardness
- [ ] Document measured behavior separately from assumptions

## Milestone 4 — performance and fidelity
- [ ] Tiled canvas storage
- [ ] Incremental stroke rendering
- [ ] GPU acceleration if needed
- [ ] Stabilization modes and latency tuning
- [ ] Tablet tilt, rotation and per-device calibration


## Maintenance pass 0.2.1

- [x] Fix opacity slider persistence in the active preset.
- [x] Synchronize size and opacity controls when changing presets.
- [x] Ignore synthesized mouse events in the tablet drawing path.
- [x] Add resource directory placeholders and `.gitignore`.
- [ ] Build with Qt 6/MSVC on Windows and verify tablet behavior on hardware.
