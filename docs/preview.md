# Gallery performance

These measurements come from Vena 0.6.0, before the rename to Harepath. The commands below use the current executable for new tests.

The tests here use the standard Windows x64 build and its default decoders. You can [time your own folder](#time-a-folder-on-your-own-pc) with the installed app.

## What to try

* Open a photo folder, choose **Ctrl+2** for Tiles or **Ctrl+4** for Gallery, then page through it. The first screen has priority. Harepath reads ahead in the direction you move.
* Try the same folder after restarting Harepath. From 0.6.1, **Ctrl+comma → Cache thumbnails on disk** starts on unless you have a saved choice. The cache can use up to 1 GiB and may retain recognizable images after you remove originals. The fresh-generation benchmarks below bypass it. [How to clear it](guide.md#keep-thumbnails-between-visits)
* In a folder with many files, try **Ctrl+F**, a name or extension, and **Alt+Enter** to locate a result. Harepath can reuse the root listing while its change watch is current. Try another search in the same folder. Windows can reuse a complete traversal for up to 20 seconds if the whole tree is still covered by one uninterrupted watch.
* Open camera images. The tile can use a small JPEG stored inside a JPEG or RAW file. Embedded previews can reflect the camera's crop, adjustments or rotation. A file without a usable preview can still show an icon. Harepath doesn't develop RAW data.
* **F5** reloads a folder. If you see stale pixels after an external edit, please include the file type, view, zoom level and cache setting when reporting it. Please leave out personal paths and private photos.

## What the timer measured

A Windows development build for 0.6.0 generated and drew **50,000 fresh thumbnails in 6.11 seconds** on a Ryzen 7 7800X3D with an RTX 3090 and 64 GB of RAM. The same test took **19.49 seconds** on 0.5.0. These timings come from commit [`1daf087`](https://github.com/Mohatje/harepath/commit/1daf087c514fb0f6faefaa899229e9a6f0b5fceb), before the final fixes to overlapping page turns and repeat searches. The [raw trials](https://github.com/Mohatje/harepath/blob/v0.6.0/tests/results/0.6.0-windows.csv) include executable hashes. Performance varies with hardware, file sizes, codecs and storage.

| Windows 11 · warm OS file cache · saved thumbnails off | 0.5.0 | 378f95d | 1daf087 |
| --- | ---: | ---: | ---: |
| 1200 × 750 · first picture | 11.21 ms | 16.80 ms | 13.81 ms |
| First 48 filled | 65.91 ms | 58.40 ms | 49.35 ms |
| All 1,042 pages | 19.491 s | 6.295 s | 6.114 s |
| 3840 × 2160 · first picture | 41.58 ms | 16.95 ms | 17.18 ms |
| First 675 filled | 257.71 ms | 118.13 ms | 104.00 ms |
| All 75 pages | 18.316 s | 6.649 s | 6.438 s |
| 1200 × 750 · scroll frame p95 | 3.04 ms | 8.63 ms | 5.78 ms |
| 3840 × 2160 · scroll frame p95 | 13.74 ms | 11.28 ms | 11.15 ms |

Each column shows medians of six visits per size and workload after one warm-up per build. Every visit started a new process. For all 36 timed full visits, the app decoded every file once with zero missing cells, fallbacks or discarded replies. The first picture and some early scroll frames took longer in the small window while Harepath could still be drawing in software. A complete screen arrived sooner at both sizes. The last two rows come from a separate 120-step wheel test. A step ends after drawing and readback, even if some thumbnails are still loading.

The clock for a full visit starts when an open window navigates to the folder. It includes listing, sorting, decoding and drawing, and stops when the last complete page is read back from the graphics device. The hidden 1200 × 750 window had an inspector and 48 tiles with 96 × 56 pixel thumbnail bounds. The 4K run used a fixed offscreen surface. In the smaller window 0.5.0 used 13 readers and both newer builds used 14. At 4K all three used 14. The last page overlaps a few cells of the previous one. Startup, process teardown and the monitor refresh interval are outside the clock.

The library contains about 12.55 GB of generated media on local storage. All 50,000 SHA-256 digests are different. The files are 40,000 JPEGs, 7,000 PNGs, 2,500 WebP images and 500 short H.264 clips.

In the CSV, `r05` is 0.5.0, `c21` is `378f95d` and `c22` is `1daf087`. Trial zero is the warm-up. `walk_mixed` and `walk_grid4k` are full visits. `mixed` and `grid4k` are the wheel tests. The two other cases use a separate 64-image folder. Run `python tests/check_report.py` to verify coverage and recompute the table.

## Earlier seven-run comparison

In an earlier session on the same PC, commit `811a3c7` generated and drew **50,000 fresh thumbnails in 6.89 seconds**. The same test took **20.20 seconds** on 0.5.0. Each result is the median of seven measured visits in alternating order after one uncounted visit per build. All fourteen visits finished 1,042 pages and covered 50,000 distinct files with zero missing cells and zero icon fallbacks.

| Windows 11 on Ryzen 7 7800X3D, RTX 3090, 64 GB RAM | 0.5.0 | 811a3c7 |
| --- | ---: | ---: |
| Complete visit with saved thumbnails disabled | 20.204 s | 6.893 s |
| Slowest of the seven complete visits | 20.518 s | 7.654 s |
| First thumbnail after entering the folder | 13.4 ms | 27.9 ms |
| First complete screen after entering the folder | 65.6 ms | 61.4 ms |
| Sampled peak working set during the visit | 223.8 MiB | 209.9 MiB |
| First rows from app startup with 1,000 entries, nine runs | 263.4 ms | 73.8 ms |
| 4K gallery scroll p95, median of seven runs | 15.05 ms | 12.97 ms |

This comparison used the same folder and 1200 × 750 layout, with a warm OS file cache. A separate check limited both builds to 13 thumbnail readers and produced medians of 19.96 and 7.14 seconds.

With a separate private cache and one population run, the next seven new processes took a median of **2.02 seconds** per complete visit. All 50,000 thumbnails came from that cache each time. This mode uses additional disk space and is optional. Only compare fresh generation times when saved pixels are disabled on both sides.

## Changes after the first measurement

When you open a photo grid on Windows, Harepath can start loading pictures while it measures the filenames. With four or more readers and no visible tiles already in memory, it gives the first picture a chance to appear in the first frame. The requested wait fits in a one millisecond budget that includes dispatch and label measurement. Scrolling, paging and resizing the current grid skip that wait.

For larger JPEG tiles, Harepath keeps more color information. It can use the reduced decoder at reductions of 2.5× or more on supported baseline scans, and 5× or more on supported progressive scans. It checks for AVX2 when available on Windows and Linux x64 and keeps a portable implementation. Earlier saved thumbnails get regenerated on first use because the image calculation changed. The inspector still uses its full preview path.

For full-color JPEGs without chroma subsampling, the decoder reads all three color components together. It resets the predictors at each restart marker, including the row boundaries used by some cameras. At high reductions it processes several independent lines in one vector. These changes keep the same thumbnail pixels.

For highly compressible screenshots and graphics, Harepath reduces [PNG](https://www.w3.org/TR/png-3/) rows as they are decoded. It averages the area covered by each output pixel, weighting colors by opacity to keep transparent edges clean. This path handles non-interlaced 8-bit RGB and RGBA files up to 8,192 pixels wide when the file is at most 4% of the raw pixel size, the reduction is at least twofold on both axes, and neither output dimension exceeds 384. Other files, including those with embedded ICC profiles, use the regular image path. The file inspector is unchanged. Earlier saved tiles are regenerated on demand.

Harepath also reduces [simple lossy WebP images](https://www.rfc-editor.org/rfc/rfc9649.html#section-2.5) directly in Blood. It averages the luma and chroma planes before converting the smaller result to RGB. This avoids a full-size RGBA buffer and preserves thin details better than sampling just a few pixels. The fast path requires a twofold reduction or more on each axis and an output up to 384 pixels per side. Extended WebP, animation, transparency, lossless WebP and the inspector use the normal path.

A 3840 × 2160 Windows Tiles view with the inspector open has 675 cells. Two consecutive page turns in a watched folder can prepare up to 256 additional pictures in the same direction. Visible pictures come first. Reversing, jumping, sorting or switching folders breaks that prediction.

On dense Windows displays at 100% scale, 64 consecutive reads from the optional thumbnail store let Harepath queue more saved pictures at once. With eight or more readers, up to one page of saved tiles can be requested ahead, capped at 768. A miss restores the normal queue limit. This cuts the number of partial screens drawn on a return visit. The limit for wheel scrolling stays small.

For large Windows folders, Harepath can read the next directory block while it processes names and metadata. It starts after four successful blocks on a fixed drive letter. Up to two scans can do this at once, each with at most three extra 56 KiB blocks. Other scans continue on their own thread. The buffers are reused across visits, but each listing still asks the file system for current entries. Closing a cursor waits for any read already in flight before releasing its handle.

On Windows, a second search can reuse the previous traversal on a local fixed drive. Harepath remembers one complete traversal in memory for up to 20 seconds, with a budget of 8 MiB for estimated entry and path data. It discards the snapshot if a file changes, the folder is replaced, a subscription fails, you change the hidden-file setting, you switch tabs, or the window regains focus. A skipped directory, invalid name or truncated first search prevents reuse. A manual refresh reads the folder again. A small bit mask per saved name lets a later query skip impossible matches. Harepath verifies every remaining name with its regular search rules, including multiple terms and extension patterns. This feature never writes a search index to disk.

Search parses the words and extension patterns once per query. Each reader starts with a small share of the batch and can claim more as it goes. A folder with thousands of files can use space left by a sibling with only a few. Results still merge in breadth-first order, including the first 64 matches and the 25,000-result limit. A saved block packs names together and stores a separate lowercase spelling only when it differs. Reaching the block limit starts another page of the same directory.

When copying a tree, Harepath can overlap small files from different branches. It still creates every destination exclusively and checks file identities. Renames and moves retain their normal ordering. Harepath never removes a partial tree automatically after a failure.

## Where the time went

* Tiles can read a reduced set of JPEG coefficients and resample directly from them. At a large reduction the block averages are often sufficient. Smaller reductions need more terms. Unsupported images fall through to the normal path. The file inspector keeps its separate decoding path.
* Windows can reuse compatible H.264 decoders for nearby videos. The [optional Media build](build.md#optional-windows-media-build) adds FFmpeg and, on compatible hardware, GPU decoding and scaling for bursts of HD video.
* The Windows renderer can reuse upload buffers while the graphics queue catches up. At 4K the scroll check uses a fixed 3840 × 2160 offscreen surface with 675 visible cells and a readback after every step. The 95th percentile is the 114th fastest of 120 steps in each run. Some individual frames can still miss a refresh.
* On eligible Windows systems the app can draw before the hardware device is ready. This brings the first rows forward. Some immediate navigation and scroll frames take longer, particularly in the first few tenths of a second. Set `HAREPATH_DIRECT_GPU=1` for the older startup policy. Hardware selection and prerequisites are in the [build guide](build.md#windows-x64).

The older [release measurements](validation.md#thumbnails) used a different session and sample count. Compare builds within a run. A worker-only test that never draws to a window measures another part of the system.

## Time a folder on your own PC

On Windows you can use the PowerShell helper in the source checkout. Pass the path to your installed or portable executable and a flat folder of local files. The helper does one warm-up, then runs the requested number of measured visits. Each visit opens a new process with saved thumbnails disabled. No Python modules are required.

```powershell
.\scripts\Measure-Harepath.ps1 -Folder "D:\Pictures\Album" -App "$env:LOCALAPPDATA\Harepath\Harepath.exe" -Runs 5 -Csv .\album.csv
```

Add `-FourK` for a 3840 × 2160 offscreen target. The regular 1200 × 750 mode needs a desktop large enough for that window. Omit `-Csv` for console output only. An existing CSV is never overwritten. The CSV includes a hash of the executable and no paths. The operating system or a codec may maintain its own cache.

Use an unchanged, flat folder of supported media for thumbnail counts. Harepath lists directories and other file types too. Thumbnails drawn on two overlapping pages count twice as drawn cells. A missing thumbnail or icon fallback makes this a measure of a folder visit with incomplete media coverage.

## Repeat the 50,000-file visit

Use a fresh checkout, the toolchain in the [build guide](build.md) and a local disk with at least 20 GB free. The first command installs the Python test dependencies into your active environment. Generating the inputs takes time. Skip generation if you already have this fixture. Use a new output filename on each paired run.

```powershell
python -m pip install numpy Pillow psutil imageio-ffmpeg
python tests/media_fixtures.py --count 50000
powershell.exe -NoProfile -File scripts/build.ps1 -Output out/preview/Harepath.exe
python tests/measure_media.py out/preview/Harepath.exe .local/fixtures/media-50000/Library --walk --strict --trace --runs 7 --csv out/preview/visit.csv
```

For a paired comparison, put the [0.5.0 release](https://github.com/Mohatje/harepath/releases/tag/v0.5.0) executable in `out/release/Vena.exe`. The driver records executable hashes, trial order, raw counters and each warm-up. It rejects missing or unsupported cells. For the six-run comparison above, use `--rounds 6` for both window sizes. For a third build, add another `--build label=path`.

```powershell
python tests/paired.py --build release=out/release/Vena.exe --build preview=out/preview/Harepath.exe --cases walk_mixed --warmup 1 --rounds 7 --output out/preview/paired.csv
python tests/paired.py --build release=out/release/Vena.exe --build preview=out/preview/Harepath.exe --cases mixed grid4k --warmup 1 --rounds 7 --output out/preview/grids.csv
python tests/paired.py --build release=out/release/Harepath.exe --build preview=out/preview/Harepath.exe --cases walk_grid4k --warmup 1 --rounds 6 --output out/preview/walk4k.csv
```

Use a new private cache for the separate saved run. The first process populates it. The CSV records reads and writes for each process. Keep this environment override scoped to this test.

```powershell
$previous = $env:HAREPATH_BENCH_CACHE
try {
    $env:HAREPATH_BENCH_CACHE = Join-Path $PWD ("out/preview/cache-" + [guid]::NewGuid())
    python tests/measure_media.py out/preview/Harepath.exe .local/fixtures/media-50000/Library --walk --strict --runs 8 --csv out/preview/reopen.csv
} finally {
    $env:HAREPATH_BENCH_CACHE = $previous
}
```

## Measure the thumbnail workers on their own

The following probe lists and sorts the directory before starting the timer. It requests up to fourteen thumbnails at a time in batches of 48, bounds each image by a 96 × 96 square, and excludes window setup and drawing. The real app test above uses a shorter rectangle. For a smaller trial, use the path to any flat directory of supported photos. Drop `--strict` to keep measuring when thumbnails are unavailable.

```powershell
python tests/build_probe.py tiles out/preview/tiles.exe
python tests/measure_tiles.py out/preview/tiles.exe .local/fixtures/media-50000/Library --workers 14 --size 96 --runs 3 --strict --csv out/preview/tiles.csv
python tests/measure_tiles.py out/preview/tiles.exe .local/fixtures/media-50000/Library --workers 14 --size 96 --runs 6 --strict --save --csv out/preview/saved.csv
```

The last command starts with an empty temporary store and reuses it across the remaining five runs. It does not read or overwrite the user's saved thumbnails.

To compare continuous throughput, add `--stream` to a worker measurement and use a new CSV. The probe refills one of 48 slots after each completion. Groups of 48 results can finish in any order. They do not measure a page becoming visible. Use the same scheduling policy for the other engines.

## Check correctness

```powershell
python tests/jpeg_tiles.py
python tests/jpeg_tiles.py --sanitize
python tests/png_tiles.py
python tests/png_tiles.py --sanitize
python tests/tile_store.py
python tests/media_render.py out/preview/Harepath.exe --videos --full --formats
```

The JPEG checks use an independent full decode and compare pixels at the requested size. A reduced decode can differ from a full decode. The PNG tests compare exact area averages against a separate implementation and check all five row filters, split data chunks, malformed [DEFLATE](https://www.rfc-editor.org/rfc/rfc1951) streams and [zlib](https://www.rfc-editor.org/rfc/rfc1950) checksums. The store tests cover simultaneous reads, stale entries, wraparound and damaged data. On a PC that supports the accelerated Windows launch path at 100% scaling, run `python tests/build_probe.py startup out/preview/startup.exe` and `python tests/startup.py out/preview/startup.exe` to exercise rendering, resizing, device switching and closing during startup. See [validation](validation.md#repeat-the-checks) for additional workloads.
