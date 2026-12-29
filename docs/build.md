# Building Harepath

Use the [Blood 0.0.22 release](https://github.com/anomalyco/blood/releases/tag/v0.0.22), Git and Python 3.10 or later. The source manifest pins the compiler and `package.lock` pins the eight package dependencies. The first source build needs access to GitHub or an existing Blood package cache with verified receipts. The release executable does not need Blood, Git or Python installed.

## Windows x64

Install Visual Studio Build Tools with C++ desktop tools and a Windows SDK. Add Blood, Clang and lld-link to PATH. The local probes used Clang 21.1.8 and the 10.0.26100 Windows SDK. The Windows 0.2.0 candidate used Clang 20.1.8 on GitHub Actions. The [Blood Windows guide](https://github.com/anomalyco/blood/blob/v0.0.22/docs/windows-bootstrap.md) describes the native toolchain. A local `.local/bin/blood.exe` and `.local/llvm/bin` take precedence when present.

From the project directory in PowerShell, run each script in its own process. The test script creates only temporary fixture files, including a recycle and restore check on a fixed drive.

```powershell
powershell.exe -NoProfile -File scripts/test.ps1 -Release
powershell.exe -NoProfile -File scripts/build.ps1
.\dist\Harepath.exe .\src
```

The build produces `out/Harepath-console.exe` for diagnostics and `dist/Harepath.exe` for everyday use. The Windows packaging step keeps Blood’s long path and per-monitor DPI manifest, adds icon and version resources, and switches the output to the windowed subsystem. The final executable is smoke tested before the build script returns.

The Windows release script runs `scripts/direct3d.py` in a temporary workspace. It checks the package lock and the exact Blood 0.0.22 D3D12 source before adding Harepath’s upload ring, opaque fill path and startup behavior. It never writes to the downloaded packages. A development build can run against the original renderer.

On a local Windows session with AC power, at least 12 logical processors available and a window up to 1.5 megapixels, DirectComposition can draw the first frames with WARP while the hardware device initializes. This trades more CPU work and slower individual early frames for an earlier usable window. Set `HAREPATH_DIRECT_GPU=1` to wait for the GPU at launch. Use `--software` to stay on the software adapter.

Use `blood build --dev -o out/dev.exe` for a faster iteration when Blood and Clang are already in your environment. Use `blood test --guard` for the extra runtime checks. `blood lint harepath` limits lint to this application.

`powershell.exe -NoProfile -File scripts/test.ps1 -Sanitize` runs the Blood tests and native probes with AddressSanitizer. Install the matching Clang compiler-rt and lld binaries as part of the toolchain. The test script puts the runtime DLL next to the temporary runners because Blood isolates the PATH for pure tests. The shipping executable does not depend on that DLL.

For an optional UndefinedBehaviorSanitizer run with LLVM 21.1.8 on Windows, the MSVC tools can supply a conflicting runtime. In a separate PowerShell session with Blood and Clang on PATH, select the matching Clang library explicitly. This example needs a toolchain path without spaces. The compiler overrides apply only to that session.

```powershell
$resource = & clang -print-resource-dir
$runtime = (Resolve-Path (Join-Path $resource 'lib/windows/clang_rt.ubsan_standalone-x86_64.lib')).Path.Replace([char]92,[char]47)
$env:CCC_OVERRIDE_OPTIONS = "#+-D_DLL +-Wl,/nodefaultlib:clang_rt.ubsan_standalone-x86_64.lib +-Wl,$runtime +-ldbghelp"
$env:BLOOD_NO_VERDICT_CACHE = '1'
blood --frozen test --ubsan --timeout 120
```

### Optional Windows Media build

The default build uses Windows media services. This separate experiment targets folders with many H.264 video clips. It adds a dynamically loaded adapter and replaceable, network-disabled FFmpeg libraries. To build it, use Git for Windows, the Windows SDK, Clang with the NVPTX target and Python. The first step downloads checksum-pinned sources and tools into `out/video-codec`. It can take several minutes.

```powershell
python scripts/video_pack.py --prepare
powershell.exe -NoProfile -File scripts/build.ps1 -VideoPrefix out/video-codec/ffmpeg-install -Output out/Media/Harepath.exe
python tests/video_tiles.py out/Media/Harepath.exe
```

Keep `HarepathVideo` with its notices, source archives and build scripts next to the executable. The adapter can use two extra hardware decoders after a burst of compatible HD clips. CPU work continues while the driver starts. The GPU path is optional and ships without a driver or CUDA toolkit. Set `HAREPATH_VIDEO_CPU=1` to keep video decoding on the CPU. Standard Windows decoding remains available when the adapter is missing or cannot supply a frame.

Harepath’s code and the adapter are MIT licensed. This build of FFmpeg reports LGPL 2.1 or later. See the included notices, [FFmpeg licensing information](https://ffmpeg.org/legal.html) and `HarepathVideo/README.txt` before redistributing this package. The ordinary Windows archive and CI installer do not include it.

### Win+E

The Windows app checks the single-argument shortcut commands before it starts the file manager or allocates a rendering surface. The per-user Run value `HarepathWinE` points to the exact quoted path of this copy with `--win-e-listen`. The process uses [RegisterHotKey](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerhotkey) when available. Windows reserves Win combinations, so a dedicated [low-level keyboard callback](https://learn.microsoft.com/en-us/windows/win32/winmsg/lowlevelkeyboardproc) can filter the exact chord. It checks modifiers only for E, posts one launch request per press and never stores or transmits key events. A nonprinting key pair prevents a bare Win release from opening Start, following the [PowerToys design notes](https://github.com/microsoft/PowerToys/blob/main/doc/devdocs/modules/keyboardmanager/keyboardmanager.md).

Use `--enable-win-e` to opt in and `--disable-win-e` to restore Explorer. `--win-e-status` exits with 0 for running and registered, 1 for off, 2 for a conflict, 3 for a stopped listener with an existing sign-in entry and 4 for a running listener without that entry. From PowerShell use `(Start-Process .\Harepath.exe -ArgumentList '--win-e-status' -WindowStyle Hidden -Wait -PassThru).ExitCode`.

`python tests/desktop.py` opens one hidden Win32 window. It sends a series of client resizes and caption transitions through the application event loop, checks model and scene dimensions against the real client area, and tests pixels for all three buttons at four zoom levels. The keyboard adapter test uses synthetic inputs and substitutes an in-memory startup value. The Windows and Linux terminal tests launch a test child process and verify its actual working directory with Unicode and punctuation in the path. Only a fresh hosted CI runner exercises the MSI install, upgrade and removal sequence.

## Linux

Build with Blood 0.0.22, Clang 20 or newer, lld, Vulkan and development headers for the [Blood native renderer](https://github.com/anomalyco/blood/tree/v0.0.22/pkg/ui). For Debian-based systems the desktop packages include `libwayland-dev libxcb1-dev libxcb-randr0-dev libxkbcommon-dev libfreetype-dev libharfbuzz-dev libfontconfig1-dev libvulkan1 xkb-data xdg-utils`. Install the appropriate Vulkan driver. For a software-only environment, Mesa’s Vulkan drivers include lavapipe. A working system font and Fontconfig configuration are required.

To enable optional in-process video previews on Linux, also install development headers for FFmpeg 6.1 or later before building. Ubuntu 24.04 provides `libavcodec-dev libavformat-dev libavutil-dev libswscale-dev`. A build without these headers retains the Blood image decoder. The adapters look for the matching library major versions at runtime. No FFmpeg executable is launched by the explorer.

Install `patchelf` if you want to bundle the rendering library. Unpack a matching [wgpu-native v29.0.1.1 release](https://github.com/gfx-rs/wgpu-native/releases/tag/v29.0.1.1) outside the source tree. Point `WGPU_PREFIX` to the directory containing `include/webgpu` and `lib/libwgpu_native.so`. The build copies the shared library into `dist/lib` and sets a relative runtime search path with `patchelf`. If wgpu-native is already installed in `/usr/local`, omitting `WGPU_PREFIX` uses that installation directly.

```sh
WGPU_PREFIX="$HOME/.local/wgpu-native" HAREPATH_TEST=1 sh scripts/build.sh
./dist/harepath "$HOME/Downloads"
```

Use `scripts/build.sh` for this compiler version. Blood’s Linux UI code emits ELF library metadata with inline assembly. Blood 0.0.22 rejects this in externally fetched C sources. `scripts/linux.py` assembles the eight verified packages as local members in a temporary Blood workspace under `out`. Harepath retains its `allow_ffi` grant. The helper checks the release lockfile digest before treating these packages as local. It excludes upstream test suites and adapts the temporary manifests. For `WGPU_PREFIX` tests, it assigns an absolute library name to a private copy of the graphics library because Blood isolates the environment for pure tests. The finished bundle uses a relative search path and an unchanged copy of the original shared library. The real package cache and lockfile stay untouched. Revisit this workaround when updating Blood.

A source build runs the native display-independent smoke checks. On X11 or Wayland, the release can also be exercised with `./dist/harepath ./src --frames 2` to close after two successful desktop presentations. The native Linux I/O test in `tests/linux_files.c` is intended for a disposable environment. Its special volume and display options are only for an isolated VM.

## Apple silicon macOS

Use macOS 15+ with Xcode Command Line Tools 16.3 or newer. Run `HAREPATH_TEST=1 sh scripts/build.sh` to build and ad-hoc sign `dist/Harepath.app` locally. The script builds the icon using AppKit and `iconutil`, then verifies the packaged build in CI on Apple silicon. The app is ad-hoc signed. Developer ID signing, notarization and manual Finder testing remain outstanding.

## Brand assets

`assets/brand/bend.svg` is the standalone mark. The small-size drawing in `header.svg` also lives in `src/bend.blood`, where the header rasterizes it once at the current pixel size and theme. The desktop packages use `Harepath.ico` for Windows, `Harepath.icns` for macOS and `app.svg` for Linux.

For the Windows MSI, keep the existing UpgradeCode. New component IDs use Harepath’s installation paths. An upgrade invokes `--upgrade-from-msi` after installation to import a previous profile and resume any owned Win+E registration. On a clean hosted runner, `tests/upgrade_win.py` checks both published Vena 0.6.x installers against pinned SHA-256 values before exercising upgrades with Win+E on and off.

## Project map

The native window loop and frame tests take design cues from Anomaly’s [Crypt client](https://github.com/anomalyco/crypt/blob/e9cec3b9b033ab17ec856e20486af1d9de0af93d/client/host.blood) and [bterm](https://github.com/anomalyco/blood/blob/v0.0.22/apps/bterm/main.blood). Harepath draws its own toolbar, icons, tabs, file list, panes and prompts directly in Blood. The source archive includes the earlier research and HTML sketch for design history.

| Files | Responsibility |
| --- | --- |
| `src/main.blood`, `pipeline.blood`, `work.blood`, `search.blood` | Native event loop, cancellation, bounded worker queues and directory reads |
| `src/model.blood`, `files.blood`, `order.blood`, `name_order.blood`, `watch.blood`, `completion.blood` | Panes, history, marks, paths, sorting and path completion |
| `src/folders.blood`, `location.blood`, `trail.blood` | Fuzzy folder switcher, path recovery and breadcrumb layout |
| `src/selection.blood`, `workspace.blood` | Saved marks, session restore and persistence |
| `src/view.blood`, `labels.blood`, `ink.blood`, `layout.blood`, `prompt.blood`, `window_bar.blood` | Blood UI, theme, geometry, vector glyphs, tab strip and dialogs |
| `src/splits.blood`, `recovery.blood`, `pane_layout.blood`, `pane_menu.blood`, `divider.blood`, `marquee.blood` | Pane tree, reopening panes and tabs, layout, focus, dividers and rectangle selection |
| `src/live.blood`, `shortcut.blood`, `native/shortcut_win.c` | Live resize callback and opt-in Win+E tray process |
| `src/display.blood`, `columns.blood`, `options.blood`, `settings.blood` | Per-folder views and sorting, Details columns, zoom and saved preferences |
| `src/find.blood`, `jump.blood` | In-place matching, next and previous navigation and type-to-select |
| `src/commands.blood`, `keys.blood`, `pointer.blood`, `menu.blood`, `context.blood` | Shared actions for keyboard, mouse, command and context menus |
| `src/inspect.blood`, `preview.blood`, `raster.blood`, `camera.blood`, `raw.blood` | Bounded reads, camera previews, scaled decoding, orientation and drawing |
| `native/jpeg_tile.c`, `src/saved_tiles.blood`, `native/tile_store.c` | Reduced JPEG decoder and bounded thumbnail cache |
| `native/upload_win.h`, `opaque_win.h`, `launch_win.h` | D3D12 texture transfers, solid fills and device handover |
| `src/thumbnails.blood`, `row_pack.blood`, `app_icons.blood`, `preload.blood`, `media_timing.blood` | Visible tiles, worker admission, cancellation, cache, GPU strips and benchmarks |
| `native/frame_win.h`, `native/desktop_win.c` | Window frame, shell context menus, clipboard, drops and mouse events on Windows |
| `native/media_win.c`, `video_win.c`, `video_linux.c`, `mac.m` | Optional photo and video decoders for each platform |
| `src/changes.blood`, `copy_batch.blood`, `operations.blood` | Exclusive file operations, progress, cancellation and session undo |
| `src/collisions.blood`, `ledger.blood`, `operation_panel.blood` | Preflight checks, per-item results, conflict choices and history |
| `src/platform.blood`, `native/` | Counted UTF-8 ABI and OS-specific filesystem, clipboard, drag, watch, terminal and trash calls |
| `src/*_tests.blood`, `tests/` | Application tests, desktop adapters, repeatable workloads and screenshot capture |

The [demo notes](demos.md) cover the scripted walkthroughs, source photographs and video encoder. The [validation notes](validation.md) cover release checks.

Use `--fixed-viewport` with `--bench-library` to request an offscreen surface at the exact logical width and height regardless of monitor limits. CI checks the standard 48-tile layout and, on Windows, also checks the window size assigned by the desktop.

Run `python tests/navigation.py` to replay path selection, drag edits, error recovery, folder switching, marked items, restart scenarios and dense thumbnail scrolling. The driver uses its own temporary folders and settings. Add `--frames out/gallery` for four sample screenshots. For Windows software rendering set `$env:BLOOD_UI_FORCE_WARP='1'` before the run. On Windows, use `python tests/desktop.py` to check native resizing, hover transitions and Windows shortcuts through the real window message loop.

For the 0.6.0 data and commands to time the current build, see [gallery performance](preview.md). For earlier trials and diagnostic builds see [validation](validation.md#repeat-the-checks). For the earlier paired measurements, generated fixtures and pixel checks see the [performance report](performance.md). The [0.1.1 media report](media.md) describes the earlier codec work.

## Packaging

`python scripts/archive.py --windows dist/Harepath.exe` produces the Windows and source archives with SHA-256 checksums. To also create a Linux archive, pass `--linux path/to/harepath path/to/libwgpu_native.so` in the same invocation. The Linux executable needs an `$ORIGIN/lib` runtime search path if the library is bundled.

## GitHub releases

[Build and release](https://github.com/Mohatje/harepath/actions/workflows/build.yml) runs for pushes to `main`, pull requests, manual runs and version tags. Each native job downloads the matching Blood archive, verifies its SHA-256, builds locked dependencies, runs the test suite, launches the built app and tests the distribution package. The job summary includes a small timing and coverage check. Each job tests rendered pixels and saves 30 app frames and four navigation probe frames in a separate Actions artifact for three days. Linux and macOS also check H.264 frames. On Windows with Media Foundation and `imageio-ffmpeg`, use `python tests/media_render.py dist/Harepath.exe --videos --full --formats` to exercise local video, TIFF and AVIF support. Hardware, software graphics and hosted-runner load vary. Compare release candidates on the same machine before making performance claims.

- Windows Server 2025 builds an x64 ZIP and a per-user MSI with the WiX tools on the runner. The MSI installs to `%LOCALAPPDATA%\Harepath`, adds a Start menu shortcut and registers an uninstall entry. Keep the product upgrade code stable between releases. CI reads back the packaged icon, installs a test MSI with an older version number and upgrades it. It checks the old registration and a retired file are gone, checks the installed executable and the Start menu target, then starts the app and removes the MSI. Preferences and the saved workspace must survive both upgrade and removal. A Win+E opt-in must survive an upgrade and disappear on uninstall.
- Ubuntu 24.04 x64 tests on Vulkan, starts an X11 window under Xvfb, builds a tarball and a Debian package, verifies the desktop entry, then installs, launches and removes the package on the hosted runner. The Debian package installs to `/opt/harepath` with a `/usr/bin/harepath` symlink.
- Apple silicon macOS 15 runs the native tests, builds the app bundle, and checks its ad-hoc signature, icon and executable after unzipping.
- macOS 15 and 26 also run `python tests/macos_window.py` in a graphical session. A disposable build uses ScreenCaptureKit to capture only its own AppKit window. The tests compare the native button frames with the rendered header, resize the window, change zoom, toggle Places and exercise the menu bar and a zoomed folder menu. They check Move, Undo and Paste with temporary files and a private pasteboard. They ask Launch Services to resolve the Full Disk Access link without opening Settings. The release executable excludes the capture code. The `mac-window` and `mac-window-26` artifacts contain the native frames.

Only a push of a matching `vMAJOR.MINOR.PATCH` tag can publish. To cut a release, update `VERSION`, both version fields in `scripts/Info.plist` and the heading and notes in `RELEASE.md`. Increment the macOS bundle build number. Check the download links in the README and the offline introduction in `scripts/welcome.md`. A matching `benchmarks/MAJOR.MINOR.PATCH.zip` is optional and is published separately from all app downloads. For the paired report, the Linux job recomputes the statistics and the interactive HTML from the archived trials before publishing. See [the reproduction instructions](performance.md#reproduce-the-comparison). Run `python scripts/package_release.py check`, commit, push and confirm all three native builds and the additional AppKit job. From the tested commit, use the following commands with the new version.

```sh
git tag -a vMAJOR.MINOR.PATCH -m "Harepath MAJOR.MINOR.PATCH"
git push origin vMAJOR.MINOR.PATCH
```

The tag rebuilds each target. Only the final publish job has write access. It checks the complete artifact list and ZIP integrity, calculates and verifies `SHA256SUMS.txt`, and publishes the files on [GitHub Releases](https://github.com/Mohatje/harepath/releases). No upload credentials are stored in the repository. The checksums help detect damaged downloads. They do not authenticate a publisher independently of GitHub.
