# Harepath and its dependencies

Starting with 0.4.0, Harepath’s original code uses the [MIT License](../LICENSE). Earlier versions were released under 0BSD. The following components retain their own licenses.

Harepath uses the runtime and packages from [Anomaly Blood v0.0.22](https://github.com/anomalyco/blood/tree/v0.0.22). The accompanying [MIT license](blood/LICENSE), [Unicode license](blood/UNICODE-LICENSE.txt) and [third-party notices](blood/THIRD-PARTY-NOTICES.md) are copied from the official compiler distribution.

The distributed Linux archive includes the Linux x86-64 shared library from [wgpu-native v29.0.1.1](https://github.com/gfx-rs/wgpu-native/releases/tag/v29.0.1.1). Its [MIT](wgpu-native/LICENSE.MIT) and [Apache 2.0](wgpu-native/LICENSE.APACHE) licenses and [Rust dependency notices](wgpu-native/DEPENDENCIES.txt) are included here. The Windows application uses the system graphics stack.

Linux video previews optionally load the system’s FFmpeg libraries at runtime. The standard Windows, Linux and macOS packages do not contain FFmpeg. The [FFmpeg license](https://ffmpeg.org/legal.html) depends on the system build and its enabled codecs. Check the terms of that build before redistributing it with Harepath.

The optional Windows Media preview includes dynamically linked FFmpeg 9.1 libraries under the GNU LGPL version 2.1 or later. These libraries may be replaced with compatible versions. The FFmpeg notices, license, corresponding source, build options and separate notices for the MIT-licensed [nv-codec-headers](https://github.com/FFmpeg/nv-codec-headers/tree/c69278340ab1d5559c7d7bf0edf615dc33ddbba7) are in the Media package’s `HarepathVideo` directory. [Build information](../docs/build.md#optional-windows-media-build)

The source package includes a list of credited sample photos and scripts for generating benchmark media. Harepath packages do not include the photos, generated media or test encoders. Third-party media and tools are outside the scope of Harepath’s license.
