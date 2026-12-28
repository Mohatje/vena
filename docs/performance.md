# Performance in 0.2.0

These results and the downloadable report cover Vena 0.1.1 and 0.2.0, before the rename to Harepath.

[Download the offline benchmark explorer and raw measurements](https://github.com/Mohatje/harepath/releases/download/v0.2.0/Vena-benchmarks.zip) · [Test code](https://github.com/Mohatje/harepath/tree/v0.2.0/tests) · [Run it yourself](#reproduce-the-comparison)

On the test PC, opening a folder of 100,000 files in a running Harepath window took **29.5 ms**. The first rows appeared in **9.25 ms**. A sequence of 67 keyboard actions with a rendered result after each took **135 ms** in total. Harepath 0.1.1 took 752 ms for that sequence, a **5.55×** improvement.

Reversing the name order, opening a split pane and re-entering the watched folder each reached 10× in all 30 pairs. The improvement depends on which files are already in memory. A forced refresh still reads the filesystem and was 2.12× as fast. Processing complete folders of images and video improved by 1.94× for the mixed library and 2.81× for the HD clips.

The primary comparison covers 65 workloads and 2,192 measured processes on Windows, plus 116 warm-up runs. Another 512 measured processes [repeat the media and folder-size tests](#repeat-measurements). These repeats stay separate from the primary results. Open `report.html` in the archive and select any row to see paired trials. Search by an action, folder type or counter. For elapsed times, a speedup of 2× means the new build took half as long. Below 1× means it took longer. Tables use milliseconds and medians unless otherwise indicated. The p95 columns give the 95th percentile across runs.

## Opening and scrolling

| Task | 0.1.1 | 0.2.0 | Speedup | Old p95 | New p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Launch into 1,000 entries | 255 | 254 | 1× | 299 | 271 |
| Launch into 100,000 entries | 308 | 258 | 1.19× | 359 | 290 |
| Navigate to 1,000 entries | 4.53 | 4.75 | 0.95× | 4.91 | 5.22 |
| First rows of 100,000 | 9.29 | 9.25 | 1× | 11.8 | 11.1 |
| All 100,000 in order | 62.1 | 29.5 | 2.11× | 73.8 | 39.6 |
| Read and sort 100,000 without UI | 57.4 | 24.8 | 2.32× | 75.6 | 32.7 |
| First filter, 100,000 → 12,500 | 1.4 | 0.596 | 2.36× | 2.38 | 0.706 |
| Slowest of five filter keys, 100,000 entries | 5.04 | 4.49 | 1.12× | 6.55 | 6.11 |
| List scroll, mean per input | 1.27 | 1.24 | 1.02× | 1.49 | 1.51 |
| List scroll at 4K, mean per input | 2.83 | 2.86 | 0.99× | 3.11 | 3.03 |
| WARP launch into 100,000 entries | 139 | 87.3 | 1.59× | 148 | 89.8 |
| WARP list scroll, mean per input | 16 | 16 | 1× | 17.3 | 17.1 |

The 1,000- and 100,000-entry folders contain empty files with six extensions and numbered names created in shuffled order. These tests exercise directory reads, ordering and drawing. The media tests below use full encoded files. Timing a folder change starts in an initialized window. The full view of 100,000 files improved in all 24 pairs. For 1,000 files, the new median was 4.75 ms compared with 4.53 ms. Opening a small directory leaves little time to save on scanning or sorting. Launch includes the native window and graphics setup. On this machine the median time from application entry until the hardware window was ready, launching into 100,000 entries, was 245 ms. Starting with `--software` used WARP. For 100,000 rows, WARP reduced the launch time on this PC but took 16 ms per scroll input, compared with 1.24 ms with hardware acceleration. That is why Harepath defaults to hardware rendering. With WARP, 16 of the 120 inputs took more than 16.67 ms at the median.

Neither build exceeded 16.67 ms on any of the 120 list inputs per hardware scroll run. With the 100,000-entry folder idle for six seconds, the new build drew 0 frames at the median. Four-second CPU samples had a median of 0% of one core, with a maximum of 0%. Timer resolution limits small readings. The median working set changed from 118.4 to 117.7 MiB. Private committed memory changed from 220.4 to 225.7 MiB. These are different views of the same process, so do not add them together. In that same idle case Windows reported 37 MiB of dedicated and 40.9 MiB of shared GPU memory for the new build.

## Keyboard actions in a 100,000-entry pane

| Task | 0.1.1 | 0.2.0 | Speedup | Old p95 | New p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| **All 67 actions** | 752 | 135 | 5.55× | 887 | 164 |
| Reverse the name order | 67 | 1.61 | 41.58× | 82 | 2.28 |
| Change from name to size | 65.8 | 2.31 | 28.42× | 76.1 | 2.97 |
| Change from size to modification time | 37.4 | 3.79 | 9.87× | 43.3 | 4.67 |
| Restore natural name order | 60.8 | 1.51 | 40.29× | 78.2 | 2.3 |
| Type the initial filter `test` | 14.3 | 9.85 | 1.46× | 19.8 | 12.6 |
| Extend the filter by six characters | 18.1 | 8.19 | 2.21× | 26.6 | 10.7 |
| Adjust a selection 24 times | 40 | 29.8 | 1.34× | 48.8 | 35.3 |
| Open a split pane | 62.2 | 3.04 | 20.44× | 87.2 | 3.9 |
| Duplicate the current tab | 60.7 | 2.27 | 26.72× | 87.7 | 2.88 |
| Back to the small parent folder | 1.66 | 2.55 | 0.65× | 2 | 3.15 |
| Forward to the watched folder | 59.9 | 1.6 | 37.47× | 82.9 | 2.04 |
| Complete a path with Tab | 23 | 2.81 | 8.16× | 26.5 | 4.09 |
| Force a fresh read with F5 | 61.1 | 28.8 | 2.12× | 91.6 | 35.4 |

This sequence exercises selection, navigation, filtering, the command palette, tabs, splits, hidden entries, the preview, sorting and completion. The individual rows above are selected parts of the sequence. The 67-action sequence finished faster in 30 of 30 pairs. The median of the individual speedups was 5.47× when 0.1.1 ran first and 5.48× when 0.2.0 ran first. Including a snapshot of the recent folder gave Back a higher median cost. Back improved in 0 of 30 pairs. It benefits a later Forward only if the watch and directory identity still match.

## Filesystem and model probes

| Task | 0.1.1 | 0.2.0 | Speedup | Old p95 | New p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Enumerate 100,000 entries, names only | 19.8 | 17.7 | 1.12× | 28.1 | 22.6 |
| Natural ordering, 100,000 unsorted names | 36.3 | 4.95 | 7.35× | 49.9 | 6.41 |
| Order 100,000 names with long shared prefixes | 126 | 13.4 | 9.37× | 169 | 21.3 |
| Order 100,000 Unicode names | 114 | 15.5 | 7.36× | 154 | 22.6 |
| Order 50,000 media files by size | 25.2 | 0.809 | 31.12× | 29.8 | 1.22 |
| Order 50,000 media files by type | 52.9 | 1.94 | 27.3× | 76.3 | 3.04 |
| Order 50,000 media files by time | 22.1 | 0.937 | 23.56× | 24.7 | 1.39 |
| Return to the natural name index, 50,000 entries | 18.9 | 0.2 | 94.35× | 23.5 | 0.376 |
| Recursive search, 1,536 matches | 33.3 | 13.3 | 2.51× | 43.2 | 14.1 |
| Recursive search, no matches | 30 | 12.4 | 2.42× | 42.5 | 13.1 |
| Create an empty file | 0.365 | 0.383 | 0.95× | 0.467 | 0.529 |
| Create a folder | 0.324 | 0.306 | 1.06× | 0.364 | 0.37 |
| Rename a file | 0.508 | 0.466 | 1.09× | 1.64 | 0.588 |
| Undo a rename | 0.44 | 0.429 | 1.02× | 0.571 | 0.551 |
| Read 100 text previews | 11.5 | 11.6 | 0.99× | 13.2 | 14.7 |
| Read 25 folder previews | 2.91 | 2.17 | 1.34× | 4.28 | 2.91 |
| Copy 96 files of 4 KiB each | 61.7 | 34.3 | 1.8× | 69.8 | 37.3 |
| Copy 96 files across a folder tree | 61.1 | 35.4 | 1.73× | 66.2 | 39.6 |
| Copy one 32 MiB file | 7.38 | 7.24 | 1.02× | 8.27 | 8.05 |
| Copy with 1,000 occupied names | 28.1 | 1.45 | 19.37× | 36.1 | 1.75 |
| Move 96 files on one volume | 45.4 | 46.2 | 0.98× | 51.2 | 50.4 |
| Undo those 96 moves | 45.5 | 45.3 | 1× | 52.6 | 50.3 |

The name workloads isolate enumeration from ordering. Returning to name order reuses the order created at enumeration. It does not sort the same names again. The metadata sorts use 50,000 encoded media files with differing sizes and modification times. The recursive search visits 32,768 files across 273 directories. File operations run on a disposable tree on one volume. The 1,000-name case is a single copy into a folder where the original name and the first 999 alternatives already exist. The batch of small files copied faster in 24 of 24 pairs. Single-file throughput and moves on the same volume showed little change.

## When another application edits a folder

This test ran the editor and the file explorer in separate processes. The writer timed each change until it received confirmation of a new rendered frame and a GPU readback showing the expected directory state. The times include the file operation, notification, refresh, rendering, readback and reply through a pipe. The explorer stayed on the same row in a 1200 × 750 window.

| Time to updated listing (ms) | 1,000 files · 0.1.1 | 1,000 files · 0.2.0 | Speedup | 50,000 files · 0.1.1 | 50,000 files · 0.2.0 | Speedup |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| All edits, median | 195 | 5.79 | 33.76× | 216 | 14.8 | 14.62× |
| All edits, p95 | 379 | 28.8 | 13.13× | 440 | 61.1 | 7.2× |
| Create an empty file | 227 | 3.61 | 63.01× | 256 | 13.1 | 19.5× |
| Write 4 KiB | 192 | 4.68 | 40.96× | 206 | 13 | 15.8× |
| Replace with 8 KiB via a temporary file | 242 | 4.71 | 51.4× | 254 | 25.8 | 9.87× |
| Rename | 199 | 4.9 | 40.56× | 234 | 13.6 | 17.14× |
| Create 64 neighboring files | 255 | 27.7 | 9.23× | 285 | 59.2 | 4.81× |
| Remove those 64 files | 160 | 23.9 | 6.7× | 194 | 28.5 | 6.8× |
| Delete the test file | 175 | 4.65 | 37.55× | 226 | 13.4 | 16.93× |

Each version ran six processes per folder size. A process observed 28 changes in four cycles. The writer waited 240–829 ms after each acknowledgement to vary the timing relative to the old polling loop. Each pair used the same sequence of delays. The figures are medians across the six processes. Each process contributed its own median and p95 across 28 changes, and its own median across four examples of each change. The explorer checked the selected name, folder size and the new file’s name and size before acknowledging a frame. In the 64-file case it also checked the first and last new names. The median time the writer itself spent on the filesystem for the 1,000-file tests was 0.592 ms → 0.629 ms.

Both sizes improved by more than 10× in all six pairs when comparing the median of 28 changes in each process. These are isolated edits and short batches. The app can group multiple changes during a sustained build. The timing figures apply to local NTFS storage. A share without notifications still uses manual or focus-triggered refreshes.

## How long until thumbnails appear?

The mixed library contains 11.69 GiB of encoded data across 40,000 JPEGs, 7,000 PNGs, 2,500 WebPs and 500 H.264 MP4s. All 50,000 file hashes are distinct. Of the JPEGs, 1,500 have 3840 × 2160 pixels and 500 have 4032 × 3024, including portrait variants. The MP4s here use 640 × 360. Subsets preserve the initial files to isolate the effect of directory size. The HD library contains 20,000 distinct one-second 1280 × 720 H.264 clips totaling 3.37 GiB. The UHD video and PNG inputs are 3840 × 2160. The folders of 64 and 1,000 UHD clips start with the same sequence. The larger one contains 1.12 GiB of video. In the 1,000-clip folder, each of 120 scroll inputs reaches a new row at the default window size. A 4K window reaches the last row after 13 inputs. Later inputs still exercise rendering while decoders fill the final screen. The camera set alternates between 4032 × 3024 and 6000 × 4000 synthetic JPEGs, with both orientations. A separate set contains 55 real NASA photographs. The generated clips are one-second test patterns. Longer, noisier footage, different codecs and videos with long black introductions can take more work.

The first picture can arrive slightly later when more workers start together. The table shows both time to the first image and time to the first **complete** view. The default 1200 × 750 window shows 48 tiles alongside the inspector. At 3840 × 2160 it shows 675. The last row is a stress case with 675 separate 4K videos in a 4K window. The grid requests just the visible area and a bounded lookahead. Switching to details and immediately back took 1.21 ms for the mixed library, without decoding the tiles again.

| Folder | First image 0.1.1 → 0.2.0 | Full 0.1.1 | Full 0.2.0 | Full speedup | Full p95 0.1.1 → 0.2.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 100 mixed files | 8.44 → 9.56 | 62.8 | 61.4 | 1.02× | 64.6 → 78.5 |
| 1,000 mixed files | 7.95 → 9.34 | 62.8 | 61.2 | 1.03× | 84.3 → 69.7 |
| 10,000 mixed files | 7.97 → 9.45 | 62.8 | 61.9 | 1.01× | 67.1 → 130 |
| 50,000 mixed files | 15.5 → 13.4 | 73.7 | 70.4 | 1.05× | 95.3 → 79 |
| 50,000 mixed files, including launch | 278 → 286 | 333 | 287 | 1.16× | 393 → 320 |
| 50,000 mixed files, 675 tiles at 4K | 53.5 → 32.2 | 539 | 248 | 2.17× | 564 → 263 |
| 12 and 24 MP camera JPEGs | 22.4 → 25.8 | 208 | 151 | 1.38× | 219 → 161 |
| 55 NASA library photographs | 11.3 → 10.7 | 73.7 | 66.7 | 1.1× | 76.6 → 71.3 |
| 3,840 × 2,160 PNGs | 23.9 → 23.3 | 230 | 73.6 | 3.13× | 267 → 80.1 |
| 500 short 360p clips | 53.2 → 56.6 | 117 | 100 | 1.16× | 134 → 121 |
| 20,000 HD video clips | 55.7 → 60.7 | 153 | 108 | 1.42× | 180 → 121 |
| 64 UHD video clips | 93.3 → 94.1 | 633 | 374 | 1.69× | 675 → 402 |
| 1,000 UHD video clips | 83.7 → 87.9 | 572 | 354 | 1.62× | 618 → 399 |
| 1,000 UHD clips, 675 tiles at 4K | 92.8 → 98.5 | 7,552 | 4,180 | 1.81× | 7,612 → 4,222 |

### Waiting for the last few tiles

These separate diagnostic runs read back a frame whenever it crosses one or more milestones. Each pair is 0.1.1 → 0.2.0 in milliseconds. The thresholds use the final viewport size, rounded up to whole tiles. The last column also requires the complete directory order. The extra readbacks add work, so use the stock timings above for absolute performance.

| Library | 25% | 50% | 75% | 90% | 100% |
| --- | ---: | ---: | ---: | ---: | ---: |
| 50,000 mixed files | 24.8 → 23.7 | 30.3 → 28 | 39.1 → 29.2 | 41.1 → 31.1 | 67.6 → 63.8 |
| 50,000 mixed files at 4K | 166.7 → 110 | 269.1 → 144.8 | 380.2 → 176.2 | 446 → 202.7 | 492.3 → 225.8 |
| Camera JPEGs | 64.7 → 52.1 | 108.9 → 84.4 | 148.4 → 107.9 | 178.2 → 127.7 | 199.9 → 140.5 |
| UHD PNGs | 62.7 → 25.9 | 114.6 → 40.7 | 164.3 → 54 | 198.3 → 68.2 | 210.9 → 68.2 |
| NASA photographs | 26.3 → 36.5 | 29.5 → 43.7 | 51.6 → 50.6 | 69.7 → 52.8 | 72.1 → 60.9 |
| HD clips | 83.9 → 72.5 | 104.3 → 82.3 | 124.3 → 91.8 | 141.9 → 97.2 | 148.6 → 103 |
| UHD clips | 185.4 → 158.2 | 312.4 → 216.9 | 442.5 → 296.9 | 536.1 → 344.6 | 572.4 → 349 |
| 675 UHD clips at 4K | 1,955 → 1,109.2 | 3,873.7 → 2,132.6 | 5,782.4 → 3,155.8 | 6,925.6 → 3,750.7 | 7,690.1 → 4,125.3 |

### Every page rendered

A page advances only after every visible cell is ready. Times include enumeration, ordering, decode, drawing and readback. The rate counts each distinct input once. All measured walks completed without a missing cell or fallback icon. Each pair is 0.1.1 → 0.2.0. Peak working set includes the application, decoder buffers, native windows and graphics allocations visible to the process.

| Files | Seconds | Speedup | Files/s | Peak MiB |
| --- | ---: | ---: | ---: | ---: |
| 50,000 mixed files | 43.08 → 22.18 | 1.94× | 1,161 → 2,255 | 230 → 219 |
| 20,000 HD clips | 36.99 → 13.16 | 2.81× | 541 → 1,519 | 218 → 223 |
| 10,000 mixed files | 8.19 → 4.04 | 2.03× | 1,221 → 2,477 | 222 → 208 |
| 1,000 mixed files | 0.806 → 0.439 | 1.84× | 1,241 → 2,277 | 191 → 183 |
| 500 short 360p clips | 0.656 → 0.365 | 1.79× | 763 → 1,368 | 183 → 167 |
| 128 camera JPEGs | 0.493 → 0.349 | 1.41× | 260 → 367 | 155 → 162 |
| 64 UHD PNGs | 0.266 → 0.088 | 3.03× | 241 → 731 | 279 → 124 |
| 64 UHD clips | 0.741 → 0.441 | 1.68× | 86 → 145 | 344 → 467 |
| 1,000 UHD clips | 11.15 → 5.93 | 1.88× | 90 → 169 | 400 → 481 |
| 55 NASA photographs | 0.098 → 0.087 | 1.12× | 564 → 631 | 138 → 140 |

The mixed library took 43.1 s → 22.2 s over 1,042 pages. Median throughput reached 2,255 files/s. It kept 512 cache slots at the end. Retained CPU tile pixels changed from 30.3 to 7.6 MiB. The ordinary 120-input mixed scroll used a peak working set of 205.9 → 182.1 MiB. A smaller tile cache can coexist with more simultaneous decodes. Peak working set while rendering and scrolling the 675-video stress case changed from 440.8 to 561.2 MiB. The [video concurrency limits](#what-changed) depend on available memory.

### Scrolling through partly loaded tiles

A fast frame can have empty tiles. We counted how many visible positions had a thumbnail at each of 120 inputs, then again before the next input. Each row gives the median of those per-run fractions. “Paced” sets a 16 ms minimum between inputs. Actual intervals include rendering, event processing and timer scheduling. The unpaced test sends the next input immediately, so both counts come from the same frame. The paced runs allow work to continue between inputs. Different achieved input rates also change how many tiles can fill in time. The last column measures from the final input to the first complete grid check at or after the 120th sampling interval. For paced runs it includes the final wait, even if the grid filled earlier. Each pair is 0.1.1 → 0.2.0.

| Input pattern | Mean interval | Visible at input | Before next | Final fill |
| --- | ---: | ---: | ---: | ---: |
| Mixed, unpaced | 2.2 ms → 2.5 ms | 7.73% → 79.53% | 7.73% → 79.53% | 42.9 ms → 15.4 ms |
| Mixed, paced | 26.5 ms → 25.9 ms | 99.59% → 99.78% | 99.95% → 99.99% | 32.2 ms → 28.5 ms |
| Mixed at 4K, unpaced | 11.3 ms → 8.5 ms | 16.93% → 94.93% | 16.93% → 94.93% | 454.9 ms → 8.4 ms |
| Mixed at 4K, paced | 17.7 ms → 21 ms | 69.38% → 99.82% | 72.72% → 99.99% | 298.9 ms → 21 ms |
| HD videos, unpaced | 1.7 ms → 1.8 ms | 3.84% → 5.46% | 3.84% → 5.46% | 100.8 ms → 69.4 ms |
| HD videos, paced | 21.8 ms → 21.9 ms | 95.92% → 93.21% | 99.97% → 99.83% | 22.4 ms → 20.3 ms |
| UHD videos, unpaced | 1.8 ms → 1.8 ms | 3.75% → 3.75% | 3.75% → 3.75% | 571 ms → 356.9 ms |
| UHD videos, paced | 21.1 ms → 20.8 ms | 4.85% → 50.96% | 5.2% → 56.88% | 564.8 ms → 209.8 ms |

On the mixed 4K grid, the unpaced probe in 0.2.0 completed 3,966 decodes during the trial, compared with 2,704 on 0.1.1. Discarded results changed from 45.5 to 0. Keeping the visible rows filled uses additional worker time.

In the unmodified Windows builds, frame p95 for the unpaced mixed grid changed from 6.15 ms to 5.77 ms. The time to fill after the last input changed from 22.8 ms to 12.4 ms. In the 675-video stress case, frame p95 changed from 16.1 ms to 14.7 ms and the median count of frames over 16.67 ms changed from 4 to 1. High-speed video scrolling still outruns the decoders. Compare frame times with the coverage and the time it takes for the view to settle.

### Repeat measurements

The background load on this PC varied during the comparison. To check how much the result depended on the particular run, we repeated all 14 cases in the thumbnail and folder-size groups with the same two executables. The second pass used 512 measured processes and 28 warm-ups. It ran separately, after the first comparison. These samples do not enter any of the original medians.

In the ordinary 48-tile mixed view, filling the screen after the last scroll input took 22.85 → 12.40 ms in the original comparison and 43.01 → 16.60 ms in the repeat. Version 0.2.0 finished sooner in 39 of 40 pairs. The time per frame and memory use were less consistent. All 20 original pairs favored 0.2.0 for frame p95 and all 20 repeat pairs favored 0.1.1. Peak working set was 205.88 → 182.08 MiB in the original comparison and 163.33 → 189.92 MiB in the repeat. These runs do not establish which background task or scheduling change caused the difference.

Each cell shows 0.1.1 → 0.2.0. “Complete” is time to draw every visible tile. Frame p95 is the median across runs of each run’s 95th percentile over 120 rapid scroll inputs. Expand a row marked ↻ in the offline report to see both sets of pairs on one scale. Their separate raw data and summaries are in `raw/`, `summary.csv` and `repeat/`.

| Case | First run, complete (ms) | Repeat, complete (ms) | First run, frame p95 (ms) | Repeat, frame p95 (ms) |
| --- | ---: | ---: | ---: | ---: |
| 100 files | 62.8 → 61.4 | 64.0 → 62.8 | 2.56 → 2.00 | 2.70 → 2.35 |
| 1,000 files | 62.8 → 61.2 | 62.4 → 63.2 | 3.19 → 3.83 | 3.19 → 3.99 |
| 10,000 files | 62.8 → 61.9 | 62.8 → 64.4 | 3.19 → 3.95 | 3.49 → 4.26 |
| 50,000 files | 73.7 → 70.4 | 67.4 → 64.8 | 6.15 → 5.77 | 3.09 → 3.75 |
| 50,000 at launch | 332.9 → 287.0 | 315.2 → 266.6 | 6.18 → 5.86 | 3.16 → 3.90 |
| 50,000 at 4K | 539.3 → 248.4 | 496.0 → 229.7 | 18.1 → 16.6 | 15.6 → 13.7 |
| Camera JPEGs | 208.3 → 151.1 | 197.9 → 143.5 | 4.33 → 4.49 | 2.49 → 2.45 |
| NASA photographs | 73.7 → 66.7 | 72.1 → 63.9 | 2.76 → 2.82 | 2.13 → 2.09 |
| UHD PNGs | 230.4 → 73.6 | 212.9 → 67.5 | 3.21 → 2.96 | 1.79 → 1.46 |
| 360p clips | 116.9 → 100.4 | 113.9 → 94.8 | 4.02 → 4.68 | 3.13 → 3.32 |
| HD clips | 152.7 → 107.6 | 150.4 → 104.2 | 3.46 → 4.61 | 2.85 → 3.57 |
| 64 UHD clips | 632.6 → 373.9 | 576.6 → 372.4 | 3.67 → 3.66 | 2.78 → 2.80 |
| 1,000 UHD clips | 571.8 → 353.8 | 593.2 → 367.4 | 2.65 → 3.28 | 2.95 → 3.34 |
| Software renderer | 164.5 → 121.0 | 166.2 → 121.9 | 19.3 → 18.8 | 20.5 → 19.3 |

### Memory and CPU during media browsing

These numbers cover the entire process for each trial, including startup. Unless marked as a full walk, a trial includes the first view, a round trip through details and 120 scroll inputs. The working set includes resident pages. Private memory is committed to this process. CPU seconds sum work across all threads. They can exceed elapsed time. The sampler reads counters every 20 ms, or every 100 ms on a full walk. Short-lived peaks can go unobserved between samples. Each pair is 0.1.1 → 0.2.0.

| Trial | Peak working set (MiB) | Max sampled private (MiB) | Max sampled handles | CPU seconds |
| --- | ---: | ---: | ---: | ---: |
| Mixed, 48 tiles | 206 → 182 | 307 → 293 | 735 → 710 | 4.09 → 3.2 |
| Mixed, 675 tiles | 318 → 272 | 526 → 409 | 739 → 742 | 14.73 → 15.39 |
| Camera JPEGs | 154 → 161 | 253 → 268 | 510 → 504 | 3.89 → 4.24 |
| NASA photographs | 139 → 140 | 243 → 244 | 510 → 501 | 1 → 1.05 |
| UHD PNGs | 273 → 126 | 380 → 229 | 504 → 510 | 1.58 → 1.3 |
| HD videos | 169 → 194 | 263 → 293 | 866 → 1,092 | 2.12 → 2.98 |
| 64 UHD videos, 48 tiles | 358 → 475 | 467 → 631 | 877 → 1,089 | 3.35 → 3.69 |
| 1,000 UHD videos, 48 tiles | 364 → 486 | 487 → 646 | 886 → 1,093 | 6.08 → 7.96 |
| UHD videos, 675 tiles | 441 → 561 | 701 → 738 | 884 → 1,109 | 47.02 → 50.64 |
| Mixed, full walk | 230 → 219 | 328 → 328 | 742 → 737 | 236.77 → 176.73 |
| HD videos, full walk | 218 → 223 | 312 → 332 | 870 → 1,193 | 146.83 → 150.11 |
| UHD videos, full walk | 400 → 481 | 514 → 656 | 878 → 1,099 | 44.47 → 48.97 |

These costs depend on the files in the window and the number of active workers. Decoding more videos at once uses extra memory. In the 64-clip UHD case, Harepath needed 633 → 374 ms to draw the first 48 thumbnails. Peak working set rose from 358 to 475 MiB. Large PNGs need less scratch space because Windows can reduce them during decoding.

## Keeping one window open

A separate test used one continuous process per build. Each process ran 128 rounds. Each round returned to the 100,000-entry pane after the 67 commands and a visit to a media folder in a second tab. The media step rendered four consecutive pages, jumped to a different position in the folder, scrolled 24 times, switched to details and back, and closed the tab. There were 96 visits to the mixed library, 24 to the HD videos and eight to the UHD videos.

The 0.2.0 process completed 12,931 frame readbacks and 58,991 thumbnail decodes. The decoded cache was limited to 512 entries at this window size. The tests checked the active path, pane and selection state, each scroll position, complete screens at each stop and zero decoder failures. The keyboard duration here includes the time between actions. The active duration also includes the media visit and the return to the original pane. Neither includes the inter-round pause.

The table compares two complete blocks of 16 rounds, after allowing one block for initialization. It uses medians of point samples collected back in the list. Memory or handles used during a decode can be higher. These observations cover this session only. Expand **Long sessions** in the HTML report for the full history and use `sessions/` in the archive for the raw readings.

| Measure | 0.1.1 rounds 17–32 | 0.1.1 rounds 113–128 | 0.2.0 rounds 17–32 | 0.2.0 rounds 113–128 |
| --- | ---: | ---: | ---: | ---: |
| Working set (MiB) | 234.6 | 242.5 | 225.2 | 232.2 |
| Private memory (MiB) | 333.9 | 341.5 | 331.7 | 339.6 |
| Cached thumbnail pixels (MiB) | 31.4 | 31.3 | 7.7 | 7.7 |
| Dedicated GPU memory (MiB) | 43.1 | 43.1 | 38.6 | 38.6 |
| Shared GPU memory (MiB) | 41.3 | 41.3 | 41.3 | 41.3 |
| Open handles | 734 | 732 | 785 | 783 |
| Threads | 36 | 32 | 52 | 48 |
| 67 keyboard actions (ms) | 819 | 823 | 170.3 | 166.2 |
| Active time per round (ms) | 1,295 | 1,300.5 | 531.1 | 513.8 |

## Windows application and shortcut icons

The [icon test](https://github.com/Mohatje/harepath/blob/v0.2.0/tests/icon_library.py) opens 2,025 distinct paths in Tiles, with one warm-up and 11 measured processes at each size. The test creates 675 hard links to a local copy of Harepath, 675 to a shortcut pointing to that copy and 675 to the ICO file. This exercises per-path resource extraction, shortcut badges and rendering. The underlying data fits in the filesystem cache. Loading unrelated binaries on a slow disk can take longer. These measurements are for 0.2.0 only.

| Window | Visible icons | First icon | First complete view | All 2,025 paths |
| --- | ---: | ---: | ---: | ---: |
| 1200 × 750 | 48 | 9.96 ms | 99.11 ms | 1,658.51 ms |
| 3840 × 2160 | 675 | 52.5 ms | 413.2 ms | 1,572.63 ms |

No path required a fallback icon. The archive includes every timing and coverage count in `windows-icons.csv`. Separate pixel tests check the application artwork and blue shortcut badge in six layouts.

## Jump and highlight names

With Vim keys enabled, `;` waits for one letter. In a folder with 100,000 files, `;t` skips 87,500 names to reach the first one starting with `t`. The probe returns to the top, types `/test`, accepts the highlights and steps through them. All 100,000 rows must stay in the list throughout. Each reading covers one input through drawing and reading back the resulting frame. It excludes physical keyboard and monitor latency.

| Key in the Windows app | Median | p95 |
| --- | ---: | ---: |
| Arm the jump with `;` | 1.05 ms | 1.90 ms |
| Jump to the first `test-` name with `t` | 1.59 ms | 2.38 ms |
| Start find with `/` | 1.04 ms | 1.99 ms |
| Type `t` | 1.82 ms | 2.32 ms |
| Type `e` to reach 12,500 matches | 2.17 ms | 2.75 ms |
| Type `s` | 1.16 ms | 2.00 ms |
| Type the final `t` | 1.13 ms | 1.38 ms |
| Accept highlights with Enter | 1.09 ms | 1.75 ms |
| Next with `n` | 1.06 ms | 1.86 ms |
| Previous with `N` | 1.08 ms | 1.94 ms |
| Clear highlights with Esc | 1.15 ms | 1.65 ms |

A separate in-memory test places the only `Z` name last, makes every name match `t`, then narrows to about one eighth of the names with `est`. The last column averages the cost per key over 500 pairs of next and previous commands per round. After accepting the query, either direction uses the saved matches. These medians exclude disk access and rendering.

| Names | `;z` | `/t` | `est` and Enter | One `n` or `N` |
| ---: | ---: | ---: | ---: | ---: |
| 1,000 | 7.8 µs | 7.9 µs | 21.5 µs | 62 ns |
| 100,000 | 0.37 ms | 0.81 ms | 2.04 ms | 67 ns |
| 1,000,000 | 3.81 ms | 7.14 ms | 20.79 ms | 69 ns |

Both [window](https://github.com/Mohatje/harepath/blob/v0.2.0/tests/find_probe.blood) and [in-memory](https://github.com/Mohatje/harepath/blob/v0.2.0/tests/names_probe.blood) tests check where the cursor lands. Each uses 2 warm-ups and 31 measured rounds. The archive includes all 825 samples in `keyboard.csv`. These actions are new in 0.2.0 and are separate from the paired comparison.

## How we tested

These are local Windows measurements. The machine ran Windows 11 Pro x64 build 26300 on a Ryzen 7 7800X3D, 64 GB RAM, GeForce RTX 3090 and a local WD Black SN770 NVMe drive with NTFS. Harepath used Blood 0.0.22, 16 logical workers and hardware Direct3D 12 unless labeled WARP. Each trial starts a fresh process. Harepath has no persistent thumbnail store. Windows can reuse cached file data. Other desktop software was running during the experiment. We did not flush the OS cache, simulate a cold boot, use a network drive, or measure time to monitor scanout. The shorter workloads on hosted Windows, Linux and macOS runners appear separately under Verification.

We ran the same workload on both versions back to back, reversing their order on the next pair. The report excludes an initial warm-up pair in every suite except idle, external edits and the full libraries. It divides the old median by the new median for elapsed times. There is no combined speed score. The p95 is the nearest-rank 95th percentile of runs. With five full walks per version the p95 is just the longest run. Small differences can reflect scheduling, disk cache, antivirus, thermal behavior or other activity. Use the individual pairs to see how consistent a change was. The workload size and background load vary by case. Compare builds within each row. Times from separate probes can differ even when they exercise similar actions. Unless explicitly labeled as a launch, thumbnail timings measure navigation in an initialized window.

- **Unmodified applications.** The 0.1.1 Windows release and the [0.2.0 CI candidate](https://github.com/Mohatje/harepath/actions/runs/51765593864) ran 24 pairs for each desktop test, five for idle, 20 per media test, 12 per size subset, seven for smaller page walks and the two 1,000-clip UHD stress tests, and five per full library. The candidate used Clang 20.1.8 on GitHub Actions. The tag adds documentation, the icon workload, the second-run report controls and results. The application sources are unchanged. The report records both executable hashes. The 0.1.1 Windows executable is 3,847,168 bytes (3.67 MiB). The candidate is 3,785,216 bytes (3.61 MiB), about 1.6% smaller. The size of an installer or ZIP also includes documentation and third-party notices.
- **Instrumented builds.** We built temporary copies of [0.1.1](https://github.com/Mohatje/harepath/tree/5e1bedb36e8d269c5d9988ee587bfdcd32864b81) and [the new app code](https://github.com/Mohatje/harepath/tree/4b2a4dfd30eb4a962464d6891a2c4d3649fcd7aa) with the same local Clang 21.1.8. The probes add timing and checks for internal operations, the 67-action sequence, external edits, scroll coverage and the time to fill each grid. They run 30 pairs for model and rendered actions, 24 for file operations, six for external edits, 12 or 10 for motion and 20 per library for the eight time-to-fill tests. The probes and data generators never ship in the app.
- **Timing boundaries.** Launch begins in the application, before configuration. Timed runs skip saved preferences and use fixed dimensions. Navigation begins after opening the initial window and reading back a frame. The first and complete views require synchronous frame readback. The 67 actions include compound commands such as `50001G`. Both builds use `f` to filter in that sequence. The shorter built-in navigation test uses `/test` on 0.1.1 and `ftest` on 0.2.0. Both narrow the list to the same filenames. The new highlighting search is timed separately. Each action waits for pending operations and a readback. The total excludes time between actions. The recorded file timings exclude fixture preparation and post-run content verification. Writes can be buffered by Windows.
- **Checks.** Scans check counts, matching rows and ordering. The keyboard trace checks the cursor, selected range, queries, tabs, pane count and completion choices. File tests compare text and byte contents after copies, moves and undo, check the 32 MiB file by SHA-256, and confirm none of 1,000 occupied names changed. Each scroll has 120 samples. The walk checks for gaps between successive pages, waits until all visible cells are drawn, and counts files once even on overlapping pages. Coverage here means Harepath recorded a drawn tile. Separate image tests check the actual pixels.

## What changed

**Names and selections.** Narrowing a filter reuses the visible rows while hidden-file visibility stays unchanged. For short queries on short names, Harepath checks the first candidate byte before falling back to the full substring routine. The tests compare the results with Blood’s substring search across repeated prefixes and multibyte names. Marking a large range reserves space once. A selection containing every visible row can use the current display order directly.

**Directory order.** New listings have one natural order. A compact key records folder status and a prefix that respects numeric runs and leading zeroes. Large groups partition by the next differing byte. Shared prefixes can be skipped only at a safe boundary. Ambiguous ties still use the full comparator. Already ordered lists avoid the allocation. Changing columns now sorts a small index of the selected column while the pane stays visible. Reversing order keeps folders first and preserves marks. Extending a filter considers only surviving rows.

**Revisiting a folder.** The app can reuse one recent listing of 2,048–125,000 entries for up to 20 seconds. The directory needs a live watch and an unchanged identity. Notifications, focus changes, stale history, a transfer or an unsupported watch cause a fresh read. This shortcut is disabled on macOS. A new pane, tab or completion can also use a clean watched listing. **F5** always requests fresh data. Reuse speeds are specific to those conditions.

**External edits.** A change can wake an idle window immediately. On Linux and macOS the [Blood window](https://github.com/anomalyco/blood/blob/v0.0.22/pkg/ui/window/shell.blood) can listen to the local directory’s notification descriptor. Windows uses a [thread pool wait](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-setthreadpoolwait) on a local change notification. A queued event can arrive after a tab switch, so Harepath rechecks the current directory handles. It [drains outstanding callbacks](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-closethreadpoolwait) before closing a Windows notification. The first change and one immediate follow-up can both trigger a check, which helps when an editor writes a temporary file before renaming it. During a burst, the gap between checks then grows from 12 ms to 32 ms for up to 4,096 entries or to 180 ms for larger views. After a 220 ms break the next event can start a new burst. Regular polling remains as a fallback. Only local Windows edits were timed. The macOS directory monitor can miss in-place file writes. Use **F5** for an explicit refresh.

**Local work.** On Windows, Harepath requests directory entries in 56 KiB batches where supported. ASCII names copy directly. Other names use UTF-8 conversion. The tests compare the names and metadata of 1,439 entries, plus listings with one fewer file than a batch, an exact batch and one file beyond it. Recursive search reads up to six sibling directories concurrently, in batches of 1,024 entries each, and merges results in breadth-first order. Sibling file copies can overlap up to six eligible files of 4 MiB or less. Copy destinations still require exclusive creation. Moves and overlapping selections use the serial path. After repeated name collisions Harepath reads the occupied names instead of issuing a separate lookup for every suffix.

**Media.** The grid normally requests visible files first, followed by one extra row in either direction. A watched, unsplit grid can prepare another page after two successive page turns in one direction. If the preceding screen was complete and the page turns were under 100 ms apart, it can look up to two pages ahead, capped at 96 items. The most expensive requests on those extra pages move ahead of cheaper ones but stay behind visible files. For smaller, repeated wheel steps through photos, it can prepare three rows in the direction of travel. Reversing restores the one-row margin.

**Drawing.** File icons share a drawing surface in groups of up to 28. Each tile still has its own click target. Measuring a missing label during layout can make Blood retry the entire draw. Harepath measures filenames at the current column width when planning the screen, including room for the check mark. It keeps a bounded set of captions and clears them when the width or backing scale changes. Long names keep the beginning and the extension.

**Scrolling through video.** A video may take several scroll events to decode. If more than a fifth of the previous view was still pending and at least half the new thumbnails are videos, short wheel steps favor the incoming edge. For 35 ms, the queue targets at most eight outstanding requests so less work arrives after its row scrolls away. In a watched folder, after two such steps in the same direction less than 55 ms apart, up to eight files from the third row ahead get a head start. Reversing resets that prediction. The optimization applies to single grids of at most 256 cells with at least four rows. Larger video grids and jumps keep their usual scheduling. For short steps through a large mixed grid, up to one quarter of outstanding requests can leave the viewport without cancelling the rest. The cache accepts only results still wanted under the same path and file version.

**Thumbnail storage.** At 1× a tile has a 96 × 56 pixel image area. Higher display scales retain 192 × 112 pixels. Gallery doubles those dimensions. As you scroll, Harepath can carry forward a fully painted row and its cache entries when the listing, order, size and refresh state still match. Reordering or refreshing forces a new check. The CPU cache normally keeps up to 512 entries. The large gallery at high display scale uses a 128-entry target. If a view plus its lookahead needs more entries than that target, the cache grows to fit it. It shrinks again with the next smaller grid. Windows app icons share the queue and cache. There is no background importer or disk thumbnail database.

Windows JPEG and PNG thumbnails reuse the Windows Imaging Component factory and reduce to the target dimensions during decoding. Higher-quality area scaling passed the fine-line tests. A faster linear option lost detail in those patterns. The thread budget scales to 13 thumbnail readers, with separate bounds for expensive conversions and video. With at least 16 runtime threads, a starting window large enough to hold more than 256 standard tiles gets a 14th reader. A fixed 14 helped the 4K burst test but slowed the 10,000-file walkthrough. Running 15 increased the time to finish scrolling. Harepath keeps the first visible file at the front of the queue and moves the first clip up to at least second place. It keeps the rest of the first 12 tiles in that order before bringing large files forward in the remaining visible area. On Windows with at least eight readers, a cold grid of four or more files that starts with two clips initially allows eight outstanding requests. The first video result lifts that limit, including if decoding failed. Normally at most 20 jobs can be outstanding. With a wide margin and at least eight readers, the queue can grow to 64. Increasing worker counts further slowed some photo passes and left less CPU time for the window.

The [Windows H.264 decoder](https://learn.microsoft.com/en-us/windows/win32/medfound/h-264-video-decoder) can return a two-dimensional NV12 surface. Harepath tries a [read-only lock](https://learn.microsoft.com/en-us/windows/win32/api/mfobjects/nf-mfobjects-imf2dbuffer2-lock2dsize) and samples the original planes directly. If it cannot prove the plane offsets and buffer bounds, it falls back to the contiguous buffer. In a separate local check, comparison with the older lock produced matching RGBA bytes at four sizes for each of 31 clips. Some inputs were portrait or had padded frame dimensions.

Earlier requests get the next available video decoder. The Windows worker pool shares 24 reservation units. Each request uses a share based on resolution and [available physical memory](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/ns-sysinfoapi-memorystatusex). A request keeps its original reservation until the decoder releases its frames. These are limits for one resolution at a time. Fewer worker threads lower the actual parallelism. Individual codecs can allocate different amounts of RAM within these limits.

| Available memory | Up to 720p | Above 720p through 2.1 MP | Above 2.1 MP |
| --- | ---: | ---: | ---: |
| Below 2 GiB | 4 | 4 | 2 |
| 2 to under 6 GiB | 8 | 8 | 4 |
| 6 to under 12 GiB | 12 | 8 | 6 |
| At least 12 GiB | 12 | 8 | 8 |

The benchmark PC had ample free memory. We exercised the other limits with unit tests. Performance on a memory-constrained machine may differ.

## Media support

- Blood handles JPEG, PNG, GIF stills, BMP, WebP, QOI and PPM. Standard stills are limited to 24 MiB, 32,000,000 pixels for JPEG or 12,582,912 pixels for other formats, and 32,768 pixels per side. The JPEG path applies EXIF orientation. Linked files, offline placeholders and unsupported or oversized inputs can remain icons. Harepath keys the session cache by path, metadata and refresh generation. Use **F5** if an editor preserved the size and modification time.
- Windows uses Media Foundation for local H.264 in MP4, M4V and MOV. A black opening frame can trigger a second seek. Installed thumbnail providers determine coverage for other video formats and TIFF, HEIF, AVIF or camera RAW. The Windows platform preview path is limited to fixed or removable local volumes. Use a dedicated viewer to judge color.
- Linux can load the Ubuntu 24.04 FFmpeg library versions in-process. Without those libraries unsupported clips stay icons. The adapter limits reads to 16 MiB and 96 packets. The direct Windows and Linux paths limit video dimensions to 4,096 pixels per side and 4,096 × 2,304 total pixels.
- On Apple silicon, ImageIO and AVFoundation provide system previews. Windows timings and decoder coverage do not transfer to the other platforms.

## Verification

All 88 Blood tests passed on Windows x64, Linux x64 and macOS arm64. On Windows we also ran them with guard checks, AddressSanitizer and UndefinedBehaviorSanitizer. Ten native Windows checks passed in both regular and AddressSanitizer runs. They cover shell integration, clipboard exchange, file identity, directory enumeration, directory change notifications, window framing, executable and shortcut icons, recycling, decoder scheduling and launching.

A separate Windows test ran 6,400 cycles in one window with a 1,024-entry listing. Each cycle exercised selection, fields, filtering, tabs, a split pane, view changes and a return to the original selection. All 6,400 frame readbacks completed. This test is in `tests/session.blood`. The 128-round media sessions above use live directories and separate instrumentation.

The [build workflow](https://github.com/Mohatje/harepath/blob/v0.2.0/.github/workflows/build.yml) runs on Windows x64, Ubuntu x64 and macOS on Apple silicon. It checks generated inputs, actual rendered pixels, compact and narrow layouts, a 750-tile 4K grid, ordering, rotation, damaged images and the integrity of benchmark counters. Each platform also produces 25 screenshots for review in a short-lived Actions artifact. The Windows application tests use Blood input events, frame readbacks and native window, shell and icon probes. They check the contents of shell menus without invoking third-party actions. These checks do not cover every installed shell extension, the Windows Snap flyout on a physical desktop, or everyday use on physical Linux and macOS machines.

- Windows CI installs an earlier test MSI, upgrades it, verifies that the Start menu points to the installed executable, launches it, then uninstalls it. A retired file and the previous registration must disappear. Saved preferences must survive. The old MSI here is a test package built in the same job. 0.1.1 was portable.
- Linux CI opens an X11 window under Xvfb and installs, launches and removes the Debian package. macOS CI verifies the ad-hoc signature, bundle and executable after extraction. Those are automated checks. They do not simulate downloading with a browser, Gatekeeper approval or extended use on a physical desktop.
- Linux and macOS test H.264 color and orientation with explicit metadata. Windows Server can lack Media Foundation. The Windows 11 run additionally exercised local H.264 thumbnails, black-intro recovery, image orientation, AVIF and TIFF. Untagged video can look different across platform decoders. Use a color-managed viewer for color-critical decisions.

### Small workloads in continuous integration

On each push, [the same short test](https://github.com/Mohatje/harepath/blob/v0.2.0/tests/ci_perf.py) checks the listing and the contents of a generated image grid. It records the median of three runs of the application per case, in milliseconds. These are sample readings from the candidate jobs. Follow each link to see the run. The virtual machines differ in CPU, storage and graphics. The Windows job explicitly uses the WARP software renderer. Use these samples to diagnose a change on the same runner type. They do not predict relative performance on physical desktops.

| Candidate job | Read and sort 4,096 | Filter to 512 | First rows | Complete view | First 48 PPMs | All 256 PPMs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [Windows Server 2025 x64](https://github.com/Mohatje/harepath/actions/runs/51765593864/job/160030655325) | 1.23 | 0.04 | 105.27 | 215.00 | 423.83 | 2,259.26 |
| [macOS 15 arm64](https://github.com/Mohatje/harepath/actions/runs/51765593864/job/160030654988) | 14.22 | 0.04 | 11.82 | 35.16 | 90.07 | 235.36 |
| [Ubuntu 24.04 x64](https://github.com/Mohatje/harepath/actions/runs/51765593864/job/160030655356) | 4.56 | 0.04 | 29.11 | 58.87 | 117.69 | 474.92 |

## Reproduce the comparison

Use a Windows x64 checkout with the [build toolchain](build.md), Python 3.12 and these packages. Run the scripts from the repository root in PowerShell, with Blood, Clang and lld-link on PATH. The inputs live under `.local/fixtures`. Allow at least 30 GB free before generating everything. Media generators require new output folders and will not replace existing libraries.

```powershell
python -m pip install psutil==7.2.2 numpy==2.5.3 Pillow==12.3.0 imageio-ffmpeg==0.6.0
python tests/fixtures.py --large --tree
powershell.exe -NoProfile -File scripts/build.ps1
New-Item -ItemType Directory -Force -Path out | Out-Null
git archive --format=zip --output=out/previous.zip 5e1bedb36e8d269c5d9988ee587bfdcd32864b81
Expand-Archive -LiteralPath out/previous.zip -DestinationPath out/previous
powershell.exe -NoProfile -File out/previous/scripts/build.ps1
$builds = @('--old','out/previous/dist/Harepath.exe','--old-source','out/previous.zip','--new','dist/Harepath.exe')
python tests/compare.py @builds --output out/quick --quick --suites desktop actions operations
```

This first pass runs one pair per selected case to exercise the harness. Use full runs to compare performance. For the media workloads, the following commands generate real encoded files. The last command retrieves 55 optional JPEGs from the [NASA Image and Video Library](https://images.nasa.gov/) and verifies each hash. The titles, sources and credits are in `tests/space_photos.json`. These photographs are never bundled. If the remote files have changed, the download fails the check. You can still run the other suites with `--suites` and omit `media`, `pages` and `fill`.

```powershell
python tests/media_fixtures.py --count 50000 --workers 5
python tests/media_fixtures.py --subsets --count 50000
python tests/media_fixtures.py --camera --count 128
python tests/media_fixtures.py --screens --count 64
python tests/media_fixtures.py --uhd --count 64
python tests/media_fixtures.py --uhd --count 1000
python tests/media_fixtures.py --clips --count 20000
python tests/space_photos.py
python tests/compare.py @builds --output out/compare
```

To supplement the paired trials with 128 rounds in a single window per version, run the following commands. Skip this step if you only need the paired comparison. Each version requires one separate process with the generated folders still available.

```powershell
python tests/session.py --source out/previous.zip --output out/compare/sessions/old.csv
python tests/session.py --output out/compare/sessions/new.csv
python tests/keyboard.py --output out/compare
python tests/report.py out/compare out/compare/comparison.zip
```

The published results also include a second, separate pass through all 14 media and folder-size cases, and a Windows icon test. Use a fresh directory for this repeat. The two sets of trials must use the same pair of binaries. The report adds the repeat next to the original results when it finds both raw files in `repeat/`. The icon test needs local hard-link support.

```powershell
python tests/compare.py @builds --output out/second --suites media sizes
New-Item -ItemType Directory -Path out/compare/repeat | Out-Null
Copy-Item -LiteralPath 'out/second/raw/media.csv','out/second/raw/sizes.csv' -Destination out/compare/repeat
python tests/icon_library.py dist/Harepath.exe --output out/compare/windows-icons.csv
python tests/report.py out/compare out/compare/comparison.zip
```

Open `out/compare/report.html`. The output also includes `comparison.zip`, `summary.csv`, anonymous system details, probe executables and per-trial samples. Use a fresh directory for a new experiment. For a single read-only test on a media folder, the following command checks the first view and 120 wheel inputs. Add `--walk` only when you want to decode every page.

```powershell
python tests/measure_media.py dist/Harepath.exe .local/fixtures/media-50000/Library --runs 5 --strict --csv out/grid.csv
```

`python tests/check_report.py` recomputes the published archive’s statistics and HTML from the included trials, without generating fixtures or running the application. This requires the matching archive in `benchmarks/` from Git. The source ZIP and executable packages omit the raw measurements.
