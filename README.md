# Drawdrey

Drawdrey is a standalone C++17 drawing app for x64 Windows 10 and 11. Run `Drawdrey.exe` directly. Drawing and saving work offline, with no installation. See [Start here](Start%20here.txt) for drawing instructions.

[Download the Windows ZIP](https://github.com/CostaYannakis/Drawdrey/releases/latest/download/Drawdrey-Windows.zip)

## Screenshots

[![Drawdrey’s toolbar and side sliders around Afterglow, a sunset landscape with a sailboat on a mountain lake](docs/screenshots/canvas.png)](docs/screenshots/canvas.png)

| Brushes and textures | Colour picker | Layers |
| :---: | :---: | :---: |
| [![Dry media brushes and ten sample strokes showing different textures](docs/screenshots/brushes.png)](docs/screenshots/brushes.png) | [![Choosing an orange shade for a citrus illustration](docs/screenshots/colour.png)](docs/screenshots/colour.png) | [![The seven layers of Afterglow, from the sky to the sailboat](docs/screenshots/layers.png)](docs/screenshots/layers.png) |

## Drawing with a pen

- Drag the upper side slider for size and the lower one for opacity or smudge strength. Press **F1** to move the sliders to the other side. **Tab** hides the controls.
- Use **Smudge** to blend paint on the active layer. Brush, Smudge and Eraser keep separate tips, textures, sizes and strengths.
- Tap the colour circle for the colour wheel and six recent colours. Drag the circle straight onto an enclosed area to fill it. Fill uses the visible picture for boundaries and paints the selected layer.
- With Brush selected, hold still to sample the colour underneath. Pause at the end of a line, oval or upright rectangle to snap it into shape. Drag before lifting to adjust it. Hold gestures pause in mirror mode.
- Pinch and twist with two fingers to zoom and rotate. Press **0** to reset the view. Tap with two fingers to undo or three to redo.
- Open **Layers → ••• → Alpha Lock** to recolour existing paint while preserving its transparency. Switch it off to erase or extend the shape.

## Brushes and textures

Tap the active Brush, Smudge or Eraser to open its library. Each brush remembers its own size for the session. Paper, Linen and Speckle change the surface of freehand strokes. None restores the brush's original texture. The previews reflect the selected texture.

| Group | Brushes |
| --- | --- |
| Essentials | Studio pen, Pencil, Marker, Airbrush, Paintbrush |
| Dry media | Charcoal, Chalk, Crayon, Oil pastel, Dry brush |
| Effects | Watercolour, Spray, Halftone, Crosshatch, Chisel pen |

## Artwork and files

- The default canvas matches the drawing area when the page is created, with 2560 pixels on the long side. New canvas also offers 1600 × 1200 landscape, 1200 × 1600 portrait, 2400 × 2400 square, 1920 × 1080 Full HD and 3840 × 2160 4K UHD. Resizing the window changes the view and preserves the artwork’s dimensions.
- Project files preserve pixels, layer order, visibility, opacity, Alpha Lock, active layer and paper visibility. Undo history and tool choices last for the session.
- Opening a PNG, JPEG or BMP starts a separate project. Export writes a flattened PNG at full resolution, including transparency when Paper is hidden. The image limit is 4096 pixels per side and 12,582,912 pixels total. The app supports up to 12 layers with a combined pixel budget of 192 MiB.
- Direct2D draws the interface and displays the canvas. The CPU updates premultiplied BGRA pixels in the changed area. Undo records touched 64 × 64 tiles with a history target of 128 MiB or 160 edits. Drawdrey 1.3 reads project versions 1 to 3. It writes version 2 unless a layer uses Alpha Lock. Projects saved with Alpha Lock use version 3 and require Drawdrey 1.3 or newer.
- After a pause in drawing, the first window writes a recovery snapshot to `%LOCALAPPDATA%\Drawdrey\Recovery.drawdrey`. Saving or intentionally discarding the picture clears it. Other windows require manual saves.
- Windows Ink pen input uses pressure and the inverted eraser flag when reported by the driver. With legacy mouse-only tablet drivers, use Size to control width. Touch moves the page by default. Help and preferences lets you enable finger painting. Mirror mode reflects freehand, smudge and eraser strokes. Sidebar position, finger drawing, hold gestures, pressure and smoothing preferences are kept in `%LOCALAPPDATA%\Drawdrey\Preferences.bin`.

## Keyboard and mouse

| Action | Shortcut |
| --- | --- |
| Brush, Smudge, Eraser, Fill, Picker, Shapes, Pan | B, S, E, G, I, U, H |
| Undo, redo | Ctrl+Z, Ctrl+Y or Ctrl+Shift+Z |
| New, open, save, save a copy, export PNG | Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S, Ctrl+E |
| Brush size | [ and ] |
| Pan | Space + drag or middle button |
| Pick a colour | Right mouse button |
| Fit page, focus, tips | 0, Tab, F1 |
| Cancel stroke, dismiss a menu, leave focus | Esc |

## Build and test

Use the x64 MSVC C++ Build Tools from Visual Studio 2019 or newer. Run `build.cmd` from the project root. On the first build, `sdk.ps1` fetches two pinned Windows SDK NuGet packages into `.build`, verifies their SHA-256 hashes and extracts headers, libraries and tools locally. Use `build.cmd stage` to compile to `.build/Drawdrey.exe` while the main app is open. The executable statically links the C++ runtime. The optional icon generator needs Python 3.8 or newer. The ICO file is already supplied.

Run `test.ps1` in PowerShell after building. The tests use generated strokes, pressure values and gestures, exercise a hidden native window, save and reload images and projects, and render interface previews. The tests write files in `tests/output`. They do not exercise a physical stylus or measure end-to-end input latency.

## Updates from main

Each push to `main` runs the Windows release workflow. Only a passing build at the current branch tip is published. The workflow number is the release number. A release contains the EXE, a portable ZIP and a signed manifest. Development builds default to build 0.

Drawdrey checks the public GitHub release over HTTPS at startup, every 30 minutes and from **Check for updates** in the drawing name menu. The app needs no GitHub account or extra software. It checks a small manifest first and downloads the matching executable only after the user chooses **Update**. The release must have a higher build number, a valid P-256 signature and a matching SHA-256 executable digest. This authenticates updates to Drawdrey. The Windows executable itself has no Authenticode certificate.

If you have build 1, [download the latest ZIP](https://github.com/CostaYannakis/Drawdrey/releases/latest/download/Drawdrey-Windows.zip) once to switch to public updates. The release check sends no drawing data. Run from a writable folder. After a confirmed update the app saves pending edits, keeps the previous EXE with a unique .bak suffix and reopens the saved project. To roll back, close the app and restore the backup to a separate .exe name.

The Actions signing key is kept in the `DRAWDREY_RELEASE_KEY` repository secret. The app contains only the public key in `src/publisher.h`. Keep the workflow name and file stable to preserve the build sequence. The signing script runs in PowerShell 7. A maintainer with the local DPAPI-protected signing key can also use `release.ps1 -LocalKey` after setting `DRAWDREY_BUILD` and completing both the build and tests. Never commit signing keys.

To test a published download without installing anything, run `Drawdrey.exe --verify-release` and check the process exit code. Zero means the signed manifest and executable verified.
