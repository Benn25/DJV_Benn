# DJV_Benn — Roadmap

*Last updated 2026-12-03.*

Goal: make DJV feel at home for reviewing Blender renders.

Status legend: `[ ]` todo · `[~]` in progress · `[x]` done

---

## Done so far (all on branch `benn/dev` of the fork)

| Commit | What |
|---|---|
| fc730a9 | Alpha blend **"Auto (by file type)"**, default on: EXR premultiplied, others straight (viewport, compare, export). HUD time shows `1596  #610/2604  00:01:06:12  66.50s` (frame, 0-based index/last, timecode, seconds). DJV Studio line removed from the first popup. |
| 8c9e78a | Color tool: **"Blender:" menu** listing every Blender found (Program Files, Steam, **Blender Launcher library**, folders added by hand) + **"Blender folder:"** picker. Choosing one loads its `config.ocio` with Blender's defaults (sRGB / **AgX**). **Looks filtered by view** like Blender. Config named "Blender 5.2.2 LTS". |
| 38a6d92 | Status bar: **RAM** (DJV / system used / total) and **VRAM** (DJV / card total), every second. |
| a8d38c0 | Sequences named by range everywhere (`shot_[0986-3590].exr`) instead of the first frame. |

**Also on `benn/dev` (with tlRender changes, in the fork github.com/Benn25/tlRender, branch `benn/dev`):**

| Commit | What |
|---|---|
| 79e453f | **Cache**: read-behind is a **% of the video cache** (default 25%), and for image sequences both sides fill **from the playhead outwards, 2 ahead : 1 behind** (in parallel — several requests in flight). Movies keep the old order (their decoders need it). |
| 6bdd9e0 | **Pixel probe**: hold **right mouse button** and drag → X/Y, file RGBA (float, unclamped), displayed RGB (CM), HSV, luminance (weights of the file's color space). Plain right-click still opens the context menu. |
| 9d3cd9b | **Timeline ruler** in round frame steps (1000, 1100, 1200…) instead of minutes (1440, 2880). |
| d6a3fed | **Auto-reload** a sequence while it grows on disk (every 2 s, while stopped; keeps the frame). Setting in Settings → Image sequences. |
| 98aa2af | **Scopes tool** (Shift+F6): histogram, waveform, vectorscope — of the displayed picture (same OCIO as the viewport) or of the file values. |
| d524f84 | **Layer stacks** (Layers tool, Shift+F7): "Stack Open Files" / "Add Layers…" / "Save As…"; per layer: visibility, order, offset (frames), input color space incl. **View inverse** (JPG saved "as render" → displays exactly as saved under AgX, verified pixel-exact). Composited in scene-linear, per-layer alpha (EXR premult). Timeline shows one track per layer, top layer on top. Selecting all frames of a sequence now opens it once. |
| 0c8f1f3 | **30 fps default** (sequences, stacks; your setting updated too). No repeated name row on layer tracks. `DJV_CACHE_BENCH=1` logs cache fill speed. |
| 81f8a06…3b81970 | **Cache** sized from the frames actually read (all layers counted: 99 GB → 30 GB for the same setting); more read threads by default; layer stacks fill both ways from the playhead. |
| e31d6f2…e1f0f94 | **Loupe** on the right-drag probe: ×8, crosshair, wheel averages 1 px / 3x3 / 5x5 (note above, average as a square off the box's lower-right corner); held inside the picture; mouse in raw relative mode, pointer hidden, exponential speed curve. |
| 9bcf055 | **One color readout**: HUD picker, Color Picker tool (Displayed / File / Pixel) and loupe all show the probe's sample of the picture; swatches opaque (a premultiplied glow pixel has color and alpha 0, so it was drawn black). Ctrl+Left starts the probe too. |
| 894ea9c…208c4d1 | **Frame shuttle** (left-drag on the picture): 5.7 px a frame, **Shift** = 20 px (fine, live during the drag). Endless: mouse in relative mode (system pointer speed applied); the pointer wraps round the viewport's edges like Blender. At the PC (4bb96ef): the **system pointer**, held in the viewport and jumped at the edges — no lag. Over **Parsec** (detected from Parsec's log): the system pointer is hidden and DJV draws its own ↔ pointer, since Parsec only sends relative motion while the remote pointer is hidden and undoes moves of a visible one. Blender equivalent: the `blender/parsec_grab` add-on. Frame number + #index under the cursor while scrubbing. |
| ff600b9, 77c1d99 | **Playback timing**: 1 ms timer resolution (Windows rounded the loop's 5 ms sleeps to 15.6 ms); Scopes measured off the main thread; playback report in the log every 5 s. Image-seq settings v2: saved 24 fps / 8 threads upgraded once to 30 / 16. HUD timecode and seconds count from the first frame. |
| 1b69e3d…f7ca23c | **Panels (Blender-style)**: collapse by clicking the header, drag across headers to collapse/open several; dock left or right; reorder by the grip (header follows the pointer); closed panels kept as left; order/side/collapsed saved. Scopes: resizable by grips, each collapsible (drag across titles too). Layers tool: per-layer file info. JPG shown with the Standard view (a70659f). |
| 93042993…c458e11 | **Timeline thumbnails**: zoomed out, a centered slice every 20 frames (40, 60… so a slice is never less than 1/3 of the picture); thumbnails made 8 at once (~5× faster). |
| 79a35d029 | **Frames written over are read again** (a render redoing frames); holes in a sequence held. |
| c8b51912c | Files opened from Windows go to the **DJV already running**, as tabs. |
| 17a5069de…294b45fa6 | **Render reports**: the frames a render just wrote, in the status bar and top middle of the viewport (fades out there, stays in the status bar). |
| bbd7353ba…7a950ae65 | **Refresh lines** on the timeline where a render has been done again up to; watched in layer stacks too; how long the frame took to render. |
| 661510485…9bad7e8ae | **Blender-style widgets**: subpanels and sliders drawn and worked as Blender does; sweeps (one stroke sets several check boxes / subpanels); panels with fluid contents; scopes sized to a part of the screen. |
| eaedadc09, db8140a23 | Refreshes by part, **↑ / ↓ jump between them**; low memory shown in orange red (status bar + timeline), a click on it empties the cache. |
| 4a83778a5 (tl bcf98d94) | **A-B range** set and dragged on the timeline itself (Shift+drag): a temporary in/out. |
| dcfe339a7…53f2da986 | Frames written over caught while playing; refresh lines green for a series, orange for a frame alone. |
| bc54830ba, f34a6936f | **Holes in a sequence**: a banner in the viewport while one is shown; dimmed and striped on the timeline. |
| d1f9bd05b | Pictures and movies read as sRGB and shown with the Standard view (EXRs keep AgX). |
| 20b50444c | **Wipe**: the line appears near the pointer and drags freely; a rotation handle at 25% of the picture's smaller side, a center dot, antialiased. Shift = finer, Ctrl = snap; double click resets. |
| bc27d0c37 (tl 9fb3bd6a) | **Compared timelines shown by default**: one row per file, striped with an amber line where a file has no frames. |
| 03a1a2434 | **Export in the background**: a snapshot taken at the click (range incl. the A-B range, files, compare, color), a progress bar + cancel cross in the status bar; the app stays usable; frames arriving later are not added, frames re-rendered inside the range are. |
| 349ef1c77 (tl 63109084) | **Compare: the range played is the union of A and B** (by timecode: where each file's times fall; from the start of file: from A's start, as long as the longest). B's new / re-rendered frames are watched like A's. B stays drawn where A has no frame; a whole in/out range is no longer saved as if it were a user mark. |
| 731ed5ba6 | **UI scales with the screen**: the display scale is the one on a 4K screen (1.5 = Windows' 150%); other resolutions get the same proportion (1440p 1.0, 1080p 0.75), measured on the screen's shorter side, checked every second (Parsec resolution switches, window moved). Settings > Style > "Scale with the screen", on by default. |
| (this commit; tl 09d71ae0) | **Cuts marked automatically**: a 32x18 signature of each frame is taken as it enters the cache (nothing is read twice); a cut is a change at least 3x its neighbours', so fast moves and flashes are left alone. Light blue "Cut" markers, not counted as a change to the review, removed with the file. Settings > Playback "Mark cuts", on by default. |
| (this commit) | **Drawing and marker buttons** right of the FPS: draw, erase, undo, redo, clear, add marker. Right click: assign a shortcut (a key in use is refused, keys in use listed) or clear it. **M** adds a marker, or removes the one on the frame; Mute has no default key any more. |
| (this commit) | **Ctrl + middle drag sizes the interface** anywhere but over the picture, saved on release, as in Blender. |
| (this commit; tl 09d71ae0) | **Scrubbing on every timeline row** in a comparison: B's, the file names, the gaps. |
| (this commit) | One popup per right click: a control's own popup no longer gets the tool bars' menu on top of it. |

Build only DJV after code changes: `rebuild-djv-only.bat` (a few minutes) instead of the full `build-djv.bat`.

---

## 0. Code survey (2026-10-13) — what already exists

Tested on one of Benn's real Blender 5.2.2 EXR sequences (frames 0986–3590).

| Item | Status in current DJV | Where |
|---|---|---|
| 1.1 Open on double-clicked frame | **Already works** (opening `shot_1596.exr` lands on 1596). Only the tab/title still says `shot_0986.exr` (named after the first frame) — misleading. | `App/AppFiles.cpp` `_openItems` (#490) |
| 1.2 0-based index | Missing. HUD has items FileName / Info / Cache / Time / ViewZoom / ColorPicker / Render, each placeable in a corner. Time uses the single global time unit. | `Models/ViewportModel.h` `HUDItem`, `UI/Viewport.cpp` |
| 1.3 Blender folder → config | Missing. Benn's Blenders are portable: `C:\no install prog\blender\stable\blender-<ver>\<x.y>\datafiles\colormanagement\config.ocio` (4.5.14, 5.1.2, 5.2.2, + dailies) | `Models/OCIOModel.cpp` |
| 1.4 Input color space from file | **Mostly there**: reads `colorInteropID` first, then EXR `Chromaticities`, then video tags, then the config's file rules. With Blender's own config, `lin_rec2020_scene` is an alias → matches. With DJV's built-in config it may not (aliases there lack `_scene`) → to fix: also match `interop_id` and strip `_scene`/`_display`. | `Models/ColorModel.cpp` `_declaredColorSpace` |
| 1.4b Exposure order | **Same as Blender**: exposure is applied in linear, before the OCIO view. Missing: Blender's post-view **Gamma**, look-by-view filtering. | `tlRender/GL/RenderShaders.cpp` |
| 1.6 Cache order | Forward fills first from the playhead (good). Read-behind is in **seconds** (capped at 25 % of the cache) and is requested **from the far end toward the playhead** (not nearest-first). No interleave. | `tlRender/Timeline/PlayerPrivate.cpp` `cacheEvictAndFill`, `PlayerOptions.h` |
| 1.7 Pixel probe | HUD "Color picker" exists but reads back the **rendered/display** pixel (after OCIO), not the file's float values. No HSV. A Magnify tool exists. | `tlRender/UI/Viewport.cpp` `_sampleUpdate` |
| 1.8 Multilayer EXR | Reader parses parts/layers; **File → Layers** menu + Next/Prev layer actions exist. To test with a real multilayer file. | `tlRender/IO/EXRRead.cpp`, `App/FileMenu.cpp` |
| 1.9 Scopes | None. | — |
| 1.10 Alpha | One global "Alpha blend" (None / Straight / Premultiplied), **default Straight**, saved in settings. Renderer already accepts per-file options → per-file-type "Auto" is easy. | `ftk/Core/RenderOptions.h`, `UI/ViewWidgets.cpp`, `UI/ViewportBinding.cpp` |
| UI: DJV Studio line | In the Setup dialog start page. | `UI/SetupDialog.cpp` |
| UI: RAM/VRAM | Not in the status bar. | `App/StatusBar.cpp` |

**Where changes land:** DJV in Benn25/DJV_Benn, tlRender in Benn25/tlRender (forked 2026-10-13, moved from bennXeffect 2026-11-08). feather-tk is never modified.

---

## 1. Must have (from Benn)

### 1.1 Open a sequence on the frame that was double-clicked  — **TOP PRIORITY**
- [x] **Already works in current DJV** (tested: opening `shot_1596.exr` lands on 1596). Tab/title now show the range instead of the first frame (a8d38c0).
- [x] Double-clicking `shot_0137.exr` in Explorer must open the sequence **positioned on frame 137**, not on the first frame.
- Today DJV detects the sequence and starts from the lowest frame number, so to check one image you have to hunt for it.
- The whole sequence stays loaded, so you can still scrub around it.
- Applies to EXR first, and to every other sequence format (PNG, JPG, TIFF…) too.

### 1.2 Frame info shown on every frame (both at once, not either/or)
- [x] **Time in both formats at the same time** (HUD, fc730a9): frame count **and** real time (timecode / seconds).
  - Today you have to choose one time unit; we want both shown together.
  - FPS must be settable, so the real time is correct.
- [x] **Frame number in both forms at the same time** (HUD, fc730a9):
  - the **real image number** from the filename (e.g. `0137`), and
  - the **index counted from 0** within the loaded sequence (e.g. `36` if the sequence starts at 0101). Probably not in DJV today.
- [ ] Visible on every frame (overlay / HUD and/or the timeline area — to decide).
  - **Already there:** the filename overlay at the top-left of the viewer (e.g. `shot_1596.exr`) → the real frame number is covered. Add next to it the **0-based index** (+ times).
  - Why it matters: Benn starts renders around frame 900 (room to add shots before), so file number ≠ position in the edit; the 0-based index gives the real position.
- [ ] The "Time units" choice (Setup dialog + settings: Frames / Seconds / Timecode — pick ONE) is exactly the problem: show **all of them at once, all the time**: file frame number, 0-based index, frames, seconds, timecode (+ FPS). Each one toggleable, but several at the same time — not a single choice. Remove/replace that one-choice step in the first-run Setup dialog.
- [ ] "Plus si affinités": other useful live info next to it (e.g. total frames / range, current file name, resolution, color space in use, render time from metadata…) — to pick later.

### 1.3 OCIO: pick the Blender folder, DJV finds the config  (from Benn)
- [x] In the OCIO settings, add **"Use Blender installation…"** (8c9e78a: "Blender:" menu + "Blender folder:"): you pick the Blender install folder (e.g. `C:\Program Files\Blender Foundation\Blender 4.2`) and DJV finds `config.ocio` itself.
  - Blender's layout: `<install>\<version>\datafiles\colormanagement\config.ocio` (e.g. `…\Blender 4.2\4.2\datafiles\…`). Search inside the picked folder; if several version folders exist, take the highest one or let the user choose.
  - Also accept picking the version subfolder, or `blender.exe` itself.
  - Show which config was found (path + Blender version), and remember it between sessions.
- [x] Bonus: auto-detect installed Blenders (incl. Blender Launcher's library folder) (`Program Files\Blender Foundation\*`, Steam, portable folders already used) and list them directly, so in most cases you don't even need to browse.
- [x] Blender-like default once loaded (sRGB / AgX).

### 1.4 Smart input color space per file type  (confirmed by Benn)
- [ ] Each file gets the right input color space automatically, based on its type (and metadata when present):
  - EXR → scene-linear (Linear Rec.709 / the config's `scene_linear` role).
  - PNG / JPG / TIFF 8-bit saved "as render" → already display-referred (sRGB, view baked in): don't apply the view transform a second time.
- [ ] **Read the color space tag Blender writes in the file** and select accordingly — EXRs won't always be the default linear space (e.g. ACEScg / ACES 2, Linear Rec.2020, …).
  - Blender's default scene-linear space is **Linear Rec.709**; newer Blender versions also let you choose the working space (Rec.2020, ACEScg…). To verify per Blender version: which EXR header attributes it writes (chromaticities, color space name / interop ID) and map them to the OCIO config's color spaces.
  - Fallback order: file tag → OCIO `file_rules` of the config → file-type default → user default.
- [x] **Benn's real setup (main test case):** works — resolves to "Linear Rec.2020 (file)" with both the built-in and Blender's config. Blender working space = **Linear Rec.2020**, EXR output color space = "Follow Scene" → EXRs should be Linear Rec.2020. DJV must detect this and not show them as Rec.709 (which would look desaturated / wrong).
  - **Confirmed (Blender 5.2.2 LTS EXR):** header has `colorInteropID: lin_rec2020_scene` → this is the tag to read. Map interop IDs (`lin_rec709_scene`, `lin_rec2020_scene`, `lin_ap1_scene` = ACEScg, `lin_ap0_scene`, `srgb_rec709_scene`…) to the OCIO config's color spaces (OCIO 2.5 configs carry `interop_id` on color spaces → match on that first).
  - DJV already shows all the Blender stamp metadata in the Information panel (Camera, Date, File, Frame, FrameRange, RenderTime, Scene, Software, Time, colorInteropID…) → the metadata part is mostly done; only the display/overlay of chosen fields is left.
- [ ] Manual per-file override stays possible.

### 1.4b Same color options as Blender  (from Benn)
- [ ] DJV's color settings mirror Blender's **Color Management** panel, with the same names and behavior:
  - Display Device, View Transform, Look (filtered by view), Exposure, Gamma, Curves (optional), Sequencer / working color space, and the per-image input color space ("Color Space" of an image node).
  - Same defaults as Blender for the loaded config.
- [ ] Goal: settings copied 1:1 from Blender give the exact same image.
- Hook: tlRender's per-file `setOCIOInputResolver` (already used in `lib/djv/UI/ViewportBinding.cpp`).

### 1.5 Layered display of several sequences at once  (from Benn) — **done (d524f84)**, see the Done table. Next: drag clips in the timeline to offset (now a number field), per-layer opacity.
- [ ] Show several image sequences stacked as layers (layered renders: e.g. an EXR sequence over a JPG sequence), all in sync on the same frame.
- [ ] **Each layer gets its own input color space** (see 1.4), and everything is converted into one common working space, then shown through one display/view → all layers look correct in Rec.709 together.
  - The EXR layer is linear → goes straight in; the JPG layer is display-referred → must be converted back (inverse view / sRGB → linear) before compositing, or composited in display space. To decide: where the compositing happens (linear is correct for "over" with alpha).
- [ ] Per-layer controls: visibility, order, opacity, blend mode (at least "over" with alpha).
- [ ] Sequences with different frame ranges/start numbers: align by real frame number (from filename) by default.
- Existing A/B compare (incl. its "overlay" mode = B over A at 50% opacity) is good and stays as is — it's for comparing, not for layered renders. Layered display (1.5) is a separate, proper alpha-"over" stack of N layers.
- Note: DJV already has A/B compare and per-layer OCIO input (`DisplayOptions::ocioInput`) — check how much of this can be reused.

### 1.7 Pixel probe on right-click-drag, like Blender's Image Editor  (from Benn)
- [x] Hold right click (Blender: sample) and drag over the image → live readout of the pixel under the cursor, in a bar/tooltip, while held:
  - X / Y position,
  - **RGBA as stored in the file (full float)**, e.g. `R:1.2345 G:0.0123 B:0.5000 A:1.0000`,
  - color after the display transform (CM / view-transformed RGB),
  - **HSV** and luminance (Y),
  - small color swatch.
- [ ] Should show values for the current layer/pass (multilayer EXR) and handle values >1 / negative (no clamping).
- Note: DJV has a Color Picker tool already — check what it reads (file values vs display values) and reuse it.

### 1.8 Multilayer EXR  (from Benn)
- [ ] Must work with Blender multilayer EXRs (view layers + passes: Combined, Depth, Normal, Cryptomatte…).
  - Code check: tlRender's EXR reader already parses parts and layers (`IO/EXRRead.cpp`) → probably works at least partly. **To test with a real Blender multilayer EXR**, then fix what's missing: layer/pass picker with Blender names, single-channel passes (Depth/Alpha) shown as grey, data passes (Normal, Vector, Position) shown raw without view transform.

### 1.9 Scopes: histograms & co  (from Benn)
- [x] No histogram in DJV today (code check: nothing found). Add a Scopes panel like Blender's (98aa2af):
  - **Histogram**: Luma + R/G/B (overlaid or separate), linear/log scale, handles values >1 (HDR range).
  - **Waveform** (luma / RGB parade) → contrast check across the frame.
  - **Vectorscope** → saturation/hue check.
- [x] Option: scopes on file values (scene-linear) or on display values (after view transform).
- [x] Live update while playing (can be computed on the GPU or on a downscaled image to stay fast).

### 1.10 Alpha: premultiplied vs straight, automatic per file type
- **Confirmed bug (Benn, 2026-10-13):** DJV shows Blender EXRs as *straight* by default → wrong (edges/soft areas look bad); set to premultiplied they look right. Fix the default first.
- [x] Default per file type, so there is nothing to think about (fc730a9, "Auto (by file type)"):
  - **EXR → premultiplied** (OpenEXR standard; Blender writes EXR premultiplied).
  - **PNG → straight** (PNG standard; Blender writes PNG straight).
  - TIFF → read the file's alpha tag (associated / unassociated).
  - JPG → no alpha.
- [ ] Layers (1.5): convert every layer to premultiplied, then composite "over" in linear.
- [ ] Manual override per file stays available; show the alpha mode in use in the info / status bar.

### 1.6 Cache: always fill outward from the playhead  (from Benn)
- [x] Caching starts **at the playhead** and grows outward: frames after it are loaded going forward (nearest first), frames before it going backward (nearest first) — never starting from the beginning of the sequence.
- [x] When the playhead jumps, caching restarts from the new position (already so).
- [ ] **Order of filling (Benn's preference, in this order of choice):**
  - **Done as 2:1 interleave with several requests in flight** (so both directions load in parallel, forward keeps priority). Still to measure on heavy renders.
  1. **Both directions at the same time** (truly parallel: forward and backward loading in parallel), if it does not slow down forward caching.
  2. Otherwise **interleaved**: 2 frames forward, 1 frame backward, repeat.
  3. If neither is good for performance: keep today's behavior (**forward first**, then backward).
  - Decide by measuring (EXR sequence, real frames/s when caching), not by guessing. Forward stays the priority for playback in every case.
- [x] The amount cached **behind** the playhead is set as a **% of the cache memory** (e.g. 25% behind / 75% ahead), not as a duration in seconds (today: "read behind" = 0.5 s default; Benn uses 1 s). The rest of the cache memory goes ahead of the playhead.
- **Decode benchmark 2026-10-14** (120 of Benn's frames, 2560x1440 RGBA half, NVMe, fresh buffers): frames/s at 16 threads — **DWAB 178** (current Blender setting, stops scaling ~180), DWAA 292, PIZ 302, B44A 493, none 412, **ZIP 509** (652 @24, 723 @32 threads). OpenEXR's own per-frame threads make it slower. DJV's overhead vs raw OpenEXR ≈10–15%. → **Recommendation: render review EXRs as ZIP (lossless, ~2.8x the size of DWAB, ~3–4x faster to cache).** Default read threads raised to half the cores (16 here), Benn's setting set to 16.
- **Measured 2026-10-14** (`DJV_CACHE_BENCH`, 30 GB cache, files in the OS cache): JPG 2560×1440 ≈ **880 frames/s**, EXR half-float RGBA ≈ **190 frames/s** — the whole cache fills in 3–5 s. 8 vs 16 read threads: no difference → limited by memory throughput (≈5–10 GB/s of decoded pixels written to RAM), not CPU. VRAM caching / GPU decode would not speed up filling (decode + RAM are the limit; no GPU decoder for EXR DWAB). Re-measure with the final heavy renders (more channels/4K, cold disk) — then more I/O threads (Settings → Image sequences) may help.
- To check: how DJV/tlRender orders cache requests today (read-ahead / read-behind settings in tlRender's Player).

---

## 2. Candidates (suggested — Benn to pick)

### Color / OCIO (match Blender)
- [x] Filter Looks by the selected View, as Blender does (8c9e78a) (e.g. only "AgX - …" looks under AgX).
- [ ] Exposure / Gamma that behave like Blender's (exposure in scene-linear before the view transform, gamma after).

### Blender metadata
- [ ] Clean panel for Blender stamp metadata (Frame, Camera, Scene, Render Time, Memory, Note, Hostname, Lens, Date…).
- [ ] Optional burn-in style overlay like Blender's stamp.

### Multilayer EXR
- [ ] View-layer / pass picker using Blender naming (`ViewLayer.Combined`, `Depth`, `Normal`…).
- [ ] (Later) Cryptomatte matte picking.

### Workflow
- [ ] *(Good to have / future — only if painless long-term)* Blender companion addon: "Open in DJV" that passes the scene's OCIO display / view / look (`-ocio -ocioDisplay -ocioView -ocioLook`).
- [x] **Auto-reload image sequences while Blender is still writing frames.** (Benn: wanted) — d6a3fed
- [ ] *(Planned, not now — Benn, 2026-10-22)* **Jump to scene cuts with ↑ / ↓.** Detect cuts and sudden changes between frames and jump to the next/previous one.
  - *Note (2026-11-18):* ↑ / ↓ now go between the refreshed parts (start, last frame of each part rendered again, end). Scene cuts would be added as more stops on the same keys, or need keys of their own; ask Benn when this is picked up.
  - *Fingerprint:* while each frame enters the player cache (tlRender cache thread, right after decode, image still in memory), compute a tiny signature: a 64×36 strided/averaged grid. About 0.1–0.3 ms a frame against 5–20 ms to decode: no work on the main thread, no playback slowdown. It reuses the decode the cache already does.
  - *Detection:* difference between consecutive signatures. A cut is a frame whose difference is well above the local typical one (e.g. > 3–4× the median over the surrounding second, and above a floor), as FFmpeg's scene detection does. Downsampling plus the adaptive threshold ignore Cycles noise and steady motion. Fades/dissolves don't trigger.
  - *Keep the results (Benn):* once a sequence is scanned and the cut positions are found, keep them; no rescanning. When a render adds frames (auto-reload), check only the new frame against the one before it. The cache handover on reload already keeps the decoded frames, so keep the cut list the same way, by frame time.
  - *Jumping:* a lookup in the list, instant. Cheap extras: tick marks on the timeline at the cuts, a sensitivity setting, an option to ignore 1–2-frame flashes.
  - *Decided (Claude's call, Benn: "performance is paramount"):*
    - **Past the cached part:** no scan-ahead. ↑/↓ stop at the last known cut and the HUD says the rest isn't scanned yet. Scanning ahead would mean extra full decodes competing with the cache and playback. Since Benn caches whole sequences, the cache fill covers the rest anyway.
    - **Layer stacks:** fingerprint every visible layer and count a cut when any layer cuts. Each layer is decoded anyway, so its fingerprint costs ~2 % of its own decode. The composite only exists on the GPU and isn't used.
    - **Timeline ticks:** yes, small marks at the cuts, redrawn only when the list changes, so no cost per frame.
  - *Effort:* about a day, mostly tlRender (signature + per-frame score in the player), plus the DJV actions/UI.
- [ ] *(Maybe someday — Benn, 2026-10-17)* **Per-layer pixel probe for layer stacks.** The right-drag probe, the HUD picker and the Color Picker tool show the composited result only. Show each layer's own values at the probed pixel (file values and displayed), top layer first, e.g. one line per layer in the probe panel plus a column in the Color Picker tool. Each layer's image is in the current video frame (`VideoFrame::layers`), read with `readPixel()` at that layer's own pixel, taking the offset and any size difference into account.

### UI
- [ ] Blender-style hotkeys / theme (to define).
- [x] Remove the "DJV Studio is the commercial version of DJV: https://grizzlypeak3d.com/djv-studio" part from the first popup (startup dialog).
- [x] Bottom status bar, like Blender's: show **RAM used** and **video memory (VRAM) used** live (e.g. "RAM 12.3 / 64 GB · VRAM 2.1 / 12 GB"), plus the image cache usage.
- [x] Timeline ruler labels are confusing: "1440" and "2880" are the major ticks at **1 min and 2 min** (24 fps × 60 s) printed in frames. Use frame-friendly steps instead (e.g. every 100 / 250 frames, adapting to zoom), show start/end frame numbers, and optionally the 0-based index scale.
- [ ] Other UI tweaks (Benn to list).

---

## 3. Bugs / platform

- [ ] **Windows 11: DJV not opening** (reported by many users; last tested ~1 year ago). 2026-10-13: our local build (3.7.5-dev) opens fine on Benn's Win11 machine — still to test the official installer / other machines. Test our build first; check `-log` output, the OpenGL 4.1 context, the GLES fallback (`FTK_GL_API=GLES_3`), and runtime DLLs.

---

## 4. Decided against

- **Vulkan instead of OpenGL** — not on the table: too much pain for too little (hypothetical) gain. It would mean rewriting the render backends of feather-tk and tlRender plus the OCIO GPU path (GLSL → SPIR-V), and diverging heavily from upstream. Win11 startup issues are fixed on the OpenGL side instead.

---

## 5. Setup notes
- Fork: https://github.com/Benn25/DJV_Benn (`origin`), upstream: grizzlypeak3d/DJV (`upstream`). Work branch: **`benn/dev`**. (Moved from the old bennXeffect forks on 2026-11-08; those are frozen — don't touch them.)
- tlRender submodule points at https://github.com/Benn25/tlRender (branch `benn/dev`), upstream grizzlypeak3d/tlRender. **feather-tk is never modified** (still grizzlypeak3d): what it lacks is built in DJV or tlRender instead.
- Build: `build-djv.bat` (runs via the `C:\DJV_Benn` junction — no spaces in the path, required by FFmpeg/MSYS2). The scripts are kept in `dev/windows/` in this repo; on Benn's PC they live in the folder above the repo (`C:\DJV_Benn\`).
- Run: `run-djv.bat`, or double-click an .exr: `register-djv-exr.reg` (run by Benn, not from Claude's sandbox) offers the build in "Open with", and the build scripts copy the 16 DLLs from `install-Release\bin` beside `djv.exe` so it starts without PATH. Close DJV before a rebuild, or the exe can't be replaced.
- `build-djv.bat` disables the machine's vcpkg MSBuild integration (`VcpkgEnabled=false`): otherwise vcpkg's zlib/libpng/OCIO leak into the build and the link fails. If the deps ever get built with vcpkg on, delete `ftk-Release`, `tl-Release`, `install-Release`, `build-Release` and rebuild.
- GitHub CLI logged in; push to the Benn25 forks works. See `CLAUDE.md` for how to work on this project (build, hidden tests, commits).
