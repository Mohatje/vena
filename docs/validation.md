# Testing 0.5.0

The Windows results below are from Vena 0.5.0, before the rename to Harepath.

Harepath is an early desktop application. Use a disposable folder for your first transfers and keep backups. See the [file safety notes](guide.md#file-safety) for the limits of cancellation, moves and undo.

## What we exercised

The Windows candidate passed 139 Blood tests in development, release, guarded, AddressSanitizer and UndefinedBehaviorSanitizer builds. The Windows suite also runs 12 native probes. The separate desktop test resizes a live window 100 times, moves the pointer through 30 caption transitions and checks the result at four zoom levels. The same hidden window receives Windows key messages for Alt+D, Ctrl+L, Ctrl+E, invert, select by extension, save, restore and selecting all find matches. The [CI runs](https://github.com/Mohatje/harepath/actions/workflows/build.yml) record the checks on Windows, Ubuntu and Apple silicon macOS. See [the build guide](build.md) for what each runner tests.

- **Browsing** · Reload old settings, use independent sort orders in different folders, change views, navigate back, check a failed read and return from a recursive search. Check that long names show their endings and that opening a shortened result uses the complete path.
- **Path selection** · Reproduce `C:\Games` with the last component selected. Compare the first frame with independently measured glyph positions at 80%, 100%, 125% and 160%. Replay a drag over letters of different widths, Shift-click in a scrolled field, correct an invalid path, cancel a late reply and complete a path rooted at an environment variable.
- **Folder switching and marks** · Disambiguate two folders with identical names by typing a parent name. Focus another tab, open a new tab or navigate here. Find matching names, mark all hits, leave the folder and restore by metadata. Test hidden, filtered, replaced and missing items.
- **Workspace restore** · Start separate processes for saving, explicit path launch, normal launch, a missing folder and clearing the layout. Check nesting, exact split proportions, active pane, zoom and saving after a drive goes away. Test competing writers and damaged state.
- **Thumbnail identity** · Compare 7,616 individual tile positions across four window sizes with expected colors while scrolling, reversing direction, jumping, reversing the sort and reloading. The 149-frame navigation replay runs in CI on all three platforms. The Windows runner uses WARP. We also ran it locally on both D3D12 hardware and WARP.
- **Tabs and panes** · Reopen individual splits and multi-pane tabs, restore nested layouts, filter duplicate names by parent and preserve the focused tab when the strip overflows.
- **Files** · Make real copies with a mixture of conflicts, errors and skipped paths. Cancel at the decision screen before any write, reopen reports, check the results on disk, then exercise undo after replacing a destination. Separate file-operation probes check a directory tree, 96 individual files, a 32 MiB file and 1,000 occupied destination names.
- **Terminal** · A test child checks its working directory with spaces, Unicode and punctuation in the path. A separate local check launched both Windows Terminal and Windows PowerShell with a directory-reporting process. Each started in the requested folder. A user’s terminal profile can still change its own directory.

The [walkthroughs](demos.md) use the actual renderer with controlled input and file fixtures. Automated capture and installation tests do not cover every desktop environment, shell extension, network drive, filesystem or accessibility setup.

## Large folders and media

These are **Windows** measurements on a Ryzen 7 7800X3D, GeForce RTX 3090 and Windows 11 Pro. We alternated the published 0.4.0 executable with a local optimized build of 0.5.0 on the same fixtures. The model and instrumented probes are separate builds, as noted below. Each cell shows the median for that version. A dash means the command was new in 0.5.0.

Each process starts fresh. The system disk cache stays warm and other applications share the machine. GPU load varied substantially, including periods near saturation. Timings that wait for rendering are particularly sensitive to that load. They measure work completed in a test window or offscreen surface. They do not measure display latency.

### Opening and scrolling

| Folder navigation | 0.4.0 | 0.5.0 | Runs |
| --- | ---: | ---: | ---: |
| First rows of a 100,000-file folder in a running window | 13.3 ms | 11.5 ms | 9 |
| All 100,000 files in order in that window | 34.8 ms | 35.6 ms | 9 |
| Filter 100,000 names to 12,500 matches, without drawing | 0.71 ms | 0.60 ms | 9 |
| Start Harepath and show all 100,000 in order | 307 ms | 303 ms | 9 |
| Scroll 120 steps in Details, including readbacks | 446 ms | 429 ms | 9 |
| Same Details scroll test, second series | 302 ms | 343 ms | 9 |
| Idle working set with 100,000 files open | 118 MiB | 118 MiB | 5 |
| Idle CPU use as a share of one core | 0.00% | 0.00% | 5 |

The first rows appeared sooner in these runs. Showing the complete folder took about the same time. The Details scroll test finished 17 ms sooner in the first series and 41 ms later in the second series on 0.5.0. To check how much of a scroll step went to the display pipeline, we timed each stage in instrumented builds, ran both release binaries on the WARP software renderer and repeated the original hardware tests. Both series use the same release executables and fixtures. The raw CSV prefixes the second series with `repeat_`.

The idle sample records the working set while the 100,000-entry listing is resident and measures CPU time over approximately four seconds. A zero reading means the sampled process used less CPU time than the counter could resolve.

| Details scroll diagnostics | 0.4.0 | 0.5.0 | Runs |
| --- | ---: | ---: | ---: |
| Input and worker service for 120 steps | 0.46 ms | 0.48 ms | 9 |
| Artwork and date text | 0.74 ms | 0.75 ms | 9 |
| Measure, lay out and encode 120 frames | 65.30 ms | 67.24 ms | 9 |
| Present 120 offscreen frames | 27.6 ms | 27.8 ms | 9 |
| Read back 120 surfaces | 456.8 ms | 407.1 ms | 9 |
| Total with per-stage instrumentation | 553 ms | 503 ms | 9 |
| Total for 120 steps with software rendering | 2406 ms | 2322 ms | 9 |

The stage totals are for **120 steps combined**. Each row has its own median. Stage medians do not necessarily add up to the median total. Waiting to read back the pixels took most of the time on both versions. Layout and encoding took slightly longer on 0.5.0. GPU load varied enough that these results cannot establish a general scrolling speedup.

### Sorting names

These diagnostic runs sort 100,000 already constructed entries. They exclude directory I/O, building the entries and rendering. The sorter skips a common prefix without splitting a number. It alternates buffers while grouping by leading bytes. After every trial the probe checks the result against the ordinary comparator.

| Sorting | 0.4.0 | 0.5.0 | Runs |
| --- | ---: | ---: | ---: |
| Names from the directory, as read | 7.16 ms | 6.66 ms | 9 |
| The same directory, already in order | 2.18 ms | 2.24 ms | 9 |
| Numbered photos in shuffled order | 10.81 ms | 8.14 ms | 9 |
| Photo exports with the same long prefix | 31.02 ms | 13.47 ms | 9 |
| Mixed parent folders and numbered files | 27.76 ms | 18.88 ms | 9 |
| Unicode names with a shared prefix | 35.78 ms | 24.04 ms | 9 |
| Directories interleaved with numbered files | 21.90 ms | 17.93 ms | 9 |

### Navigation and selection commands

These are in-memory command timings on the optimized 0.5.0 model. The switcher uses 128 generated folder names. Workspace reconstruction builds tabs and queues their initial paths without reading their contents. Selection commands use a real listing of 100,000 empty test files. The probe checks the focused folder, result counts and restored marks. Startup, disk access, drawing and reading workspace JSON are outside those timings.

| Power selection and switching | 0.4.0 | 0.5.0 | Runs |
| --- | ---: | ---: | ---: |
| Build the list of 128 recent folders | — | 0.052 ms | 9 |
| Rank the list for five successive edits combined | — | 0.073 ms | 9 |
| Reconstruct a 128-tab layout in memory | — | 0.166 ms | 9 |
| Find and mark 12,500 matches among 100,000 files | — | 1.03 ms | 9 |
| Invert the marked set | — | 1.36 ms | 9 |
| Select files with the same extension | — | 1.49 ms | 9 |
| Save 100,000 selected files | — | 3.80 ms | 9 |
| Restore the 100,000 marks and focus | — | 2.93 ms | 9 |

### Thumbnails

The set has 40,000 JPEGs, 7,000 PNGs, 2,500 WebPs and 500 short H.264 videos totaling 12,548,865,311 bytes. Each full pass visited 1,042 pages and covered all 50,000 files with zero missing cells or decoder failures. Ordinary browsing only requests visible tiles and nearby rows.

| Media browsing | 0.4.0 | 0.5.0 | Runs |
| --- | ---: | ---: | ---: |
| First thumbnail in a running window | 17.1 ms | 16.4 ms | 9 |
| Fill 48 visible cells at 1200 × 750 | 79.7 ms | 80.3 ms | 9 |
| Start Harepath and fill 48 cells | 336 ms | 329 ms | 9 |
| Texture uploads over the whole 48-cell run | 131 | 65 | 9 |
| Peak working set in that run | 180 MiB | 184 MiB | 9 |
| Scroll samples over 16.67 ms out of 120 at 1200 × 750 | 1 | 1 | 9 |
| Texture uploads in a second 48-cell series | 132 | 68 | 9 |
| Same 120-step test, second series | 0 | 0 | 9 |
| Visit every page of the 50,000-file library | 32.37 s | 24.29 s | 3 |
| Files per second during that walk | 1545 | 2059 | 3 |
| Texture uploads during that walk | 8431 | 3343 | 3 |
| Peak working set during that walk | 217 MiB | 224 MiB | 3 |

### A dense 4K grid

The 4K test uses a fixed offscreen surface so a smaller display cannot clamp the viewport. It opens 675 cells, revisits cached tiles, sends 120 wheel steps and waits for the final viewport. The regular test reads pixels back after each step. The diagnostic build skips only the 120 intermediate readbacks. It still synchronizes with the GPU, checks the initial and cached images and verifies the final viewport. Counts cover samples longer than 16,667 microseconds. The p95 rows summarize each run’s 114th fastest sample.

| Dense 4K scroll | 0.4.0 | 0.5.0 | Runs |
| --- | ---: | ---: | ---: |
| Fill 675 visible cells at 3840 × 2160 | 425 ms | 375 ms | 9 |
| Texture uploads over the whole run | 152 | 61 | 9 |
| Peak working set over the whole run | 283 MiB | 298 MiB | 9 |
| Scroll samples over 16.67 ms out of 120 | 107 | 88 | 9 |
| 95th percentile scroll time per run | 32.5 ms | 33.2 ms | 9 |
| Texture uploads in a second 4K series | 153 | 66 | 9 |
| Samples over 16.67 ms in that second series | 90 | 69 | 9 |
| Uploads without intermediate readbacks | 152 | 82 | 9 |
| Peak working set without intermediate readbacks | 304 MiB | 322 MiB | 9 |
| Samples over 16.67 ms without intermediate readbacks | 28 | 21 | 9 |
| 95th percentile without intermediate readbacks | 22.0 ms | 21.1 ms | 9 |

Grouping ready strips into one upload reduced texture updates, with a higher peak working set. Both hardware series recorded fewer steps over budget. The slowest steps still matter. The median p95 with readbacks increased from 32.5 to 33.2 ms. The test still missed its frame budget even without the intermediate readbacks. A complete row can share an upload with up to three more ready rows. Partially decoded strips can still draw incrementally. The grouping applies to unsplit Windows grids with at least 48 slots.

### File operations and previews

Each pair used a fresh temporary tree on the same local volume. These timings include the work of the file engine and exclude the interactive conflict prompt. Preview rows cover the entire batch of reads. Both preview batches took longer in this series. The probe checks the resulting names, item counts and undo results.

| File operations | 0.4.0 | 0.5.0 | Runs |
| --- | ---: | ---: | ---: |
| Create a file | 0.41 ms | 0.45 ms | 7 |
| Create a folder | 0.30 ms | 0.32 ms | 7 |
| Rename a file | 0.59 ms | 0.52 ms | 7 |
| Undo the rename | 0.50 ms | 0.48 ms | 7 |
| Read 100 text previews | 14.39 ms | 16.21 ms | 7 |
| Read 25 folder previews of 96 items each | 2.23 ms | 2.68 ms | 7 |
| Check a file’s metadata 1,000 times | 25.96 ms | 25.27 ms | 7 |
| Copy 96 individual files | 39.93 ms | 40.72 ms | 7 |
| Copy a directory tree | 40.05 ms | 40.37 ms | 7 |
| Copy a 32 MiB file | 8.41 ms | 8.49 ms | 7 |
| Keep a copy with 1,000 occupied names | 1.66 ms | 1.77 ms | 7 |
| Move 96 files | 52.58 ms | 52.15 ms | 7 |
| Undo the 96 moves | 51.01 ms | 51.42 ms | 7 |

[Raw Windows trials](https://github.com/Mohatje/harepath/blob/v0.5.0/tests/results/0.5.0-windows.csv) include executable hashes. `current` is 0.5.0 and `before` is 0.4.0. Trial 0 is an excluded warm-up. The three full walks had no warm-up. The candidate hash identifies the local benchmark build. For packages, use the SHA-256 file on the release page.

## Repeat the checks

Use a fresh checkout with the [Windows build tools](build.md). The fixture generators need about 13 GB of disk space. They create synthetic data under `.local/fixtures`. Output CSV filenames must be unused.

```powershell
.\scripts\test.ps1 -Release
.\scripts\build.ps1
python -m pip install numpy Pillow psutil imageio-ffmpeg
python tests/desktop.py
python tests/navigation.py
python tests/fixtures.py --large
python tests/media_fixtures.py --count 50000 --workers 6
$env:BLOOD_THREADS = '16'
python tests/paired.py --build current=dist/Harepath.exe --cases scan100 open100 start100 scroll100 mixed grid4k launch --rounds 9 --warmup 1 --output out/navigation.csv
python tests/paired.py --build current=dist/Harepath.exe --cases idle100 --rounds 5 --output out/idle.csv
python tests/paired.py --build current=dist/Harepath.exe --cases scroll100 mixed grid4k --rounds 9 --output out/repeat.csv
python tests/paired.py --build current=dist/Harepath.exe --cases walk_mixed --rounds 3 --warmup 0 --output out/library.csv
```

To alternate builds, add `--build before=path/to/previous/Harepath.exe` before `--build current=...`. Each command writes a second CSV with summary statistics.

For the diagnostic trials, build separate executables. To compare with the previous version, repeat the probe builds except `power` using `before-` filenames and `--source path/to/previous-checkout`. The same probe gets compiled into both versions. Use the extra `--build` argument on all comparisons except `power`.

```powershell
python tests/build_probe.py listing out/perf/current-listing.exe
python tests/build_probe.py stages out/perf/current-stages.exe
python tests/build_probe.py submit out/perf/current-submit.exe
python tests/build_probe.py operations out/perf/current-ops.exe
python tests/build_probe.py power out/perf/current-power.exe
python tests/paired.py --build current=dist/Harepath.exe --cases listing scroll_stages scroll_warp submit4k --rounds 9 --output out/stages.csv
python tests/paired.py --build current=dist/Harepath.exe --cases operations --rounds 7 --output out/files.csv
python tests/paired.py --build current=dist/Harepath.exe --cases power --rounds 9 --output out/commands.csv
python tests/check_report.py
```

The last command checks the archived trial counts, hashes within each group, frame samples, coverage and published medians. See the [previous release](https://github.com/Mohatje/harepath/blob/v0.4.0/docs/validation.md) for the prior session. The [0.2.0 report](performance.md) contains the detailed methodology, codec limits and a broader comparison. Earlier results are available for [0.1.1 media](media.md) and [the first trial](validation-0.1.0.md).
