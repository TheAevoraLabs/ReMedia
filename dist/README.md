# ReMedia — Media Texture Library
**Release 1.0 (RC4P)** · Aevora Labs · GPL-3.0-only

ReMedia is infrastructure for mod authors, not a gameplay mod. It enables real PNG and silent looping MP4 material textures on the supported stock Swordigo 1.4.13 Android engine. It includes ARM64-v8a and armeabi-v7a native libraries. On ReCaver, its native media subsystem remains in control.

## Install
Import this ZIP into Kiwi as a mod. Enable it alongside your texture/content mod if your launcher supports multiple mods. Otherwise, copy the corresponding `libraries/<ABI>/libre-media.so` into your content mod's matching folders. Preserve its other native libraries. Keep only one ReMedia instance and do not combine it with another plugin hooking the same media functions. Restart after changing the enabled library set.

## Use
Use the exact original texture stem under `resources/` in your content mod, e.g. `face_2x.png` / `face.png` or the same names with `.mp4`. The library resolves MP4 first, then PNG, then stock formats. Keep UV/atlas dimensions and normal/high resolution variants. PNG supports transparency. MP4 must be a short, silent H.264/AVC, yuv420p loop. Four resident video roots maximum; use PNG for additional materials. No audio, HEVC or GLB support is introduced by this library.

The detailed guide is in `MODDING.md`. More documentation and source are at https://github.com/TheAevoraLabs/ReMedia.

## Compatibility and qualification
This RC4P uses Kiwi's already loaded GlossHook library and explicitly initializes its documented API before installing hooks. Unknown stock builds or missing required backend exports receive no hooks. ReCaver receives no hooks. Both native binaries were built and checked; the previous pre-initialization abort was traced to the embedded GlossHook and removed. Host mock lifecycle tests passed; actual physical Android installation, playback, renderer behavior, and long-running lifecycle tests remain pending.

There are no bundled scenes, game assets, saves, demo overrides, Java patches, or engine binaries.

## License
The ReMedia-authored implementation is GNU GPL v3.0 only. Third-party notices and SDK license are in `licenses/`. Source corresponding to this release is available at https://github.com/TheAevoraLabs/ReMedia/releases/tag/v1.0-RC4P.
