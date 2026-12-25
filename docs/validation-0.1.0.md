# Vena 0.1.0 trial notes

> These results describe Vena 0.1.0. See the [0.2.0 report](performance.md) for updated measurements, current codec limits and packaging tests.

Tested on 24–25 December 2026. Use disposable files for your first transfers. Keep backups for anything important. Vena is an early desktop application built on a pre-alpha compiler.

## Platform coverage

**Windows x64** · The pinned Blood 0.0.22 compiler and Clang 21.1.8 produced a standalone 3,723,264-byte windowed executable. Rebuilding with empty package and object caches gave the same SHA-256 digest and left the lockfile unchanged. Extracting and rebuilding the source ZIP reproduced the executable byte for byte. The extracted Windows binary also rendered successfully with only the Windows system directories on its PATH. PE resource checks covered the icon, version, long-path manifest, per-monitor DPI setting and checksum. The binary is unsigned.

- All 26 application tests passed in Windows release, guarded, AddressSanitizer and UndefinedBehaviorSanitizer builds. There were no application lint findings. Five native Windows probes used strict Clang warnings and separately ran under AddressSanitizer.
- A hidden Win32 window registered the shell drop target, received posted events, rendered the application and accepted menu clicks. Additional tests drove Blood’s field editing, rapid keyboard input, path completion, multi-selection, sorting, history, stale replies, split panes, file jobs, watch notifications, recursive search, visibility and preference round trips.
- The clean build and the release smoke test ran five layouts with worker counts of 1, 2, 3, 4 and 8. The Windows renders covered light and dark appearances, grid, details, tabs, split panes, commands, context menu, selection, filter, address, rename, previews and the 590 × 360 minimum size. The compact details view fits 32 complete rows per pane at 1200 × 750 logical pixels.
- In a separate Windows checkout I changed only Blood’s offscreen backing scale to `Retina2x`. All 26 tests passed again. I checked six 2× renders covering text, split panes, filter, commands, rename and the minimum window. A pixel check on the row numbers found a 20-point median row pitch at both scales. It counted 12 rows at 590 × 360, 32 per pane at 1200 × 750 including both sides of the split and 39 at 1440 × 900. This does not exercise a live monitor transition.
- A separate 67-second release test completed 6,400 cycles in one hidden Windows window with 1,024 in-memory entries. Each cycle exercised marking, filtering, cancelling a rename, split panes, grid mode, new tabs and commands, followed by a GPU readback. Over 301 samples after the first three seconds, resident memory stayed between 129.09 and 129.15 MiB and the handle count ranged from 426 to 429. This measures a repeated interaction pattern with synthetic data. A longer desktop session can behave differently.
- A shutdown test queued 96 files and requested a close while the transfer was pending. Both the serial fallback and the pooled workers finished every copy. The test read back all originals and destinations after shutdown and checked every undo record.
- A private clipboard fixture modeled an intervening copy during a move, a busy clipboard and a rejected cut flag. The shell tests round-tripped Unicode file lists in the Windows clipboard format, bound real shell items to a data object, exercised copy and Shift-move through the drop target, and queried the native menu. A private windowless executable with spaces and Unicode in its name launched through the system shell. No external menu command was invoked.
- Tests used disposable files and folders. They covered long paths beyond 260 characters, locks, duplicate names, case-only renames, nested destinations, edits while a dialog was open, safe failures during undo, a 16 MiB transfer interrupted after 1 MiB, and recovery through the real Recycle Bin. Restore refused a collision and then returned the same file identity after the name was free.

**Windows checks still open** · Computer Use could not attach to the live desktop. Windows denied the creation of a separate clipboard station. The tests left the user’s system clipboard alone. An actual paste into another application, drag into T3 Code, third-party shell commands, a document’s default handler, screen-reader use, moving between monitors and disconnected network shares remain manual checks.

**Linux x64** · The 3,011,193-byte executable was built from source inside an isolated Ubuntu 24.04 guest with Blood 0.0.22, Clang and lld 20.1.2 using the Linux build instructions. It loads the included wgpu-native v29.0.1.1 from the sibling `lib` directory. The target is x86-64-v3 with glibc 2.38 or newer and the desktop libraries in the [build guide](build.md).

A second disposable QEMU guest with Linux 6.8, a Haswell CPU model and no host drives or network ran the binary. The SHA-256 digests of the executable and library matched the original build. Tests included a Vulkan software-rendered frame, two windowed X11 presentations on Xvfb, two native Wayland presentations on a nested Cage compositor with XWayland absent, file clipboard exchange with xclip and wl-clipboard, local clipboard fallback, inotify, file create/copy/rename, symlinks, no-replace collisions, trash and restore, cancellation, a full tmpfs, and a cross-filesystem failure with the source preserved. The distributed binary has not been tested on physical Linux hardware. Use the toolbar or Shift+F10 for actions. Dragging between panes is supported. External drag and drop and secondary-button menus are unavailable on the Linux host in this build.

In a separate Linux build with `VENA_TEST=1`, Blood reported 26 passing tests. Platform-specific tests with guards may return early. Both native builds passed the five-layout smoke test after the temporary workspace was removed. An independent cross-build compared the system and bundled library settings from an extracted source archive. All 124 LLVM IR files matched across both settings and the reference cross-build.

**Apple silicon macOS** · Blood emitted 124 release LLVM IR shards for aarch64-apple-darwin. Clang compiled all 124 into arm64 Mach-O object files. I checked the object headers and matched all 35 `vena_*` symbol names to the platform source. This does not verify the native ABI or link an app. The C and Objective-C adapters require Apple headers, which are absent from this Windows machine. Building, signing and testing the app still need a macOS session. Only source is provided for macOS.

## Measured Windows performance

The release was measured on a Ryzen 7 7800X3D, 64 GB RAM and a GeForce RTX 3090. The workloads use real empty files with mixed names and extensions. The measurements below are milliseconds. Lower values are faster. Each workload used one initial run and 30 further launches of the executable. The median and nearest-rank 95th percentile exclude that first run. There was no OS cache flush.

The median system CPU load across the hardware samples was 20.6% and during WARP was 49.2%. The load includes the renderer itself.

| Workload | Hardware median | Hardware p95 | WARP median | WARP p95 | p95 goal |
| --- | ---: | ---: | ---: | ---: | ---: |
| Launch into 1,000 entries | 253.48 | 262.90 | 84.47 | 99.47 | 200 |
| Navigate into 100,000 entries | 12.22 | 14.97 | 42.45 | 47.72 | 100 |
| Finish sorting and rendering 100,000 entries | 69.00 | 81.28 | 105.31 | 120.39 | — |
| Slowest key while entering /test | 5.61 | 6.74 | 20.68 | 32.45 | 30 |
| In-memory filter alone | 1.48 | 2.40 | 1.41 | 1.81 | — |
| Read and sort without rendering | 65.16 | 83.73 | 65.95 | 68.52 | — |

Launch starts in Vena’s argument parser. Initializing the hardware window and renderer accounted for 251.05 ms at p95. For interactive measurements the app skipped saved settings, used a hidden native window at its default size, submitted the display list and synchronously read back the pixels. That includes extra work for readback and excludes the OS process loader, monitor scanout and desktop composition. Actual on-screen latency can differ.

The 100,000-item navigation timer starts in an existing window. The first batch contains 384 usable entries. The benchmark checks the completed natural sort and expects 12,500 matches for “test”. Each filtering trial records the slowest of five routed keystrokes, including the slash that opens the field. The standalone scan, sort and filter timings exclude painting.

In a separate Windows test, the app held a submitted request before its reply, processed Alt+Left, rendered the cached 1,000-row list and then rejected the delayed result. Across 30 warm repetitions the median was 6.53 ms and p95 was 21.37 ms, within the 100 ms goal. The test simulated a blocked worker. It did not use an SMB server.

The first hardware trial took 300.96 ms to show the first rows. In an independent C probe using the same adapter selection, DXGI enumeration and D3D12 device creation alone took 198.08 ms at the median and 206.78 ms at p95. The equivalent WARP timings were 16.36 and 19.16 ms. These are separate runs and cannot be subtracted from the application results.

Under heavy background load a second 30-run measurement produced hardware p95 values of 886.97 ms for launch, 75.35 ms for the first 384 rows, 329.23 ms for the complete 100,000 rows and 41.20 ms for the slowest filter key. One system CPU sample reached 99%. Startup exceeded the 200 ms target in both hardware runs. Filtering also exceeded its target during the heavy run.

In the main run, all 120 hardware scroll frames at each size stayed within 16.7 ms. The slowest frame was 3.16 ms at 1200 × 750 and 3.57 ms at 1840 × 1020. WARP exceeded the threshold for 57 and 120 frames respectively. Under heavy load, hardware exceeded it for 12 and 22 frames. These are render-and-readback measurements. Hardware is the default for smoother interaction. Use `--software` to try WARP for faster startup on this machine.

At rest, the hardware build submitted no frames over six seconds and used 0.00% of one core at the sampling resolution over a four-second interval. On this run its resident working set was 109.7 MiB with 1,000 entries and 117.8 MiB with 100,000. Windows reported 37.0 MiB of dedicated and 40.9 MiB of shared GPU memory. WARP working sets were 66.8 and 76.1 MiB. The process and GPU memory figures overlap and should not be added together.

## Reproduce the checks

See [build instructions](build.md) for the release, sanitizer and native test commands. Run the following from the source directory in PowerShell after building. The performance workloads create 101,000 empty files under `.local/fixtures`. Use a disposable checkout or remove those generated folders after benchmarking.

```powershell
python tests/gallery.py dist/Vena.exe
python tests/fixtures.py --large
python tests/perf.py dist/Vena.exe --trials 30 --csv out/hardware.csv
python tests/interaction.py dist/Vena.exe
blood test -k 'while a worker reply' --release --show-output
```

The optional Windows density check uses Pillow to measure the row numbers in real renders. Run `python tests/density.py dist/Vena.exe`. For a 2× check, in a disposable source copy change `.Scale1x` to `.Retina2x` in `src/main.blood`, `src/window_tests.blood` and `src/journey_tests.blood`. Run `blood pkg fetch`, `blood check`, `blood --frozen test --release --timeout 120`, `blood --frozen build --release -o vena-2x.exe` and `python tests/density.py vena-2x.exe --scale 2`. The standard packaging smoke test expects a 1× build.

To rerun the optional 6,400-cycle Windows session, work in a disposable copy of the source tree. Copy `tests/session.blood` to `src/exercise_tests.blood`. Run `blood test -k "long desktop session" --release --timeout 300 --show-output`. Each cycle reads the rendered pixels once. The Windows shutdown check now runs in the ordinary suite. It closes a hidden window with a 96-file transfer pending, joins the workers and verifies the contents of both folders.

To isolate graphics startup, compile `tests/device_win.c` with `clang -std=c23 -O2 tests/device_win.c -ld3d12 -ldxgi -luuid -o out/device.exe`. Run `out/device.exe` for hardware or `out/device.exe warp` for software. Each process emits the adapter vendor ID, enumeration time, device creation time and total time in milliseconds.

The Python package `psutil` is used for idle CPU and process memory observations and for logging system CPU load. Windows GPU process counters are optional. To repeat the software-rendering timings, set `BLOOD_UI_FORCE_WARP=1` for the benchmark process only.

## Short daily-use check

1. Open a disposable folder. Create a file with **a** and a subfolder with **Shift+A**. Rename the file with **F2** and confirm that the extension stays put.
2. Split with **F4**, enter the subfolder on the right, and press **Tab** to return to the left pane. Select the file. **Shift+F5** copies to the other pane. Repeat to see a numbered sibling instead of an overwrite.
3. Select a disposable copy. Try **Delete**, **Esc**, then **Delete**, **Enter**, **Ctrl+Z**. Verify that the copy returns. Undo history is local to this session.
4. Use **Ctrl+Shift+C** on a file and paste the path into a draft in your editor. Try dragging a copy there as well. If a folder changes outside Vena, check for a refresh or press **F5**.
5. For a useful bug report, note the OS, view, keys, file count and status message. Avoid including private paths or file contents.
