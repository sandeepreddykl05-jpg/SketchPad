# SketchPad

A desktop 2D sketching app (Qt, C++17) built on top of the
[SketchCore](https://github.com/sandeepreddykl05-jpg/SketchCore) geometry library.

## Features

* Tools: **Select/Move**, **Line**, **Circle**, **Rectangle**, **Polygon**; delete selected shape
* **Zoom** (mouse wheel, anchored at the cursor) and **pan** (right or middle mouse drag)
* **Unlimited undo / redo** (`Ctrl+Z`, `Ctrl+Shift+Z` / `Ctrl+Y`), menu text shows what will be undone
* **Save / Open** sketches as human-readable JSON

## Controls

| Action | How |
|--------|-----|
| Switch tool | Toolbar or `V` `L` `C` `R` `P` |
| Draw line / circle / rectangle | Left-drag |
| Draw polygon | Click each vertex; double-click or `Enter` to finish; `Esc` cancels |
| Select / move | Select tool: click a shape, drag to move |
| Delete | `Del` |
| Zoom / pan | Wheel / right- or middle-drag; `Ctrl+0` resets the view |

## Architecture

```
SketchCore (no GUI)         sketchpad_lib (no GUI)               sketchpad (Qt)
Shape, Scene, Matrix3  <--  Command, CommandStack, Document  <-- CanvasWidget, MainWindow
Intersections               Json, SketchIO (save/load)
```

* **Command pattern.** `AddShapeCommand`, `RemoveShapeCommand` and `TransformShapeCommand`
  implement `execute()` / `undo()`. `CommandStack` keeps the history (unbounded) and drops the
  redo branch on a new edit. Transform undo restores a saved copy of the shape, so thousands of
  undo/redo cycles never accumulate floating-point drift.
* **Strict layering.** SketchCore has no idea Qt or commands exist; `sketchpad_lib` has no Qt
  dependency, so everything except the widgets is unit-tested headlessly. The GUI only turns mouse
  input into `Document` calls.
* **Ownership.** Removed / undone shapes are handed back through `std::unique_ptr`; no raw
  `new`/`delete` outside Qt's parent-owned widgets.
* **File format.** JSON, version 1, numbers written with 17 significant digits so a
  save -> load round trip is bit-exact. Loading validates the file and reports a `FormatError`
  (bad JSON, unknown shape, negative radius, ...) instead of crashing. Saves are written to a temp
  file and renamed, so a failed save never corrupts an existing sketch.

```json
{"format":"sketchpad","version":1,"shapes":[
  {"type":"circle","center":[120,80],"radius":40},
  {"type":"line","a":[0,0],"b":[200,150]}
]}
```

## Build

Requires CMake >= 3.16, a C++17 compiler, and Qt 6 (or Qt 5.15) for the GUI.

```bash
# SketchCore is used from ../SketchCore if present; otherwise CMake downloads it
# from https://github.com/sandeepreddykl05-jpg/SketchCore automatically.
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/sketchpad
```
## Screenshot

I showed this tool to my younger sister and she was very excited and this is what she did...

<img width="1920" height="1140" alt="Screenshot 2026-11-29 002617" src="https://github.com/user-attachments/assets/69bbf977-0763-4a99-bbe3-6b2a32f2b243" />




Headless build (library + tests only): `-DSKETCHPAD_BUILD_APP=OFF`.
Memory checking: `-DSKETCHPAD_ENABLE_ASAN=ON`.

## Possible extensions

Snap-to-grid; a spatial index (grid / quadtree) to speed up hit-testing on large drawings;
rotate/scale handles (the `TransformShapeCommand` already supports any affine matrix);
dirty-state tracking with a "save changes?" prompt.
