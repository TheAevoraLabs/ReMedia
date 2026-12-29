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
- Both original ABIs: all 13 exact dynamically resolved native function identities in actual ELF, including LoadFromParentTexture. No direct Caver imports, no standalone libc++_shared dependency. Both original build IDs enforced at runtime before hooks. Seven hook sites resolved before installation, rollback on failure. The original 0.1.0-alpha embedded a GlossHook archive; RC4P replaces it with the already mapped Kiwi shared backend (see follow-up below).
- Official ReLaunch 1.4 build 4764 (ARM64), 4763 (ARMv7) checked against exact official host libs (SHA-256 bfe01c5aebd80ace65b0ab80110e121dad6947457d21d2e06bbd35b25a4e5979 and ceccb5828b06be9286c3f805e9f03dc055f41aca00f00fb1fa2894407efcf4f0). Both export `recaver_query_service_v1` and native VideoManager marker. The detection path does not install hooks. That is static evidence, not a physical ReLaunch startup receipt.
- Both Android ELF binaries built NDK r27d API24, correct architecture/SONAME, 16 KiB segment alignment, native load entry exports, only public Android dependency libraries. ELF segment alignment alone does not qualify the hook backend on 16 KiB devices.
- Host AddressSanitizer + UBSan pixel conversion suite passes: real PNG decode with straight/premultiplied alpha and vertical flip; malformed PNG rejection; planar and semiplanar padded cropped YUV420; short buffer and bounds rejection; expected RGB conversion. LeakSanitizer is incompatible with the cloud sandbox, so leak detection was disabled for that run. This does not verify Android codecs or engine hooks.
- Native MediaCodec requests linear YUV420; AVC software decoder preferred before hardware fallback, unsupported vendor formats/crop rejected, output buffers checked. Audio tracks never decoded. No FFmpeg binary distributed. Synthetic 320x180 H.264/yuv420p 24 FPS silent loop in examples for testing.
- Kiwi ZIP layout compared directly with upstream CLI/Gesty archive directory and properties.toml via selective ZIP member reads: `properties.toml` at root, `libraries/<ABI>/lib*.so`, optional `icon.png`. No stock game or third-party mod assets bundled.

## Runtime tests still required
Physical stock Kiwi arm64/armv7 tests (actually apply inline hooks; PNG renders on native scene/menu/atlas; video timing, colors, looping, loading and resource lifetime, context loss/recreation, existing PVR/TEX regression, other mods coexist). Physical ReLaunch native pass-through test. Actual 16K device support, unusual codec formats, custom GLB unsupported intentionally. No Android device/emulator attached, so no actual MediaCodec/framebuffer or loader qualification claim. This candidate is for Peter's test instance, not an assertion that production gameplay is verified.


## Release 1.0 (RC4P) follow-up
On the supplied Android 16 ARM64 crash, libre-media.so+0x2a520 and +0x2069c resolve to GlossHook and remedia::activate. The old static copy branches from the IsInit guard at 0x2a1a8 to abort at 0x2a51c. The correction uses the existing shared library, explicit documented init(false) before installation, and graceful refusal when the required backend API is unavailable. Both Android ABIs were rebuilt as 0.1.1-alpha, then reused unchanged for RC4P. Linux host mock backend lifecycle tests verify missing/incomplete backend rejection and init-before-install/remove/close behavior. Android runtime qualification remains pending.

RC4P publication verification reran the host shared-backend fixture tests and the PNG/YUV pixel suite successfully. Both packaged native binaries matched the 0.1.1-alpha build byte-for-byte; 16 KiB ELF load-segment alignment and Android-only library dependencies were checked. Binary checksums live in dist/SHA256SUMS.txt. These are artifact/host tests, not on-device playback results.


## RC5P decoder scheduler candidate
Both golden ARM64 and ARMv7 binaries export the exact pointer BindTexture symbol (_ZN5Caver16RenderingContext11BindTextureEPNS_7TextureE), providing real draw-use tracking. Both rebuilt plugins resolve 14/14 exact required native symbols; no fixed four-video registration count. The pure policy regression verified 100 cached entries, 12 simultaneous mock decoder sessions, context loss/visibility retirement, reentry, 10/10 progress sharing a three-session budget, cooldown, and pixel budget. This verifies the scheduling policy only; no actual Android device codec concurrency, frame rate or lifecycle results are claimed.

## Flagship stress qualification (RC5P promotion)

The separately delivered ROTN 0.5 stress demo contains 28 logical video roots, each with 1x and 2x alternatives. All 56 actual silent H.264/yuv420p files decoded fully (3,456 frames total, 3,430 distinct within-clip frames), and all posters match video dimensions. Six altered menu/Plains/town scene files were checked against exact CaverRift baseline roundtrips and decoded again after texture-name-only edits. No game audio assets were distributed. The demo is a separate mod and not included in the infrastructure release.

Host-side deterministic scheduler tests use the exact 56 media dimensions from the demo, including deliberately making both resolution alternatives visible at once. All 56 roots obtained sessions within a simulated 120 seconds under 3-, 8-, and 24-session budgets; max active pixel counts remained below 8 Mi pixels. A 1,000-entry cache and 18,000 simulated frames exercised changing visibility, capacity contraction, retry and context loss; 1,640 starts and stops balanced with zero sessions remaining. Tests exercise the production policy, NOT MediaCodec or physical gameplay. Both ELF binaries are unchanged from the RC5P candidate; only docs/tests/distribution metadata were revised for public prerelease. Run:
```sh
g++ -std=c++17 -O2 tests/FlagshipStressTest.cpp -o /tmp/remedia-stress
/tmp/remedia-stress tests/fixtures/flagship-pixels.txt
```

## RC6P compatibility candidate (supersedes RC5P ReCaver no-hook behavior)
- Exact official ReLaunch APK hash e09fd2ccf49f229cc54b7938faf3287faadf133e1344ee27c441466cb7efff3c verified. Source checkpoint 8c049c02; Build IDs ac5191cf29f3aa1341cf7b84e3b6db801038dd71 (4764 ARM64), 63de165eb5d80314426868373afbe255bdc0ebcc (4763 ARMv7).
- ARM64 and ARMv7 export all 25 compatibility function identities, including eight NativeHook target functions. Actual ARMv7 Open stores texture GL name at +48 (not stock +44); original decoder width/height at +40/+44, GL name +88, initialized +105. ARM64 SDK fields match the original native Open/Close. The separate exact ReCaver header is used in the patch TU; no raw offsets/signature casts to host object layouts and no foreign boost::shared_ptr crossing the boundary. Friend access changes no layout.
- Both new dual ABI libraries compiled with NDK r27d (API24). Version rule 1.0–1.4 and exact symbol preflight; future/unknown versions passive. Only 1.4 release exact ELF/layout inspected here; earlier builds that expose missing APIs refuse hooks, and other earlier ABI layouts require further qualification.
- Actual GIF 3-frame pixel/timing/loop checked with sanitizer (LeakSanitizer disabled due sandbox); truncated input at every byte and oversized logical screen rejected. Decoder policy and full flagship scheduling regressions pass (host simulations).
- Vulkan path calls native VulkanBackendUploadTexture/VulkanBackendUpdateRGBA8; never raw GL on Vulkan. ReCaver's existing Vulkan update uses synchronous one-shot staging; performance not yet measured. Physical device actual NativeHook installation, video/alpha/GIF, pause/resume and Vulkan validation are pending.
- No new engine binary or public release. See MED-01 TODO.
