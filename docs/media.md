# Harepath 0.1.1 • Browsing large media folders

> These results describe Harepath 0.1.1. See the [0.2.0 report](performance.md) for updated measurements, current codec limits and packaging tests.

Open a folder and press **Ctrl+2**. The first page fills in place, starting with the files on screen. **F3** toggles the inspector. At 1200 × 750 that gives 48 tiles with the inspector or 64 without it. **Space** marks files, **/** filters the folder, **Ctrl+1** switches to details, and **F5** refreshes and retries failed thumbnails.

On the test PC, opening a 50,000-file folder in a running window took **12.7 ms to the first thumbnail** and **66.5 ms to all 48 on screen** at the median. A forced visit to every page took **42.05 seconds**, including rendering. The three passes each decoded all 50,000 files. Normal browsing skips work for pages you never visit.

## How long did it take to open?

The four folders shared identical files in the first screen. The 100, 1,000 and 10,000 entry folders were subsets of the same 50,000 encoded files. All timings below are in milliseconds. “Full” means every thumbnail in the first viewport plus the final sorted listing. The inspector loads separately.

| Items | Runs | First rows | First picture | Sorted list | Full median | Full p95 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 100 | 20 | 4.8 | 8.1 | 5.3 | 61.1 | 63.8 |
| 1,000 | 20 | 4.9 | 7.8 | 8.3 | 60.8 | 68.3 |
| 10,000 | 20 | 4.8 | 7.7 | 8.3 | 61.1 | 64.1 |
| 50,000 | 30 | 9.8 | 12.7 | 29.9 | 66.5 | 108.7 |

The large folder took about 5 ms longer at the median than the 100-item subset. Its slowest of 30 first screens took 110.6 ms. Listing and image work overlap. The app can show a partial listing before sorting all the entries.

- **Direct launch** into the mixed grid, including native window and GPU initialization, took 314.1 ms median and 354.4 ms p95 over 20 new processes. This clock starts at argument parsing.
- **Returning to the grid** immediately after a switch to details took 1.01 ms median, 1.48 ms p95. All 30 runs reused every visible tile with no new thumbnail decodes or texture uploads.
- **Video-only folder** measurements exercise real poster generation. The app opens video streams without starting playback. The 20,000-clip test used short H.264 files. Longer footage, different codecs and files on network or spinning drives can behave differently.

## How much does the format matter?

The same 48-tile layout was used throughout. The memory column is the median of peak process working sets over each entire run, including the scroll phase.

| Folder | Files | Runs | First median, ms | Full median, ms | Full p95, ms | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Mixed | 50,000 | 30 | 12.7 | 66.5 | 108.7 | 164 |
| NASA photos | 55 | 20 | 8.6 | 71.4 | 74.2 | 138 |
| 360p H.264 | 500 | 20 | 47.7 | 111.3 | 122.6 | 150 |
| 720p H.264 | 20,000 | 20 | 53.8 | 149.3 | 163.7 | 169 |
| 12 and 24 MP JPEG | 128 | 20 | 21.1 | 198.0 | 208.5 | 154 |
| 4K PNG | 64 | 20 | 21.6 | 203.9 | 208.2 | 279 |
| 4K H.264 | 64 | 20 | 82.1 | 582.1 | 621.5 | 356 |

4K H.264 is the most demanding of these sources. The first poster appeared well before the last. Opening the folder only schedules work for the viewport and a small margin. The other files can wait until you scroll to them.

## Scrolling while thumbnails arrive

Each run sent 120 unpaced wheel events through the normal input path. In the large folders below each event moved one row. The smaller format-specific tests reached the end of their folders before all 120 events, so the scroll comparison uses only the large folders. Each duration includes layout, rendering and a synchronous GPU readback. The app can draw labels and placeholders while newly exposed media is still decoding. “Settle” runs from the last input until all final visible thumbnails have been drawn and read back.

| Workload | Frames | Median, ms | p95, ms | Max, ms | Over 16.67 ms | Settle median, ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Mixed, 1200 × 750 | 3,600 | 1.80 | 3.02 | 6.08 | 0 | 42.7 |
| 720p videos, 1200 × 750 | 2,400 | 1.62 | 1.99 | 3.51 | 0 | 103.6 |
| Mixed, 3840 × 2160 | 1,800 | 9.84 | 15.35 | 19.34 | 25 | 444.1 |
| Mixed, 1200 × 750 WARP | 600 | 17.15 | 19.01 | 21.60 | 508 | 17.7 |

The software renderer is an opt-in fallback. At 3840 × 2160 the mixed grid shows 675 tiles with the inspector. Those took 485.6 ms median and 524.6 ms p95 to fill over 15 trials. A quick switch back to that grid took 7.46 ms at the median. Reading back a full UHD frame also copies over 31 MiB of pixels. These timings do not measure display scan-out or predict a monitor's refresh rate.

## Full-folder throughput

The diagnostic walk waits for every viewport and checks contiguous coverage through the last partial row. It does not import files, write an index or save thumbnails beside the originals.

| Workload | Unique files | Passes | Median, s | Files/s | Missing | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Mixed | 50,000 | 3 | 42.053 | 1,189 | 0 | 232 |
| 720p H.264 | 20,000 | 3 | 36.795 | 544 | 0 | 218 |
| 360p H.264 | 500 | 3 | 0.671 | 745 | 0 | 183 |
| NASA photos | 55 | 1 | 0.095 | 581 | 0 | 138 |
| 12 and 24 MP JPEG | 128 | 1 | 0.485 | 264 | 0 | 154 |
| 4K PNG | 64 | 1 | 0.267 | 240 | 0 | 281 |
| 4K H.264 | 64 | 1 | 0.745 | 86 | 0 | 375 |

The mixed runs took **42.053, 42.065 and 41.925 seconds**. Each covered 50,000 entries across 1,042 pages, with 500 video frames and zero missing thumbnails. A 12-item overlap in the last viewport explains the 50,012 displayed cells. Throughput uses 50,000 unique files. The cache evicted 49,488 entries per pass and finished with 512 entries holding about 30.3 MiB of decoded pixels.

The separate video folder contained **20,000 distinct 1280 × 720 H.264 MP4s** totaling 3,620,112,392 bytes. Full passes took **36.676, 37.038 and 36.795 seconds** with no gaps. The first 48 posters took 149.3 ms median and 163.7 ms p95. Each traversal rendered 417 pages, with 512 tiles and 40.5 MiB of decoded pixels retained at the end. In the first trace, median working set was 196 MiB from seconds 2–7 and 202 MiB over a five-second interval ending one second before exit. The process peaked at 870 sampled handles in that run. It had already reached 866 in the first two seconds. There was no sustained growth proportional to the number of opened files.

## What changed during testing?

Harepath 0.1.0 displayed generic file icons in the grid. It had a single-file preview in the inspector. The following grid comparisons are between development builds of 0.1.1.

- The first working prototype took 69.42 s for one mixed pass with four readers and 35 tiles per page. The release took 42.05 s at the median with eight readers and 48 tiles. That is about **39% less elapsed time**. The page count, scheduler, video path and texture reuse all changed, so this is a whole-system comparison.
- A 48-tile prototype using eight unrestricted video workers took 846 ms for a page of 4K videos and peaked at 833 MiB at the median. Requesting the decoder's thumbnail mode reduced these to 421 ms and 566 MiB. The release limits heavy thumbnail work to four concurrent jobs. It used 356 MiB and took 582 ms. That trades some of the fastest build's speed for about 210 MiB less peak memory on this workload.
- **Single-file inspector** timings compare the two released code paths on matching successful inputs. The probe calls the production read and decode functions in a separate build, without drawing or the 65 ms selection delay. On 64 12 MP JPEGs, three passes each, median time fell from 38.54 to 23.71 ms. The newer inspector also read all 64 24 MP inputs that previously exceeded the preview limit. On 297 small and mixed still images the medians were 3.39 and 3.31 ms. On 52 shared NASA photos they were 7.15 and 6.41 ms. Three additional NASA files now preview.
- A separate 30-run directory-only test on the mixed folder measured 18.50 ms and 18.33 ms median for enumeration and sorting. It excludes drawing. The first warm-up of each version was omitted only for this directory-only comparison.

## Implementation and limits

- Blood manages the grid, file versions, task cancellation, orientation, row packing, drawing and cache. It queues visible tiles before a row on either side. Up to 12 requests can be outstanding, with up to eight thumbnail workers depending on runtime capacity. Video, platform image providers and particularly large stills share a four-job gate. Active decoder calls can finish after a scroll. Stale replies cannot populate unrelated tiles.
- Decoded tiles fit a 192 × 112 pixel box. The app combines tiles into row textures and reuses rows during scrolling. In memory, the cache holds up to 512 entries or the current screen plus lookahead when that is larger. It shrinks again on a smaller grid. File path, size, modification time and refresh generation distinguish entries. Use **F5** after replacing a file with identical metadata. Closing the process clears Harepath's cache. There is no on-disk thumbnail database.
- Blood's image package handles JPEG, PNG, GIF stills, BMP, WebP, QOI and PPM. JPEGs use a scaled decode, with Windows Imaging Component for larger inputs on Windows. The portable input cap is 24 MiB per file, 32 million pixels for JPEG and 12,582,912 pixels for other stills, with a 32,768-pixel side limit. A missing, unsupported or oversized preview leaves an icon. Links and offline placeholders are skipped.
- Windows first tries a local H.264 path in Media Foundation for MP4, M4V and MOV. It requests a reduced workload, reads video only, checks orientation and tries a later position once if the opening frame is black. Other video and system image thumbnails depend on installed providers. These can include TIFF, HEIF, AVIF and some RAW formats. Windows system previews are restricted to local fixed and removable volumes. The installed AVIF decoder shifted some saturated color patches by up to 33 levels out of 255. Use an appropriate image viewer for color judgments.
- Linux uses optional in-process FFmpeg libraries. The x64 build looks for the Ubuntu 24.04 ABI, including `libavformat.so.60` and `libswscale.so.7` with matching dependencies. It reads a single regular file with a 16 MiB read budget and a 96-packet limit, so some clips will fall back to icons. The explorer never launches the FFmpeg command. The direct Windows and Linux paths limit video dimensions to 4096 per side and 4096 × 2304 total pixels.
- The packaged Linux executable rendered space photographs and four video rotations in a Linux 6.8 virtual machine using Vulkan software rendering. A separate run with optional codecs unavailable verified fallback icons. X11 startup passed. The VM was used for correctness only. The Apple silicon Blood code compiled to object files. The macOS ImageIO and AVFoundation bridge still needs an Apple SDK build and runtime testing.

## Measurement method

The Windows release was run on Windows 11 Pro build 26300, Ryzen 7 7800X3D, 64 GB RAM, GeForce RTX 3090 with Direct3D 12 and a local WD Black SN770 NVMe drive. Blood 0.0.22 used a 16-thread runtime and eight grid readers. Windows executable SHA-256 `f76408180c868b6956f95bc77df12de6d5d67efcae565596051d4314b16f7d50`.

Each run used a new process and an empty Harepath cache, with the system file cache intact. Treat these as warm local storage results. The hidden native window uses normal input, directory, worker and render paths with offscreen presentation. Timers stop after synchronous pixel readback. The navigation test starts after the parent folder has rendered. The launch test starts earlier. The inspector does not have to finish for a grid timing. There is no desktop compositor or monitor delay in the timings.

The tables report medians, with p95 taken at the nearest rank, rounding up. The p95 of five or fifteen trials is the maximum. Scroll percentiles pool individual frames. The process sampler captured working set, Windows peak working set, private bytes, handles and CPU time approximately every 20 ms, or 100 ms for full passes. Peak memory uses the largest observed working set or reported high-water mark. It excludes separate system providers and GPU allocations. Cache byte counts include only the stored pixel buffers.

The mixed set has **50,000 distinct, SHA-256-verified files** totaling 12,548,865,311 bytes. It contains 40,000 JPEGs (mostly at or below 2.1 MP, plus 4K and 12 MP images), 7,000 PNGs, 2,500 WebPs and 500 one-second 640 × 360 H.264 MP4s. The generator includes portrait files, EXIF rotations, progressive JPEGs and transparent PNGs. The camera workload alternates 4032 × 3024 and 6000 × 4000 JPEGs. The 720p and UHD clips use one-second segments with B-frames. These are encoded test patterns. They are useful for repeatable load, with no expectation that they match every user's camera, RAW or film collection.

A separate set of 55 JPEGs came from the [NASA Image and Video Library](https://images.nasa.gov/). The benchmark archive includes image IDs, titles, credits, source URLs and file hashes in `measurements/media-nasa.json`. Screenshots credit NASA and the contributors listed there.

The pixel tests check independently calculated cell centers in actual rendered frames, all eight EXIF orientations, four video rotation states, a dark opening, corrupted files, both themes, split panes, small windows and 750 simultaneous tiles. They supplement the traversal counters, which check coverage and decode results without comparing every pixel of all files. The 35 Blood tests passed in release, guard, AddressSanitizer and UndefinedBehaviorSanitizer runs.

## Reproducing the tests

Use the source package for the scripts. Python dependencies below are for tests only. Use a disposable project directory with at least 30 GiB free for the full suite. Generated data stays under `.local/fixtures`. The generator refuses to replace an existing fixture. Each command that measures a folder writes a new CSV or replaces the output CSV you specify.

```powershell
python -m pip install numpy Pillow psutil imageio-ffmpeg
python tests/media_fixtures.py --count 50000 --workers 6
python tests/media_fixtures.py --count 50000 --subsets
python tests/media_fixtures.py --camera --count 128
python tests/media_fixtures.py --screens --count 64
python tests/media_fixtures.py --uhd --count 64
python tests/media_fixtures.py --clips --count 20000
```

For a single folder, use the following examples. The mixed test needs just the 50,000-file generation command.

```powershell
$env:BLOOD_THREADS = '16'
$folder = '.local/fixtures/media-50000/Library'
python tests/measure_media.py dist/Harepath.exe $folder --runs 30 --strict --trace --csv out/media-grid-mixed.csv
python tests/measure_media.py dist/Harepath.exe $folder --runs 3 --walk --strict --trace --csv out/media-grid-walk.csv
python tests/summarize_media.py out --json out/media-summary.json
python tests/media_render.py dist/Harepath.exe --full --videos --formats
```

- Omit `--strict` for folders containing non-media or unsupported files. `--strict` expects generated media to decode successfully. In the pixel tests, `--videos` requires H.264 and `--formats` requires AVIF and TIFF support. Omit either flag on machines missing those codecs.
- `--start` measures launch. `--uhd` on the measurement script uses a fixed 3840 × 2160 offscreen surface, independent of desktop limits. `--software` selects WARP on Windows. `--trace` writes a process trace and app log for the first trial. The frames CSV contains every individual scroll sample. For the complete set of generated cases run `python tests/media_suite.py dist/Harepath.exe out/media-run` after generation. The optional `--photos` argument accepts a directory of supported stills.
- Native executable probes are `--bench-media`, `--bench-media-start`, `--bench-library` and `--bench`, followed by the folder. The first three render frames. The last measures the file list only. The helper collects the output of the windowed executable on Windows.
- With a Blood development environment, `python tests/preview_probe.py $folder --count 300 --passes 3 --csv out/preview.csv` builds an isolated inspector probe. Pass `--source` with another extracted source release to compare versions. On Windows, `--compare-codecs` tests both JPEG decoders on each input.
