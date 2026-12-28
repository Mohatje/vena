# Inside the Harepath demos

The [split walkthrough](https://github.com/Mohatje/harepath/raw/refs/heads/main/assets/demo/panes.mp4) shows two ways to browse the same folder. The [copy walkthrough](https://github.com/Mohatje/harepath/raw/refs/heads/main/assets/demo/copy.mp4) selects a group of files, resolves two name conflicts and reviews the results. The [selection walkthrough](https://github.com/Mohatje/harepath/raw/refs/heads/main/assets/demo/selection.mp4) shows how to mark four photos with **/light** and **Ctrl+Enter**, leave the folder and [restore the selection](guide.md#save-a-selection). All three videos are silent and have captions.

## Switch between projects

Use **Ctrl+E** for [recent folders, pins and open panes](guide.md#switch-folders). Type `frm` to find Frames, then add a parent name to distinguish copies. **Enter** focuses the open pane, **Shift+Enter** opens here and **Ctrl+Enter** starts a tab.

Press **Ctrl+Shift+A** to search the paths of all open tabs. This also works when the window is too narrow to show every tab.

![The tab switcher filtering open tabs by name and path](https://raw.githubusercontent.com/Mohatje/harepath/main/assets/demo/tabs.png)

## Review a transfer

Press **Ctrl+J** to see where the files landed. **Ctrl+C** copies the report, including full paths. Check the contents before sharing it.

![A report showing the names Harepath kept, skipped or changed during a copy](https://raw.githubusercontent.com/Mohatje/harepath/main/assets/demo/history.png)

## How to reproduce the captures

The application draws these frames using its own Blood renderer. A test driver supplies input to a disposable workspace, checks the resulting files and captures the interface without the surrounding desktop. The videos add a shortcut strip below the window and hold frames for readability. Playback speed is illustrative. For performance data see [the test notes](validation.md).

On Windows, start in a source checkout with the [build tools](build.md) installed. Run the following in a Python environment with internet access for the first download.

```powershell
python -m pip install imageio-ffmpeg
python tests/showcase.py
python tests/encode_showcase.py
```

The first script builds an instrumented copy of Harepath, fetches the photographs, verifies the hashes in [the manifest](https://github.com/Mohatje/harepath/blob/main/tests/space_photos.json) and writes frames under `out/showcase`. The second writes five screenshots, three MP4s and three looping GIFs under `out/demo`. The instrumentation and full photographs stay out of the desktop packages.

## Image credits

The example filenames are fictional. The thumbnails show photographs from the [NASA Image and Video Library](https://images.nasa.gov/). Each image ID links to the original source used for the demos. See [NASA’s media guidelines](https://www.nasa.gov/nasa-brand-center/images-and-media/). NASA and the photographers do not sponsor or endorse Harepath. The Harepath software license covers the original code. It does not grant rights to the photographs.

| Demo filename | NASA image ID | Credit |
| --- | --- | --- |
| Airglow.jpg | [iss073e0982823](https://images-assets.nasa.gov/image/iss073e0982823/iss073e0982823~large.jpg) | NASA/JSC |
| Alpine lakes.jpg | [iss036e006938](https://images-assets.nasa.gov/image/iss036e006938/iss036e006938~orig.jpg) | NASA / Karen Nyberg |
| Archipelago.jpg | [iss036e015274](https://images-assets.nasa.gov/image/iss036e015274/iss036e015274~orig.jpg) | NASA / Karen Nyberg |
| Aurora.jpg | [iss036e022303](https://images-assets.nasa.gov/image/iss036e022303/iss036e022303~orig.jpg) | NASA / Karen Nyberg |
| Bay.jpg | [iss043e000030](https://images-assets.nasa.gov/image/iss043e000030/iss043e000030~orig.jpg) | NASA/JSC |
| Blue hour.jpg | [iss040e074983](https://images-assets.nasa.gov/image/iss040e074983/iss040e074983~orig.jpg) | NASA / Reid Wiseman |
| City lights.jpg | [s36-39-014](https://images-assets.nasa.gov/image/s36-39-014/s36-39-014~orig.jpg) | NASA/JSC |
| Cloud deck.jpg | [iss040e008244](https://images-assets.nasa.gov/image/iss040e008244/iss040e008244~orig.jpg) | NASA / Reid Wiseman |
| Coastline.jpg | [iss040e102257](https://images-assets.nasa.gov/image/iss040e102257/iss040e102257~orig.jpg) | NASA / Reid Wiseman |
| Dunes.jpg | [iss037e011344](https://images-assets.nasa.gov/image/iss037e011344/iss037e011344~orig.jpg) | NASA/JSC |
| Evening haze.jpg | [iss042e007071](https://images-assets.nasa.gov/image/iss042e007071/iss042e007071~orig.jpg) | NASA / Barry Wilmore |
| Foothills.jpg | [iss036e007461](https://images-assets.nasa.gov/image/iss036e007461/iss036e007461~orig.jpg) | NASA / Karen Nyberg |
| Highlands.jpg | [iss036e008781](https://images-assets.nasa.gov/image/iss036e008781/iss036e008781~orig.jpg) | NASA/JSC |
| Island lights.jpg | [iss025e015176](https://images-assets.nasa.gov/image/iss025e015176/iss025e015176~orig.jpg) | NASA/JSC |
| Lake.jpg | [iss036e021615](https://images-assets.nasa.gov/image/iss036e021615/iss036e021615~orig.jpg) | NASA / Karen Nyberg |
| Low light.jpg | [iss025e011731](https://images-assets.nasa.gov/image/iss025e011731/iss025e011731~orig.jpg) | NASA/JSC |
| Night sky.jpg | [iss025e010716](https://images-assets.nasa.gov/image/iss025e010716/iss025e010716~orig.jpg) | NASA/JSC |
| River.jpg | [iss042e013697](https://images-assets.nasa.gov/image/iss042e013697/iss042e013697~orig.jpg) | NASA / Terry Virts |
| Shoreline.jpg | [iss040e013616](https://images-assets.nasa.gov/image/iss040e013616/iss040e013616~orig.jpg) | NASA / Reid Wiseman |
| Twilight.jpg | [iss025e011750](https://images-assets.nasa.gov/image/iss025e011750/iss025e011750~orig.jpg) | NASA/JSC |
