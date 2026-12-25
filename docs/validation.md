# Testing Vena 0.4.0

Vena is an early desktop application. Use a disposable folder for your first transfers and keep backups. See the [file safety notes](guide.md#file-safety) for the limits of cancellation, moves and undo.

## What we exercised

The Windows candidate passed 126 Blood tests in development, release and AddressSanitizer builds. The Windows suite also runs 12 native probes. The separate desktop test resizes a live window 100 times, moves the pointer through 30 caption transitions and checks the result at four zoom levels. The [CI runs](https://github.com/Mohatje/vena/actions/workflows/build.yml) record the checks on Windows, Ubuntu and Apple silicon macOS. See [the build guide](build.md) for what each runner tests.

- **Browsing** · Reload old settings, use independent sort orders in different folders, change views, navigate back, check a failed read and return from a recursive search. Check that long names show their endings and that opening a shortened result uses the complete path.
- **Tabs and panes** · Reopen individual splits and multi-pane tabs, restore nested layouts, filter duplicate names by parent and preserve the focused tab when the strip overflows.
- **Files** · Make real copies with a mixture of conflicts, errors and skipped paths. Cancel at the decision screen before any write, reopen reports, check the results on disk, then exercise undo after replacing a destination. Separate file-operation probes check a directory tree, 96 individual files, a 32 MiB file and 1,000 occupied destination names.
- **Terminal** · A test child checks its working directory with spaces, Unicode and punctuation in the path. A separate local check launched both Windows Terminal and Windows PowerShell with a directory-reporting process. Each started in the requested folder. A user’s terminal profile can still change its own directory.

The [walkthroughs](demos.md) use the actual renderer with controlled input and file fixtures. Automated capture and installation tests do not cover every desktop environment, shell extension, network drive, filesystem or accessibility setup.

## Large folders and media

These are local measurements of the **Windows release candidate** on a Ryzen 7 7800X3D, GeForce RTX 3090 and Windows 11 Pro. The trials alternated a local optimized build with the previous Windows release, 0.3.1. The table shows medians for the candidate. The timings include rendered results unless specifically marked. They do not measure display latency or guarantee the same performance on a different machine.

| Task | Median | Trials |
| --- | ---: | ---: |
| Show the first rows of 100,000 files in a running window | 12.5 ms | 9 |
| Show all 100,000 in order | 34.4 ms | 9 |
| Filter 100,000 names to 12,500 matches, without drawing | 0.70 ms | 9 |
| Start the app and show the sorted 100,000-file folder | 310 ms | 9 |
| First thumbnail in a 50,000-file folder in a running window | 16.8 ms | 9 |
| All 48 visible thumbnails at 1200 × 750 | 78.6 ms | 9 |
| Start the app and fill those 48 cells | 335 ms | 9 |
| All 675 visible thumbnails at 3840 × 2160, offscreen | 388 ms | 9 |
| Visit every page and decode all 50,000 files | 30.85 s | 3 |

The mixed set has 40,000 JPEGs, 7,000 PNGs, 2,500 WebPs and 500 short H.264 videos, totaling 12,548,865,311 bytes. Each full pass visited 1,042 pages and covered all 50,000 files with zero missing cells or decoder failures. The median peak working set was 217 MiB. Vena normally requests visible tiles and nearby rows. It only walks every page when explicitly benchmarked this way.

The 4K run uses a fixed offscreen surface because the desktop can cap a window at the monitor size. It includes a readback and is deliberately demanding. At 4K, a median of 93 out of 120 scroll samples exceeded 16 ms. At 1200 × 750 the median was zero. Treat these as workload checks, especially at 4K. The machine was active and the system disk cache was not flushed between tests.

[Raw trials](https://github.com/Mohatje/vena/blob/main/tests/results/0.4.0-windows.csv) include executable hashes. `current` is the 0.4.0 candidate and `before` is 0.3.1. Trial 0 is a warm-up and excluded from the table. The three full walks had no warm-up. The `operations` rows come from instrumented builds of each source tree and time the file engine separately from the interactive conflict prompt. The candidate hash identifies the local benchmark build. For downloaded packages, use the SHA-256 file on the release page.

## Repeat the checks

Use a fresh checkout with the [Windows build tools](build.md). The fixture generators need about 13 GB of disk space. They create synthetic data under `.local/fixtures`. Output CSV filenames must be unused.

```powershell
.\scripts\test.ps1 -Release
.\scripts\build.ps1
python -m pip install numpy Pillow psutil imageio-ffmpeg
python tests/desktop.py
python tests/fixtures.py --large
python tests/media_fixtures.py --count 50000 --workers 6
python tests/paired.py --build current=dist/Vena.exe --cases scan100 open100 start100 scroll100 mixed grid4k launch --rounds 9 --warmup 1 --output out/navigation.csv
python tests/paired.py --build current=dist/Vena.exe --cases walk_mixed --rounds 3 --warmup 0 --output out/library.csv
```

To alternate builds, add `--build before=path/to/previous/Vena.exe` before `--build current=...`. Each benchmark command writes a second CSV with summary statistics. Run `python tests/check_report.py` to verify the published table against the included trials. The [0.2.0 report](performance.md) contains the detailed methodology, codec limits and a broader comparison. Earlier results are available for [0.1.1 media](media.md) and [the first trial](validation-0.1.0.md).
