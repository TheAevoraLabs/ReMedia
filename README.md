# ReMedia — PNG, MP4 and GIF media textures
Aevora Labs · Release 1.0 RC6P compatibility **test candidate** · GPL-3.0-only for ReMedia-authored source.

Native media extension with two independent host paths:
- Original Swordigo 1.4.13, Kiwi: existing shared GlossHook backend with exact stock ELF identity checks; PNG, silent looping H.264 and timed GIF textures.
- ReCaver Android 1.0–1.4: NativeHook compatibility patch, subject to required exact native symbol/interface availability. Verified statically against official 1.4 builds 4764/4763. Existing engine VideoDecoderFactory, AndroidVideoDecoder object, VideoManager, texture lifecycle and Vulkan backend stay in control. Only defective engine entry points are replaced. Native VFS FD input, private unlink-on-open temporary files for packaged media, safe YUV handling and visibility-bounded codec scheduling; Vulkan native RGBA8 upload/update, GLES uses native initial texture plus GL subimage updates.
- ReCaver 1.5 or newer/unknown: no hooks are installed. The permanent in-engine repair and GIF support are specified in [MED-01](docs/RECAVER-1.5-MEDIA-TODO.md). Earlier releases missing required interfaces are refused safely; older exact runtime layouts are not separately hardware-qualified.

## Install
Import the library ZIP into Kiwi or ReLaunch as a mod. Use one ReMedia instance in a process, remove/disable RC5P and any duplicate included copy or competing media hooks. Restart completely. If your launcher cannot combine mods, embed the matching `libraries/<ABI>/libre-media.so` in your content package, keeping other libraries intact. The ZIP contains no game assets or engine binary.

## Authoring
Same-stem files under `resources/` are recognized: e.g. `face.png`, `face.mp4`, or `face.gif`; provide `face_2x.*` if using high-resolution textures. For extensionless names, MP4 takes priority over GIF; stock then checks PNG and original formats; ReCaver retains its ordinary static texture rules. Do not leave both MP4 and GIF if you want GIF to win. Explicit PNG remains static. Match original logical dimensions and atlas UVs.
- PNG: RGBA 4096x4096 maximum, transparency preserved.
- MP4: short, silent, opaque AVC (H.264), yuv420p. 2048 max dimension, 2,073,600 total pixels and 128 MiB file limit; no promise for HEVC/HDR/audio. Only drawn media acquire bounded codec sessions, posters remain visible on resource exhaustion.
- GIF: animated, premultiplied alpha, variable delays (minimum 20 ms), infinite looping. Max 2048 each dimension, 256 frames, 32 MiB fully decoded per asset and 96 MiB global registered GIF bytes. Use small images.
See [modding guide](docs/MODDING.md).

## Build
Android NDK r27d on Linux (API 24, C++17). Exact SDK and transitive Boost 1.42.0 subset included.
```sh
export ANDROID_NDK_HOME=/path/to/android-ndk-r27d
bash tools/build-android.sh
bash tools/package.sh
```
Both ARM64 and ARMv7. No FFmpeg binary, Java changes or new loader dependencies. ReCaver uses NativeHook; stock uses Kiwi shared GlossHook. The sources link Android MediaCodec.

## Qualification
Both Android ELF candidates compiled; exact 25 required ReCaver identities checked in both shipped 1.4 host ABIs, and accessed SDK layouts checked against released decoder machine code. Host GIF pixels/timing, scheduler, and stock regression tests pass. No physical Android GPU/MediaCodec test here. Test both Vulkan and GLES1, scene transitions/reload/suspend. `adb logcat -s ReMedia CaverVideo`: expected `ReCaver media compatibility active through NativeHook`, `ReCaver native decoder registered (Vulkan)` (or GLES), then `Decoded MP4 first frame/loop`.
See [qualification history](docs/QUALIFICATION.md) for exact limits.

## License
Original ReMedia code GPL-3.0-only. SDK remains CESL-SDK (sdk/LICENSE); Boost, stb_image and GlossHook keep their notices (dist/licenses). Touch Foo: original Caver architecture. Quantum Creeper / Aevora Labs: ReCaver SDK and extension. Raijin: media texture concept inspiration.
