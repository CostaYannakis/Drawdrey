# Drawdrey

Drawdrey is a pen-friendly drawing app for x64 Windows 10 and 11. Drawing and saving work offline. See the [quick guide](Start%20here.txt) to get started.

**[Download Drawdrey Setup](https://github.com/CostaYannakis/Drawdrey/releases/latest/download/Drawdrey-Setup.exe)** · [Portable ZIP](https://github.com/CostaYannakis/Drawdrey/releases/latest/download/Drawdrey-Windows.zip)

## Install Drawdrey

1. Save any open drawings and close Drawdrey.
2. Run `Drawdrey-Setup.exe` once. Setup installs the app and guide in `%LOCALAPPDATA%\Programs\Drawdrey` for the current Windows user. No administrator account is required. A desktop shortcut is optional.
3. Open **Start → Drawdrey**. You can now delete the downloaded installer. To uninstall, find Drawdrey in **Settings → Apps**.

If you already use the portable app, running Setup adds a separate installed copy. It leaves your existing files in place. Open your saved drawings from the installed app and use **Check for updates** there. Updating a portable copy keeps it portable.

## About Drawdrey

Open the drawing name menu at the top left and choose **[About Drawdrey](docs/screenshots/about.png)**. It shows the version, build number, author and whether this copy is installed or portable. Portable copies also have a **Get installer** button.

Created by **CostaYannakis**.

## Screenshots

[![Drawdrey’s toolbar and side sliders around Afterglow, a sunset landscape with a sailboat on a mountain lake](docs/screenshots/canvas.png)](docs/screenshots/canvas.png)

| Brushes and textures | Colour picker | Layers |
| :---: | :---: | :---: |
| [![Dry media brushes and ten sample strokes showing different textures](docs/screenshots/brushes.png)](docs/screenshots/brushes.png) | [![Choosing an orange shade for a citrus illustration](docs/screenshots/colour.png)](docs/screenshots/colour.png) | [![The seven layers of Afterglow, from the sky to the sailboat](docs/screenshots/layers.png)](docs/screenshots/layers.png) |

| Select and transform | Layer blending | Drawing guides |
| :---: | :---: | :---: |
| [![The sailboat and reflection selected with resize and rotation handles](docs/screenshots/selection.png)](docs/screenshots/selection.png) | [![Screen mode brightens a pair of citrus leaves](docs/screenshots/blending.png)](docs/screenshots/blending.png) | [![An eightfold floral pattern drawn with the radial guide](docs/screenshots/guides.png)](docs/screenshots/guides.png) |

## New in 1.10 · Search Google Images for references

1. Tap the drawing name at the top left and choose **Reference photo**, or press **R**.
2. In **Search Google Images**, type a subject. Try adding details like a colour, pose or outfit. Press **Enter** or tap the magnifying glass.
3. Scroll through Google Images inside Drawdrey. Tap a picture to return to the canvas with its preview pinned beside it. Choose **Back to drawing** or press **Esc** to leave without choosing a picture.

| Search panel | Pinned reference |
| :---: | :---: |
| [![A Google Images search field in the Reference panel beside a sunset painting](docs/screenshots/reference-search.png)](docs/screenshots/reference-search.png) | [![A pixel art lighthouse pinned beside the painting](docs/screenshots/reference.png)](docs/screenshots/reference.png) |

Pinch or scroll over the picture to zoom. Drag an enlarged picture to move it, or drag the panel’s left edge to change its width. **R** hides or restores the panel. **Change reference** lets you choose a new picture. The bin clears the photo and query.

**Other options** · Choose **Wikipedia** to see article thumbnails. If Google Images cannot open inside Drawdrey, choose **Browser**, copy a picture in your browser, then return and choose **Paste image**. You can also press **Ctrl+V** outside the search field. For a higher-resolution copy or an offline reference, choose **Open file** or drop a picture onto the panel.

**Privacy** · The default search opens Google Images in a private Microsoft Edge WebView2 session and requests SafeSearch. Results can vary and filtering is imperfect. The Wikipedia option sends the query to English Wikipedia and loads thumbnails from Wikimedia without an age filter. The Browser button opens the Google search in your regular browser. Drawdrey never uploads your artwork or local references. Pinned pictures stay out of layers, saved projects and exports. Closing the window clears the panel.

## Pixel art and steadier lines

Choose **New canvas → Pixel art** and pick **32**, **64**, **128**, **256** or **300** for a square canvas. Start at **64** for a sprite or **300** for a landscape. Drawings up to 300 pixels on both sides open with a one-pixel pen and eraser. Zoom in to see the pixel grid, then press **P** to hide it.

| Pixel brushes | Pen stabiliser |
| :---: | :---: |
| [![Lantern Point, a 128-pixel lighthouse scene with the Pixel brush library](docs/screenshots/pixel-art.png)](docs/screenshots/pixel-art.png) | [![Paired strokes with the same input, unfiltered on the left and stabilised at 72% on the right](docs/screenshots/stabiliser.png)](docs/screenshots/stabiliser.png) |

**For pixel art**, tap the active brush again and choose **Pixel**. All 11 tips draw on whole cells and ignore pen pressure, smoothing and paper texture. Use 100% opacity for solid colour. For single stamps, tap once with a Details brush. Drag to repeat. Pixel brushes also keep the edges sharp when transforming a selection. Choose **Export PNG** for the original size or **Export PNG at 8×** for a larger copy when the output fits the image limits. Neither export includes the grid.

**For steadier lines**, select a Studio or Jelly brush, tap the size in the top bar and adjust **Stabiliser**. The mint line in the preview shows the effect on a wobbly stroke. Try **65%** for clean outlines and a lower value for quick sketching. At **0%** the pen follows the input directly. The setting is saved for the next session.

## Jelly brushes

Tap the active brush again and choose **Jelly** at the top of the library. The 30 new brushes are built into Drawdrey. **Studio** holds the original 40. Both collections work with Brush, Smudge and Eraser.

| Glaze | Tapered lines | Colour |
| :---: | :---: | :---: |
| [![Jelly gloss, translucent gel and drops](docs/screenshots/jelly-glaze.png)](docs/screenshots/jelly-glaze.png) | [![Pen and pencil strokes with pressure-sensitive tips](docs/screenshots/jelly-lines.png)](docs/screenshots/jelly-lines.png) | [![Solid colour, dewy paint and a splattered wash](docs/screenshots/jelly-colour.png)](docs/screenshots/jelly-colour.png) |

| Shading | Highlights | Sprinkles |
| :---: | :---: | :---: |
| [![Soft shading and rim lighting](docs/screenshots/jelly-shading.png)](docs/screenshots/jelly-shading.png) | [![Reflections and glossy highlights](docs/screenshots/jelly-highlights.png)](docs/screenshots/jelly-highlights.png) | [![Shimmer, crumbs, jelly hearts, bubbles and gems](docs/screenshots/jelly-sprinkles.png)](docs/screenshots/jelly-sprinkles.png) |

Try **Glaze → Jelly gloss** in pink or teal. Trace a curve and press harder for a fuller stroke. Switch to **Dew drops** and tap once for a single bead. For soft shading, layer **Colour → Dewy paint** over a solid base. **Shading → Colour melt** picks up pigment from the active layer at the start of a stroke and mixes it with your chosen colour. Tap **Highlights → Eye lights** to place a pair of reflections.

## Studio brushes

| Anime linework | Gloss and shine | Light effects |
| :---: | :---: | :---: |
| [![An illustrated violet eye with tapered lashes and sparkling highlights](docs/screenshots/anime.png)](docs/screenshots/anime.png) | [![Glossy ink, hair shine, lip gloss, glass and silk ribbon strokes](docs/screenshots/gloss.png)](docs/screenshots/gloss.png) | [![Light pen, soft glow, star glints, fairy dust and bokeh on a dark canvas](docs/screenshots/light.png)](docs/screenshots/light.png) |

Tap the active brush again. Pick **Anime → G-pen** for lashes or **Hair strands** for flowing locks. Lift the pen to taper the ends. For a polished finish, add a layer and sweep **Gloss → Hair shine** across a darker area. Tap **Light → Star glints** once for a catchlight in each eye. The colour circle sets your paint colour, including for brushes with coloured previews.

Tap the size in the top bar for **Pen pressure**. Choose **Light** to get fuller strokes with less pressure, **Normal** for the default response, **Firm** for finer lines or **Off** for constant pressure. Drawdrey remembers the setting. Tilt a compatible Windows Ink pen to shade with the side of the HB pencil, 6B graphite or Conté.

## Editing and drawing guides

- **Select and transform**. Tap the arrow beside Save or press **V**. Draw a loop around the paint you want to move, drag a rectangle or ellipse, or choose Whole layer. Drag to move, use a corner to resize proportionally or turn the mint handle to rotate. **Copy** keeps the original on the same layer. **Done** commits one undoable edit. **Cancel** restores the original. The canvas crops anything beyond its edges.
- **Insert image**. Choose this from the drawing name menu to bring a PNG, JPEG or BMP into the current drawing. Position it and tap Done to add it as a new top layer. Reduce its opacity and add a blank layer above it to trace.
- **Clipping Mask**. Paint a base shape, add a layer above it and choose **Layers → ••• → Clipping Mask** on the upper layer. Shade the shape without changing its pixels. Consecutive clipped layers share the nearest unclipped layer below them.
- **Blend mode**. Open the same layer menu and try Multiply for shadows or Screen for highlights. The other modes are Normal, Overlay, Darken, Lighten, Add and Difference. Merge down is available for ordinary layer pairs and for a clipped layer directly above its base when the result can preserve the effect.
- **Drawing guides**. Press **D** or choose Drawing guides from the drawing name menu. Brush, Smudge and Eraser support vertical, horizontal, quadrant and eight-way radial symmetry. You can also show a square grid. Guides only appear on screen.

## Drawing with a pen

- Drag the upper side slider for size and the lower one for opacity or smudge strength. Press **F1** to move the sliders to the other side. **Tab** hides the controls.
- Use **Smudge** to blend paint on the active layer. Brush, Smudge and Eraser keep separate tips, textures, sizes and strengths.
- Tap the colour circle for the colour wheel and six recent colours. Drag the circle straight onto an enclosed area to fill it. Fill uses the visible picture for boundaries and paints the selected layer.
- With Brush selected, hold still to sample the colour underneath. Pause at the end of a line, oval or upright rectangle to snap it into shape. Drag before lifting to adjust it. Hold gestures pause in mirror mode.
- Pinch and twist with two fingers to zoom and rotate. Press **0** to reset the view. Tap with two fingers to undo or three to redo.
- Open **Layers → ••• → Alpha Lock** to recolour existing paint while preserving its transparency. Switch it off to erase or extend the shape.

## Brushes and textures

Tap the active Brush, Smudge or Eraser to open its library. There are 81 tips. Each brush remembers its size for the session. In Studio and Jelly, Paper, Linen and Speckle change the surface of freehand strokes. None restores the brush's original texture. The previews reflect the selected texture.

| Group | Brushes |
| --- | --- |
| Essentials | Studio pen, Pencil, Marker, Airbrush, Paintbrush |
| Dry media | Charcoal, Chalk, Crayon, Oil pastel, Dry brush |
| Effects | Watercolour, Spray, Halftone, Crosshatch, Chisel pen |
| [Anime](docs/screenshots/anime-strokes.png) | G-pen, Manga liner, Cel shade, Hair strands, Soft blush |
| [Gloss](docs/screenshots/gloss.png) | Glossy ink, Hair shine, Lip gloss, Glass, Silk ribbon |
| [Light](docs/screenshots/light.png) | Light pen, Soft glow, Star glints, Fairy dust, Bokeh |
| [Paint](docs/screenshots/paint.png) | Gouache, Oil bristle, Wet acrylic, Fan brush, Cloud wash |
| [Sketch](docs/screenshots/sketch.png) | HB pencil, 6B graphite, Conté, Felt tip, Sumi brush |
| Jelly · Glaze | Jelly gloss, Syrup, Clear gel, Pearl cream, Dew drops |
| Jelly · Linework | Jelly liner, Soft sketch, Sugar pencil, Lash flick, Detail nib |
| Jelly · Colour | Solid fill, Dewy paint, Soft cream, Tint wash, Puddle wash |
| Jelly · Shading | Air blush, Velvet shade, Colour melt, Milk veil, Rim light |
| Jelly · Highlights | Wet shine, Lip glints, Eye lights, Gloss comb, Satin glow |
| Jelly · Sprinkles | Sugar dust, Crumbs, Jelly hearts, Bubbles, Gem drops |
| Pixel · Lines | Thin pixel, Medium pixel, Big pixel |
| Pixel · Scatter | Big scatter, Small scatter, Dense scatter, Round scatter |
| Pixel · Details | Leaf, Foliage, Flower, Sparkle |

## Artwork and files

- The default canvas matches the drawing area when the page is created, with 2560 pixels on the long side. New canvas also offers 1600 × 1200 landscape, 1200 × 1600 portrait, 2400 × 2400 square, 1920 × 1080 Full HD and 3840 × 2160 4K UHD. Resizing the window changes the view and preserves the artwork’s dimensions.
- Project files preserve pixels, layer order, visibility, opacity, Alpha Lock, blend modes, clipping masks, active layer and paper visibility. Undo history and tool choices last for the session.
- Opening a PNG, JPEG or BMP starts a separate project. Export writes a flattened PNG at full resolution, including transparency when Paper is hidden. The image limit is 4096 pixels per side and 12,582,912 pixels total. The app supports up to 12 layers with a combined pixel budget of 192 MiB.
- Direct2D draws the interface and displays the canvas. The CPU updates premultiplied BGRA pixels in the changed area. Undo records touched 64 × 64 tiles with a history target of 128 MiB or 160 edits. Drawdrey reads project versions 1 to 4. It writes version 2 for ordinary layers, version 3 for Alpha Lock, and version 4 for clipping masks or non-Normal blend modes. Version 4 files need Drawdrey 1.4 or newer.
- After a pause in drawing, the first window writes a recovery snapshot to `%LOCALAPPDATA%\Drawdrey\Recovery.drawdrey`. Saving or intentionally discarding the picture clears it. Other windows require manual saves.
- Windows Ink pen input uses pressure and the inverted eraser flag when reported by the driver. With legacy mouse-only tablet drivers, use Size to control width. Touch moves the page by default. Help and preferences lets you enable finger painting. Mirror mode reflects freehand, smudge and eraser strokes. Sidebar position, finger drawing, hold gestures, pressure and smoothing preferences are kept in `%LOCALAPPDATA%\Drawdrey\Preferences.bin`.

## Keyboard and mouse

| Action | Shortcut |
| --- | --- |
| Brush, Smudge, Eraser, Fill, Picker, Shapes, Pan | B, S, E, G, I, U, H |
| Select and transform, drawing guides | V, D |
| Apply selection, cancel selection | Enter, Esc |
| Insert an image as a layer | Ctrl+Shift+O |
| Undo, redo | Ctrl+Z, Ctrl+Y or Ctrl+Shift+Z |
| New, open, save, save a copy, export PNG | Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S, Ctrl+E |
| Brush size | [ and ] |
| Toggle the pixel grid | P |
| Show or hide the reference photo | R |
| Paste a picture as a reference | Ctrl + V |
| Pan | Space + drag or middle button |
| Pick a colour | Right mouse button |
| Fit page, focus, tips | 0, Tab, F1 |
| Cancel stroke, dismiss a menu, leave focus | Esc |

## Silent install

Close Drawdrey and run the following in PowerShell from the folder containing the downloaded installer. This installs for the current user without opening the app. The second command prints the installed version, build and installation type.

```powershell
$setup = Start-Process -FilePath .\Drawdrey-Setup.exe -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-' -WindowStyle Hidden -Wait -PassThru
if ($setup.ExitCode) { throw "Drawdrey Setup failed with exit code $($setup.ExitCode)." }
& "$env:LOCALAPPDATA\Programs\Drawdrey\Drawdrey.exe" --version | Out-String
```

Add `/TASKS=desktopicon` to the installer arguments to create a desktop shortcut. See [Inno Setup command line parameters](https://jrsoftware.org/ishelp/topic_setupcmdline.htm) for more options.

## Build and test

Use the x64 MSVC C++ Build Tools from Visual Studio 2019 or newer. Run `build.cmd` from the project root. On the first build, `sdk.ps1` fetches two pinned Windows SDK NuGet packages and the Microsoft WebView2 SDK into `.build`, verifies their SHA-256 hashes and extracts headers, libraries and tools locally. Use `build.cmd stage` to compile to `.build/Drawdrey.exe` while the main app is open. The executable statically links the C++ runtime and the WebView2 loader. The WebView2 SDK licence and notices are embedded as resources. In-app Google Images uses the Microsoft Edge WebView2 Runtime when available. The optional icon generator needs Python 3.8 or newer. The ICO file is already supplied.

Run `test.ps1` in PowerShell after building. The tests cover 280 Studio and Jelly brush and texture combinations, all 11 pixel brushes, exact PNG scaling, pen stabilisation, search controls and reference isolation. Search tests run offline. They simulate pressure, tilt and touch gestures, exercise a hidden native window, save and reload images and projects, and render interface previews. The tests write files in `tests/output`. They do not exercise a physical stylus or measure end-to-end input latency.

Run `.\installer.ps1` after building to create `.build\Drawdrey-Setup.exe`. It downloads the pinned Tools.InnoSetup 7.1.1 NuGet archive, verifies its SHA-256 digest and runs the compiler locally. On a clean Windows account, run `.\tests\installer.ps1` to exercise silent install, version reporting, reinstall and uninstall in a temporary folder. This test creates and removes a real Start menu shortcut and Installed apps entry. It stops if either already exists. Pass `-Stage` to both scripts for a staged build.

## Updates from main

Each push to `main` runs the Windows release workflow. Only a passing build at the current branch tip is published. The workflow number is the release number. A release contains the Windows installer, the app executable, a portable ZIP and a signed update manifest. Development builds default to build 0.

Drawdrey checks the public GitHub release over HTTPS at startup, every 30 minutes and from **Check for updates** in the drawing name menu. The app needs no GitHub account or extra software. It checks a small manifest first and downloads the matching executable only after the user chooses **Update**. The release must have a higher build number, a valid P-256 signature and a matching SHA-256 executable digest. This authenticates updates to Drawdrey. The installer and app do not have Windows Authenticode signatures. Windows may show an unknown publisher warning.

If you have build 1, [download the latest ZIP](https://github.com/CostaYannakis/Drawdrey/releases/latest/download/Drawdrey-Windows.zip) once to switch to public updates. The release check sends no drawing data. Portable copies need a writable folder. After a confirmed update the app saves pending edits, keeps the previous EXE with a unique .bak suffix and reopens the saved project. To roll back, close the app and restore the backup to a separate .exe name.

The Actions signing key is kept in the `DRAWDREY_RELEASE_KEY` repository secret. The app contains only the public key in `src/publisher.h`. Keep the workflow name and file stable to preserve the build sequence. The signing script runs in PowerShell 7. A maintainer with the local DPAPI-protected signing key can also use `release.ps1 -LocalKey` after setting `DRAWDREY_BUILD` and completing both the build and tests. Never commit signing keys.

To test a published download without installing anything, run `Drawdrey.exe --verify-release` and check the process exit code. Zero means the signed manifest and executable verified.
