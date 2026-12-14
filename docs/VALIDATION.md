# Validation — 2026-10-08

Milestone: Compositor Windows 0.1.0 native preview, x64.

## Build evidence

- Local toolchain: Visual Studio 2019 Community, MSVC 14.29.30133 (compiler tool directory); Windows SDK 10.0.19041.0.
- Release command-line build: passed using `build.ps1 -Test`; Windows implementation compiled without warnings in the final run.
- Visual Studio solution Release/x64: successfully built with MSBuild. The first verification emitted an output-under-TEMP warning and upstream C narrowing warnings; output TEMP placement and upstream file warning levels were subsequently aligned with the command-line build. Upstream C source itself remains unchanged.
- The four copied upstream C/header files retain their attribution. The reused C implementations were verified by SHA-256 against the downloaded baseline checkout.
- Dependency inspection: USER32, GDI32, COMDLG32, COMCTL32, SHELL32, ole32, d2d1 and KERNEL32. WIC is activated as a Windows COM component. No Qt, Electron, .NET, or dynamically linked MSVC runtime is needed.

## Automated checks

38 checks passed; exact output is in `validation-tests.txt`. Coverage includes transparent/opaque alpha compositing, reference blend values, 144 premultiplied-alpha combinations, visibility and layer order, transforms, off-canvas clipping, brush and erase, upstream pixel functions, undo/redo copy-on-write behavior, Unicode `.comp` roundtrip, PNG alpha, recovery copies and malformed/unsupported project rejection.

Benchmark on this computer: one 1280×800 frame with four full-frame, pixel-aligned, normal-blend layers took **10 ms** in the final run. Earlier implementation: 620 ms on the same constructed scene. This is a single synthetic CPU compositor measurement, not a general editor frame-rate claim, GPU benchmark, or comparison against the Mac app. Transforms, other blends and large images follow different paths and can be slower.

## Native-window check

The built executable's `--smoke-test <temporary.png>` path created the real Win32 window, exercised layer creation/duplication/deletion and undo/redo, rendered three layers including a rotated layer and a Multiply layer at 75% opacity, and exited with code 0. The captured native window was visually inspected: toolbar, canvas, layer list, inspector and status line were visible without clipping at the tested display scaling. Temporary captures were removed after inspection.

This does not replace interactive human testing of every dialog, drag operation, DPI configuration or hardware combination. The Mac application was not run; full cross-platform visual/file parity remains unverified.

## Release executable

- `CompositorWindows.exe`: 571,392 bytes (558 KiB).
- SHA-256: `B111582F50D7887AC39E9820515CA995D959C39665185F511CD94A81BB124C9A`.
- Portable binary archive: 290,725 bytes (approximately 284 KiB).
- SHA-256 of binary archive: `8F02F67872DC4CE982A5BD43782D0B3D168ADDDB337B26F7ECCBFF2A9F559AC2`.

The small size describes the current preview, not a promise about the completed port. Source checkout, compiler outputs, test executable and debug symbols are not part of the portable release.
