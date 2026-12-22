# Working on DJV_Benn — notes for Claude sessions

Benn's personal fork of DJV, a media player, tuned for reviewing **Blender renders** (EXR sequences being written while he watches) on **Windows 11**. What is done and what is next: [ROADMAP.md](ROADMAP.md).

## Repositories

| What | Where | Branch |
|---|---|---|
| DJV (this repo) | github.com/Benn25/DJV_Benn (`origin`); upstream grizzlypeak3d/DJV | `benn/dev` |
| tlRender (submodule `deps/tlRender`) | github.com/Benn25/tlRender; upstream grizzlypeak3d/tlRender | `benn/dev` |
| feather-tk (ftk, inside tlRender) | grizzlypeak3d — **never modified** | — |

- Anything ftk lacks is built in DJV or tlRender instead (own widgets, own drawing).
- The old `bennXeffect/*` forks are frozen. Don't touch them.
- **Commits:** tlRender first and push it, then DJV with the updated submodule pointer.
  - Use Benn's usual git identity; see `git log`.
  - End messages with the `Co-Authored-By: Claude …` line.
  - **Push only when Benn asks.**

## Paths and build

- Source: `C:\no install prog\made with claude\DJV_Benn\DJV`.
  - `C:\DJV_Benn` is a junction to the parent folder. Build through it, because FFmpeg/MSYS2 break on paths with spaces.
- Scripts: copies are in [dev/windows/](dev/windows/); the live ones are in `C:\DJV_Benn\`.
  - `rebuild-djv-only.bat` rebuilds DJV and tlRender after code changes, in a few minutes.
  - `build-djv.bat` is the full build, dependencies included.
  - `run-djv.bat` runs the build.
- Running a build: `cmd /c "C:\DJV_Benn\rebuild-djv-only.bat > <log> 2>&1"`.
  - Then search the log for ` error |fatal error|LNK1104`.
  - Check the time on `C:\DJV_Benn\build-Release\bin\djv\Release\djv.exe`. MSBuild output is in Japanese (cp932), so match on the English tokens.
- **DJV must be closed to link** (otherwise LNK1104). Compile while it is open, then ask Benn to close it.

## How Benn wants things

- **Blender is the UI reference.** Design interactions the way Blender does them, details included: drags, sweeps over check boxes, panels, sliders, Shift for fine and Ctrl for snap, double click to reset.
- **Performance is paramount.**
  - Nothing heavy on the main thread or per frame.
  - Measure, don't guess.
  - Default 30 fps.
- **Never a console window**, from DJV or anything it starts.
- **Fluid layouts**: no fixed widths that break at other sizes.
- **Remote use over Parsec:** warping a visible pointer is undone by Parsec. Hide it and draw a substitute (see the frame shuttle in `lib/djv/UI/Viewport.cpp`).
- **Reports:**
  - Short messages in the status bar and the top middle of the viewport.
  - Everything worth knowing goes in the log (`djv::app::App: …`).
- **Code comments:** explain why, in full sentences, the way the existing code does.

## Testing

- **No simulated keyboard or mouse input on Benn's desktop**, ever. He may be using it.
- **Hidden runs** of the built exe test behaviour:
  ```powershell
  Start-Process C:\DJV_Benn\build-Release\bin\djv\Release\djv.exe -WindowStyle Hidden -PassThru -ArgumentList @(
    '-hideSetup','-newInstance','"<A file>"','-b','"<B file>"','-c','Wipe',
    '-command','"Compare/Absolute {}"',
    '-command','"Export/Movie {\"dir\":\"<dir>\",\"fileName\":\"x.mov\",\"overwrite\":true,\"exit\":true}"')
  ```
  - Commands are `Group/Action {json}`.
  - Use `Compare/Relative` / `Compare/Absolute` for the compare time. There is no `-compareTime` flag; an unknown flag makes DJV exit.
  - `Export/Movie` with `"exit": true` quits when done.
  - Also: `-playback Forward -loop Loop`.
- **Checking results:** ffmpeg/ffprobe are in `%LOCALAPPDATA%\Microsoft\WinGet\Packages\Gyan.FFmpeg_*\ffmpeg-*\bin\`.
  - Make test sequences with `ffmpeg -f lavfi -i color=c=red:s=320x180 -frames:v 20 -start_number 1 a.%04d.png`.
  - Check exported frames' content, e.g. scale each frame to 1×1 and read its color. Counting frames is not enough.
- **Settings and logs of hidden runs:** from the Claude desktop app, writes to `%APPDATA%` are virtualized. They land in `%LOCALAPPDATA%\Packages\Claude_pzs8sxrjxfjjc\LocalCache\Roaming\DJV`.
  - Settings persist between hidden runs there, e.g. the compare time. Set what a test needs explicitly.
  - Afterwards rename `djv.3.log`, `djv.3.prev.log` and `djv.3.json` there to `*.sandbox-copyN`, so later runs start clean.
- **Benn's real log** (`%APPDATA%\DJV\djv.3.log`) can be read. It is the first thing to look at when he reports a bug from a live session.
  - Never write his real settings.

## Architecture notes (things that took a while to find)

- **Compare (A/B):** `tl::getCompareTime` (tlRender `Timeline/CompareOptions.cpp`) maps the player's time to B's time.
  - Relative ("start of file"): B.start + (t − range start).
  - Absolute ("timecode"): t itself.
  - The player's video requests are in `Timeline/PlayerPrivate.cpp`.
- **Range played in a comparison:** the union of A and B (`App::_getPlayRange` in `lib/djv/App/AppFiles.cpp`).
  - It goes to the player through `PlayerOptions::timeRange`.
  - A change of range means a new player (`_playRangeUpdate` → `_activeUpdate`).
  - Where A has no frame, its `VideoFrame` has no layers. The layout (`getInfos` in `CompareOptions.cpp`) then takes the size of a file that has one.
- **Compared timelines:** `tl::ui::TimelineWidget` places each row with `_getOffset` and `TimelineItem::_contentOffset`. Stripes and amber lines mark where a file has no frames.
  - `p.timeRange` must be set before `_timelineUpdate()`.
- **In/out ranges** are saved on the files model item when the player is replaced. Only a narrowed one is kept (`getInOutMarks`); the whole range is not a mark.
- **Auto-reload** (`App::_autoReload`, `_frameTimesCheck`): sequences that grow or whose frames are written over are read again, B's too in a comparison. This runs only while stopped.
- **Background export** (`lib/djv/UI/ExportWidget.cpp`): a snapshot is taken at the click, rendered on ticks, and written on a thread. Progress shows in the status bar (`App/StatusBar.cpp` `ExportBar`).
- **Cut markers** (`lib/djv/App/AppCuts.cpp`): the player's cache thread takes a signature of each frame (tlRender `Timeline/FrameSignature.cpp`); a 250 ms timer collects them and compares neighbours. Thresholds are at the top of `AppCuts.cpp`; the log says which frames were marked.
- **Interface size drag** (`App::_scaleDragEvent` in `lib/djv/App/App.cpp`): an SDL event filter sees Ctrl + middle before ftk does; a click without a drag is handed back.
- **Shortcuts:** only those changed from their defaults are saved. Check a new default key against every `_addShortcut` call, written `ftk::Key::X` alone or in a `KeyShortcut`.
- **Wipe overlay:** `lib/djv/UI/Viewport.cpp` (`_wipeGeometry`, `_wipeHit`, `_wipeDragMove`).
- **ftk gotchas:**
  - `TriMesh` indices are 1-based.
  - `drawColorMesh` multiplies vertex colors by its color.
  - `MouseClickEvent` has no click count; double clicks are timed by hand (500 ms).
  - Live modifiers come from `SDL_GetModState()`.
