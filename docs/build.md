# Building Vena

Use the [Blood 0.0.22 release](https://github.com/anomalyco/blood/releases/tag/v0.0.22), Git and Python 3.10 or later. The source manifest pins the compiler and `package.lock` pins the eight package dependencies. The first source build needs access to GitHub or an existing Blood package cache with verified receipts. The release executable does not need Blood, Git or Python installed.

## Windows x64

Install Visual Studio Build Tools with C++ desktop tools and a Windows SDK. Add Blood, Clang and lld-link to PATH. Clang 21.1.8 and the 10.0.26100 Windows SDK were used for this build. The [Blood Windows guide](https://github.com/anomalyco/blood/blob/v0.0.22/docs/windows-bootstrap.md) describes the native toolchain. A local `.local/bin/blood.exe` and `.local/llvm/bin` take precedence when present.

From the project directory in PowerShell, run each script in its own process. The test script creates only temporary fixture files, including a recycle and restore check on a fixed drive.

```powershell
powershell.exe -NoProfile -File scripts/test.ps1 -Release
powershell.exe -NoProfile -File scripts/build.ps1
.\dist\Vena.exe .\src
```

The build produces `out/Vena-console.exe` for diagnostics and `dist/Vena.exe` for everyday use. The Windows packaging step keeps Blood’s long path and per-monitor DPI manifest, adds icon and version resources, and switches the output to the windowed subsystem. The final executable is smoke tested before the build script returns.

Use `blood build --dev -o out/dev.exe` for a faster iteration when Blood and Clang are already in your environment. Use `blood test --guard` for the extra runtime checks. `blood lint vena` limits lint to this application.

`powershell.exe -NoProfile -File scripts/test.ps1 -Sanitize` runs the Blood tests and native probes with AddressSanitizer. Install the matching Clang compiler-rt and lld binaries as part of the toolchain. The test script puts the runtime DLL next to the temporary runners because Blood isolates the PATH for pure tests. The shipping executable does not depend on that DLL.

For an optional UndefinedBehaviorSanitizer run with LLVM 21.1.8 on Windows, the MSVC tools can supply a conflicting runtime. In a separate PowerShell session with Blood and Clang on PATH, select the matching Clang library explicitly. This example needs a toolchain path without spaces. The compiler overrides apply only to that session.

```powershell
$resource = & clang -print-resource-dir
$runtime = (Resolve-Path (Join-Path $resource 'lib/windows/clang_rt.ubsan_standalone-x86_64.lib')).Path.Replace([char]92,[char]47)
$env:CCC_OVERRIDE_OPTIONS = "#+-D_DLL +-Wl,/nodefaultlib:clang_rt.ubsan_standalone-x86_64.lib +-Wl,$runtime +-ldbghelp"
$env:BLOOD_NO_VERDICT_CACHE = '1'
blood --frozen test --ubsan --timeout 120
```

## Linux

Build with Blood 0.0.22, Clang 20 or newer, lld, Vulkan and development headers for the [Blood native renderer](https://github.com/anomalyco/blood/tree/v0.0.22/pkg/ui). For Debian-based systems the desktop packages include `libwayland-dev libxcb1-dev libxcb-randr0-dev libxkbcommon-dev libfreetype-dev libharfbuzz-dev libfontconfig1-dev libvulkan1 xkb-data xdg-utils`. Install the appropriate Vulkan driver. For a software-only environment, Mesa’s Vulkan drivers include lavapipe. A working system font and Fontconfig configuration are required.

To enable optional in-process video previews on Linux, also install development headers for FFmpeg 6.1 or later before building. Ubuntu 24.04 provides `libavcodec-dev libavformat-dev libavutil-dev libswscale-dev`. A build without these headers retains the Blood image decoder. The adapters look for the matching library major versions at runtime. No FFmpeg executable is launched by the explorer.

Install `patchelf` if you want to bundle the rendering library. Unpack a matching [wgpu-native v29.0.1.1 release](https://github.com/gfx-rs/wgpu-native/releases/tag/v29.0.1.1) outside the source tree. Point `WGPU_PREFIX` to the directory containing `include/webgpu` and `lib/libwgpu_native.so`. The build copies the shared library into `dist/lib` and sets a relative runtime search path with `patchelf`. If wgpu-native is already installed in `/usr/local`, omitting `WGPU_PREFIX` uses that installation directly.

```sh
WGPU_PREFIX="$HOME/.local/wgpu-native" VENA_TEST=1 sh scripts/build.sh
./dist/vena "$HOME/Downloads"
```

Use `scripts/build.sh` for this compiler version. Blood’s Linux UI code emits ELF library metadata with inline assembly. Blood 0.0.22 rejects this in externally fetched C sources. `scripts/linux.py` assembles the eight verified packages as local members in a temporary Blood workspace under `out`. Vena retains its `allow_ffi` grant. The helper checks the release lockfile digest before treating these packages as local. It excludes upstream test suites and adapts the temporary manifests. For `WGPU_PREFIX` tests, it assigns an absolute library name to a private copy of the graphics library because Blood isolates the environment for pure tests. The finished bundle uses a relative search path and an unchanged copy of the original shared library. The real package cache and lockfile stay untouched. Revisit this workaround when updating Blood.

A source build runs the native display-independent smoke checks. On X11 or Wayland, the release can also be exercised with `./dist/vena ./src --frames 2` to close after two successful desktop presentations. The native Linux I/O test in `tests/linux_files.c` is intended for a disposable environment. Its special volume and display options are only for an isolated VM.

## Apple silicon macOS

Use macOS 15+ with Xcode Command Line Tools 16.3 or newer. Run `VENA_TEST=1 sh scripts/build.sh` to build and ad-hoc sign `dist/Vena.app` locally. The macOS instructions and native integration await testing on macOS. No signed or notarized distribution is supplied.

## Project map

| Files | Responsibility |
| --- | --- |
| `src/main.blood`, `pipeline.blood`, `work.blood` | Native event loop, cancellation, bounded worker queues and directory reads |
| `src/model.blood`, `files.blood`, `completion.blood` | Panes, history, marks, paths, sorting and path completion |
| `src/view.blood`, `ink.blood`, `layout.blood`, `prompt.blood` | Dense Blood UI, theme, geometry, vector glyphs and dialogs |
| `src/commands.blood`, `keys.blood`, `pointer.blood`, `menu.blood` | Shared actions for keyboard, mouse, command and context menus |
| `src/inspect.blood`, `preview.blood`, `raster.blood` | Bounded preview reads, scaled decoding, orientation and drawing |
| `src/thumbnails.blood`, `media_timing.blood` | Visible tiles, worker admission, cancellation, cache, GPU strips and benchmarks |
| `native/media_win.c`, `video_win.c`, `video_linux.c`, `mac.m` | Optional photo and video decoders for each platform |
| `src/changes.blood`, `operations.blood` | Exclusive file operations, progress, cancellation and session undo |
| `src/platform.blood`, `native/` | Counted UTF-8 ABI and OS-specific filesystem, clipboard, drag, watch and trash calls |
| `src/*_tests.blood`, `tests/` | Application tests, desktop adapters, repeatable workloads and screenshot capture |

The original design notes in `DESIGN.md` describe the research. The HTML concept is an early sketch and is never loaded by Vena.

For the media workloads, benchmark commands and pixel tests, see the [thumbnail report](media.md).

## Packaging

`python scripts/archive.py --windows dist/Vena.exe` produces the Windows and source archives with SHA-256 checksums. To also create a Linux archive, pass `--linux path/to/vena path/to/libwgpu_native.so` in the same invocation. The Linux executable needs an `$ORIGIN/lib` runtime search path if the library is bundled.
