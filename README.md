<p align="center">
  <img src="dist/icon.png" width="112" alt="ReMedia icon">
</p>
<h1 align="center">ReMedia</h1>
<p align="center"><strong>PNG &amp; MP4 texture support for the original Caver engine</strong></p>
<p align="center">
  <a href="https://github.com/TheAevoraLabs/ReMedia/releases/tag/v1.0-RC5P"><img alt="Release" src="https://img.shields.io/github/v/release/TheAevoraLabs/ReMedia?include_prereleases&label=release"></a>
  <img alt="Android" src="https://img.shields.io/badge/Android-ARM64%20%7C%20ARMv7-3DDC84">
  <img alt="License GPLv3" src="https://img.shields.io/badge/ReMedia-GPLv3-blue">
</p>

ReMedia is a compact native extension that backports modern media textures to stock Swordigo 1.4.13. It lets level and mod authors replace an ordinary PVR texture with a PNG or a silent looping MP4 without modifying the engine APK. On ReCaver, the same library detects built-in media support and remains passive.

**Release 1.0 (RC5P) is a public visibility-scheduler prerelease, not a physically qualified production release.** Both Android ABIs have been built and checked. The reported startup abort was traced to a separately embedded GlossHook called before initialization. RC5P uses Kiwi’s shared backend and explicit initialization; physical Android playback and lifecycle qualification remain pending.

[Previous public Release 1.0 (RC4P)](https://github.com/TheAevoraLabs/ReMedia/releases/tag/v1.0-RC4P) · [Modding guide](docs/MODDING.md) · [Qualification evidence](docs/QUALIFICATION.md) · [Changelog](CHANGELOG.md)

### Highlights
- PNG textures with transparency, row orientation and premultiplied alpha.
- Silent MP4 material textures with Android MediaCodec and native GLES texture updates.
- Same ZIP for **ARM64-v8a and armeabi-v7a**; upstream Kiwi layout.
- Symbol-based native hooks; exact stock binary identity checks.
- No Java changes, no GLB loader, no original game assets, no mandatory launcher dependency on ReCaver.

| Runtime | ReMedia behavior |
| --- | --- |
| Stock Swordigo 1.4.13 on Kiwi | Native media hooks via Kiwi shared GlossHook, only after exact ABI verification |
| ReCaver / ReLaunch | Native media infrastructure retained; zero ReMedia hooks |
| Other stock versions | Refused safely; no guessed layout or offsets |


 
## Quick start for mod authors
1. In the original Kiwi launcher, import the ReMedia ZIP as a mod into a test instance. Enable it if the launcher supports multiple mods. Otherwise copy the matching files from its `libraries/arm64-v8a/` and `libraries/armeabi-v7a/` into Robdigo's own matching `libraries/` folders. Keep all existing Robdigo libraries. Only one ReMedia per process.
2. Reload the game. No Java or APK patch required. Kiwi’s native loader must load `libre-media.so` after `libswordigo.so` and its shared `libGlossHook.so` backend are mapped. ReMedia borrows that backend and explicitly initializes it before installing any hooks. If required exports are unavailable, no hooks are installed. It supports load-time constructor, JNI_OnLoad and mod_init. Restart the game when adding or removing the library; hot unloading stock hooks is not a normal use case.
3. Use the same texture name and material/atlas metadata in Ruby that you normally use for a PVR. Put a **PNG** or **MP4** under the mod's `resources/` folder, in the same relative location and with the same stem as the PVR. E.g. existing texture `funnyface` -> `resources/funnyface.png` or `resources/funnyface.mp4`. Keep the `.texture` metadata and existing subtexture bounds. For an explicit filename, specify the PNG/MP4 name. Match the original logical dimensions and aspect ratio. Use lower-case extensions for extensionless lookup.
4. With the plugin enabled, extensionless texture resolution uses MP4 first, PNG second, then the original stock TEX/PVR/PNG rules. An ordinary PVR or TEX without a media replacement is unaffected. Existing `.tex.png` containers remain TEX, not PNG. Explicit PNG/MP4 paths are supported; no global switching of all textures.
5. PNGs must be real PNGs (RGBA is recommended), up to 4096x4096. The plugin flips and premultiplies alpha once for the native texture upload.
6. MP4 textures are **silent, opaque loops**, not cutscenes and not audio playback. Recommended 256–720p, H.264/AVC, yuv420p, 24/30 fps, short loops. No HEVC/HDR/alpha guarantee. Upper bound 2048 pixels per dimension and 2,073,600 pixels total, no fixed resident-texture limit; visible textures share a bounded adaptive decoder pool, 128 MiB input media per video. Use small clips for mobile performance.
   ```sh
   ffmpeg -i your_clip.mp4 -an -c:v libx264 -pix_fmt yuv420p -r 24 -vf scale=640:-2 -movflags +faststart funnyface.mp4
   ```
7. On ReCaver/ReLaunch, ReMedia detects native engine services and **installs no hooks**. ReCaver's own PNG/video backend is responsible for all results. Existing Vulkan video limitations in ReCaver are not overridden. Ruby may still not preview these media textures; the native game launcher is the target.

## Test before distributing
This build has passed compilation, source layout and symbol audits on both original ABIs, and host-side pixel tests. Real Android hook installation, actual texture rendering and MediaCodec playback are not yet tested. Use a disposable profile/backup. Test stock PVR first, a PNG with partially transparent corners, a silent MP4, and then scene transitions, pause/resume, repeated reloads, and ReLaunch. Never enable another plugin that hooks the same media functions (e.g. SWMedia) at the same time. 
If an MP4 has an unsupported codec/UV layout, the decoder rejects it or holds its last frame instead of interpreting arbitrary memory. Malformed or unavailable media files may fail to load; remove the replacement to restore the original stock texture.
```sh
adb logcat -s ReMedia
```
Expected on stock: `Stock 1.4.13 confirmed; PNG + silent MP4 hooks active`, `MP4 registered (lazy decoder)`, `MP4 decoder activated`, and `Decoded MP4 first frame/loop`. Expected on ReCaver: `ReCaver detected: native media enabled, ZERO hooks installed`. Unknown original builds are deliberately declined. No engine or launcher source edits are required. Do not claim gameplay qualification until these tests pass.
 
## Build (source bundle)
Android NDK **r27d**, C++17, min API 24, Android Linux host.
```sh
export ANDROID_NDK_HOME=/path/to/android-ndk-r27d
bash tools/build-android.sh
```
The script builds both variants, using the source-bundled exact SDK subset and stb PNG decoder, using Kiwi’s shared GlossHook API at runtime. Output: `dist/libraries/<ABI>/libre-media.so`. Includes JNI + Kiwi and ReCaver modern entry points, no bundled hook runtime, no external FFmpeg/codec library. Android NDK media services supply the video decoder. No GLB. The examples directory in the source bundle contains original generated test PNG and silent MP4; they are not installed into game assets by default.
 
## License and credits
Touch Foo: original Swordigo/Caver architecture. Quantum Creeper / Aevora Labs: ReCaver SDK and the media extension. Raijin: inspiration from SWMedia's PNG and video-texture concept (not copied; its source was not available). Android NDK MediaCodec, stb_image and XMDS GlossHook. SDK use is non-commercial under the bundled CESL-SDK license. Original game assets and engine binaries are not included; bring your own legally obtained Swordigo.

ReMedia’s original implementation is licensed under **GNU GPL v3.0 only** ([LICENSE](LICENSE)). The bundled ReCaver SDK headers remain under their original [CESL-SDK community modding grant](sdk/LICENSE), and GlossHook, stb_image and Boost retain their respective notices. The GPL grant covers ReMedia-authored files, not third-party SDK or game intellectual property.

## RC5P decoder scheduler
Cached textures no longer consume a decoder. The stock RenderingContext::BindTexture hook registers actual draw demand, and the existing render hook schedules live sessions. The default working budget is up to 24 concurrent decoder sessions or 8 Mi pixels, subject to measured load and device codec availability; over-budget visible clips rotate, rather than failing to register. Dormant textures retain a poster or last frame. Both stock ABIs have all 14 required exact symbols including the eight hook sites. Physical Android qualification is pending.

Flagship stress evidence: 56 actual clips decoded; all 56 demand entries served under simulated 3/8/24-slot budgets; 1,000 cached entries and 18,000 simulated frames completed. See [qualification](docs/QUALIFICATION.md).
