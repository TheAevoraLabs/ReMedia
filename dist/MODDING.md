# Authoring PNG, MP4 and GIF textures

No native code is required for ordinary texture replacements. Use a media editor, the original texture name and a Kiwi content mod.

1. Locate the exact original texture stem; e.g. `face_2x.pvr` maps to the high-resolution name `face_2x`.
2. Export a genuine PNG (RGBA recommended), not a renamed PVR or compressed TEX. Preserve original logical dimensions, aspect ratio and atlas/UV regions. Put `face_2x.png` and half-size `face.png` in `resources/` inside your content mod.
3. For a material video, replace the PNG filenames' extensions with `.mp4`. Use a short, opaque silent H.264 AVC/yuv420p clip:
   ```sh
   ffmpeg -i original.mp4 -an -vf "scale=512:512,fps=24" -c:v libx264 -pix_fmt yuv420p -movflags +faststart face_2x.mp4
   ffmpeg -i face_2x.mp4 -an -vf "scale=256:256" -c:v libx264 -pix_fmt yuv420p -movflags +faststart face.mp4
   ```
   Adapt dimensions to the actual material (stock Hiro face is 64×64 at 2x, not 512×512).
4. ReMedia resolves MP4 first, GIF second, PNG third (stock), then original formats. Keep video clips short and small. There is no fixed four-resident-texture cap; both 1x and 2x files may exist, but the engine selects one. Decoders are opened only when the texture is drawn, idle sessions are released, and heavy workloads may share the bounded decoder pool. Video texture playback is silent and does not substitute for cutscenes.
5. For a scene-specific material, use CaverRift to decode the scene to source, give the target serialized texture a unique name, and update the associated TextureMapping name. Check and encode the original scene extension:
   ```sh
   CaverRift decode plains_part1.scene plains_part1.scene.rift --format source
   # edit the material name and TextureMapping texture_name in the source
   CaverRift check plains_part1.scene.rift
   CaverRift encode plains_part1.scene.rift plains_part1.scene
   ```
   Put the compiled scene and corresponding new media in your content mod's resources directory. Keep geometry, collisions and Lua unchanged for a texture-only mod. The same process works for SCL content. POD texture names generally resolve after removing the filename extension; matching its existing stem avoids a model edit.
6. Use the existing standard Kiwi mod format: `properties.toml` at ZIP root, optional `icon.png`, `resources/` for your texture content, and `libraries/<ABI>/libre-media.so` only if embedding this dependency. If distributing the library, retain the required licenses and source availability.

## Diagnostics

- `adb logcat -s ReMedia` (use a test profile).
- Expected stock startup: shared GlossHook detected and PNG + silent MP4 + GIF hooks active. ReCaver 1.0–1.4 with a compatible native interface should report NativeHook compatibility active; 1.5+ reports inactive.
- If the PNG or MP4 is missing or malformed, verify the case-sensitive resource stem and image dimensions. Remove the replacement to restore stock resources; if an MP4 fails to decode after initialization, do not assume the engine will automatically retry a PNG.
- Do not enable duplicate ReMedia or competing media hooks. The stock build ID must match; unsupported runtime identities are refused safely.
- Consult the release qualification document for tested and pending items.

## Animated GIF
Use the same stem with .gif (and _2x.gif as required). Remove its MP4 counterpart; PNG may remain as fallback content. Transparency and variable frame delays are supported. Small loops recommended; 2048 max dimension, 256 frames, 32 MiB decoded per GIF, 96 MiB registered GIF budget. ReLaunch 1.4 compatibility candidate patches the native engine decoder, not your scripts or assets.
