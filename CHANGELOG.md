# Changelog

## Release 1.0 (RC5P) — public prerelease

- Removed the four-resident-video hard rejection. Metadata probing registers media textures without a codec.
- Real native texture-bind visibility activates decoders; invisible sessions retire while native textures and last frames remain cached.
- Adaptive working-session/pixel budgets, cooldown and fair lease rotation under resource pressure.
- Graceful optional same-stem PNG posters, no modification to non-media textures.
- Both Android ABIs rebuilt; 14 exact stock symbols verified and host scheduler tests passed. Device retest pending.

## Release 1.0 (RC4P)

- Native loader correction: use Kiwi's already loaded shared GlossHook API rather than embedding a second copy.
- Explicitly call the documented, idempotent `GlossInit(false)` before installing any hooks; never request additional linker interception.
- Missing or incomplete shared hook API leaves the stock engine unchanged.
- Existing exact stock engine identities and ReCaver pass-through retained.
- Standalone library package, preserving the existing Kiwi mod ID and both Android ABIs.
- Added lifecycle regression fixtures, mod author guide, and release checksums.

This is the same native ARM64/ARMv7 build delivered as the 0.1.1-alpha loader-fix candidate. RC4P changes distribution metadata and documentation, not executable code. Physical Android qualification is still pending.

## 0.1.0-alpha

Initial native PNG and silent MP4 backport with stock build-ID checks and ReCaver pass-through.

## 1.0-RC6P — compatibility test candidate
- ReCaver <=1.4 NativeHook decoder repair, retained native manager, VFS-aware input and actual engine Vulkan texture backend.
- GIF frames, alpha, variable delays and bounded decode memory on stock and supported ReCaver.
- Permanent CaverEngine 1.5 MED-01 TODO; no release-server or engine changes. Actual Android qualification pending.
