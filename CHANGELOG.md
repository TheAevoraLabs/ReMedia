# Changelog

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
