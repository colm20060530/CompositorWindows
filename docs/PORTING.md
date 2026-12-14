# Windows port: baseline and implementation map

Upstream repository: https://github.com/robbietilton/Compositor

Baseline commit: `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3` (local reference checkout in `upstream/`).

This first milestone is a native Windows raster editor, not a source-compatible rebuild of the Swift app and not feature parity. The Windows UI and platform layer are newly implemented. Upstream C routines and its documented project contract are reused with attribution.

| Upstream component | Windows implementation | Status |
| --- | --- | --- |
| SwiftUI / AppKit editor UI | `src/app.cpp` and `src/editor_ui.h`, Win32 controls and input | Dark single-document editor, contextual header, thumbnail layer list, resizable panel; additional tools pending |
| CoreGraphics/CoreImage/Metal layer compositor | `src/core.cpp`, premultiplied BGRA8 sRGB CPU compositing; Direct2D presentation | Nine modes; background full frames, synchronous dirty-region brush updates; no GPU image processing |
| `LevelsPixels.c` | Byte-identical attributed source in `vendor/` | Used for invert/exposure; BGRA is safe only because all three lookup tables are identical |
| `BrushPixels.c` | Byte-identical attributed source in `vendor/` | Included and tested; Windows brush rasterizer is newly implemented |
| ProjectStore / documented `.comp` format | `src/io.cpp`, JSON manifest plus PNG assets | Strict supported raster subset, writes version 3 |
| Native image decoding/encoding | WIC | First frame, PNG output, no complete ICC/EXIF workflow |
| Undo and document snapshots | Copy-on-write pixel storage in `src/core.cpp` | Bounded history; saves and export separate |
| Apple deployment and updater | MSVC x64 executable | Portable unsigned preview; system DLLs only |

## Next milestones

1. Raster masks and mask painting, layer groups, group visibility/opacity, matching compositing tests.
2. Selection geometry and transform handles, crop, canvas/image size, richer brush controls.
3. Remaining blend modes and nondestructive adjustment layers, matching reference output.
4. PSD import and conversion reports, text and shape editing, broader image format handling.
5. Tiled/GPU compositing, large-image memory budgets, color management, crash recovery.
6. Mac-created fixture interoperability, Windows DPI/input accessibility testing, signed release packaging.

Treat any claim of parity as a testable statement. No Mac execution environment has been used for this milestone. Reject unsupported project metadata rather than dropping it on save.

## Interaction update (0.1.2)

Brush gestures detach the active image once, retain the pre-stroke document for undo, and never submit the mutable image to the background worker. Each capsule returns its source bounds; their transformed canvas bounds (expanded for bilinear sampling) are recomposited through the entire layer stack. Direct2D receives a subrectangle upload. Old worker results are rejected by a serial floor. Paint requests present at approximately 16 ms intervals when processing mouse events, with a final paint on release; this is not a guaranteed frame rate.

Opacity tracks `TB_THUMBTRACK`, retaining one original document per drag. Preview jobs may skip intermediate requests, but completed frames within the current edit are accepted even when a newer preview is pending. Undo/open/new strokes set a fresh serial floor. Normal-mode opacity uses a 256-entry lookup table with the same integer rounding as the reference compositor.

“New paint layer” inserts a transparent layer immediately above the selected image and selects Brush. It does not reinterpret or split existing painted image pixels. The eraser continues to remove all pixels on the selected layer.

## Save behavior

New contents are written to a unique sibling staging directory. The previous package, when present, is renamed to a unique sibling recovery directory before the new package is moved into place. On a reported second-rename failure, the previous package is restored where possible. The recovery directory remains available after successful overwrites.

This sequence protects existing assets but is not a single atomic directory exchange on Windows. A power interruption between directory renames may require opening the `.backup-...` directory's manifest or renaming it back to `.comp`. A future recovery UI should make this explicit. Saving is synchronous in this preview.
