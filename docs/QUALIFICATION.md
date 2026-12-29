# ReMedia 0.1.0-alpha — build and qualification
2026-12-29. Initial candidate; no engine/launcher modifications. Physical test pending.

## Evidence
SDK: TheAevoraLabs/ReCaver-SDK main 534cd2dcb525185f15c832b51bfab5d4db1ebe7a.
Reference engine: CaverEngine 511b0cf626efe6b3d05dabbde51b2af8639faebf (Texture/Image/ResourceFetch and AndroidVideoDecoder recovered implementation, ABI Audit). The archived IDA/Ghidra projects themselves were not available on the cloud. We inspected the exact two stock ELF images using their symbol tables and AArch64/Thumb disassembly, plus recovered SDK/IDA comments. No hardcoded function addresses are used at runtime.

| Stock host | GNU Build ID | SHA-256 |
| --- | --- | --- |
| ARM64 | e873fdc863ac0e1f90db78fcc385f1168893a443 | 849a1c31b001aaa69a4c9acf3c2926890cdfb642cf1541b94fa2c4501880ca3a |
| ARMv7 | 8825137eb66a6bd9a6a6c3c088b17ca8876fbc95 | 4e03fb28b16e9ed729b774ffa34f2b370742a8e6bee31f221083908e7a1089fa |

- Stock `Image::LoadFromPNGFile` is an 8-byte stub on AArch64 and 4-byte stub on ARMv7. Rather than overwrite these tiny functions, we intercept their caller `Image::LoadFromFile` (100 and 52 bytes) and preserve native `Texture::Load`, which calls that method then `Texture::InitWithData` (and initializes atlas UVs and delegates).
- Native resource naming and VFS reads use existing `PathForResourceOfType`, `Texture::InitWithFile`, `NewByteBufferFromAndroidAsset`, `PathForCachesDirectory`, and the engine's own array deallocator. MP4 uses a mode compatible with the stock PNG upload path. Texture::Load and Render are hooked; decoded video is uploaded in the existing EGL context with prior GL binding/alignment restored. Unload and destructor cleanup release codecs; native texture owns GPU allocation/deletion. No game simulation changes.
- Layout finding: public SDK `Texture` contains an explicit LP64 padding word (m_field60) after state, but original ARMv7 Thumb binary has state at +28, GL name +44, scale +96, parent +100 (original ARM64 +56, +88, +140, +144). The unmodified SDK on armv7 placed GL name/scale/parent four bytes too far. The local SDK copy removes that padding only when REMEDIA_STOCK_ARMV7, which is defined for the armv7 plugin. Corrected SDK record layout matches accessed fields. ReCaver path never touches these stock-specific fields.
- Both original ABIs: all 13 exact dynamically resolved native function identities in actual ELF, including LoadFromParentTexture. No direct Caver imports, no standalone libc++_shared dependency. Both original build IDs enforced at runtime before hooks. Seven hook sites resolved before installation, rollback on failure. GlossHook archive selected per ABI and hidden inside mod.
- Official ReLaunch 1.4 build 4764 (ARM64), 4763 (ARMv7) checked against exact official host libs (SHA-256 bfe01c5aebd80ace65b0ab80110e121dad6947457d21d2e06bbd35b25a4e5979 and ceccb5828b06be9286c3f805e9f03dc055f41aca00f00fb1fa2894407efcf4f0). Both export `recaver_query_service_v1` and native VideoManager marker. The detection path does not install hooks. That is static evidence, not a physical ReLaunch startup receipt.
- Both Android ELF binaries built NDK r27d API24, correct architecture/SONAME, 16 KiB segment alignment, native load entry exports, only public Android dependency libraries. ELF segment alignment alone does not qualify the hook backend on 16 KiB devices.
- Host AddressSanitizer + UBSan pixel conversion suite passes: real PNG decode with straight/premultiplied alpha and vertical flip; malformed PNG rejection; planar and semiplanar padded cropped YUV420; short buffer and bounds rejection; expected RGB conversion. LeakSanitizer is incompatible with the cloud sandbox, so leak detection was disabled for that run. This does not verify Android codecs or engine hooks.
- Native MediaCodec requests linear YUV420; AVC software decoder preferred before hardware fallback, unsupported vendor formats/crop rejected, output buffers checked. Audio tracks never decoded. No FFmpeg binary distributed. Synthetic 320x180 H.264/yuv420p 24 FPS silent loop in examples for testing.
- Kiwi ZIP layout compared directly with upstream CLI/Gesty archive directory and properties.toml via selective ZIP member reads: `properties.toml` at root, `libraries/<ABI>/lib*.so`, optional `icon.png`. No stock game or third-party mod assets bundled.

## Runtime tests still required
Physical stock Kiwi arm64/armv7 tests (actually apply inline hooks; PNG renders on native scene/menu/atlas; video timing, colors, looping, loading and resource lifetime, context loss/recreation, existing PVR/TEX regression, other mods coexist). Physical ReLaunch native pass-through test. Actual 16K device support, unusual codec formats, custom GLB unsupported intentionally. No Android device/emulator attached, so no actual MediaCodec/framebuffer or loader qualification claim. This candidate is for Peter's test instance, not an assertion that production gameplay is verified.

