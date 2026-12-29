# ReCaver 1.5 — permanent native media repair (MED-01)
Status: temporary ReMedia RC6P compatibility candidate; permanent CaverEngine merge pending Yoga access and hardware qualification.

## Evidence from released ReLaunch 1.4
Official APK SHA-256 e09fd2ccf49f229cc54b7938faf3287faadf133e1344ee27c441466cb7efff3c; Android 4764 (ARM64) and 4763 (ARMv7), engine revision 8c049c02.
* AndroidVideoDecoder::OpenDataSource: FileExistsAtPath understands VFS, but POSIX open does not. The fallback writes to a fixed /data/local/tmp/caver_video_tmp.mp4, normally inaccessible to the app and unsafe for concurrent videos.
* AndroidVideoDecoder::Open/Update/Close: unconditional GL allocation, update, deletion even when active renderer is Vulkan.
* DecodeFrame: ignores buffer-info offset/size, assumes semiplanar YUV; lacks robust layout/crop and PTS pacing.
* Native manager eagerly opens every cached video; inactive entries consume codec resources.
* Explicit native GIF media type/resolution absent.

## Permanent implementation
1. Add an engine-owned seekable resource input abstraction (VFS resolution and regular file FD; APK bytes via unique private cache temp FD unlinked immediately, exact bounded writes). Respect asset override ordering and avoid shared filenames.
2. Move ReMedia's bounded MediaCodec byte-buffer decoder (actual crop/stride/slice/color, validated I420/NV12, PTS loop) into the native Android implementation. Preserve native VideoManager/factory/interfaces and silent texture semantics.
3. Decouple held textures from live codecs. Track actual native texture bind/visibility, acquire at most one session per update, budget sessions and decoded pixels, release invisible streams and on suspend, preserve last image, retry on capacity failure. Investigate asynchronous decode and bounded work without altering renderer-thread ownership.
4. Use native Texture metadata/delegates and renderer-aware RGBA upload. GLES must preserve bindings/unpack state. Vulkan must use engine-owned image and descriptor lifetime; do not call GL under Vulkan. Existing VulkanBackendUpdateRGBA8 is synchronous one-shot; measure the cost and implement batched/staged updates with submission/fence-aware retirement if necessary. No per-frame vkDeviceWaitIdle workaround.
5. Add bounded GIF parsing/compositing, transparency/premultiplied-alpha, per-frame delays, looping and resource/decoder lifetime. Support extensionless MP4 > GIF > native stock image rules; explicit suffixes retain their meaning. Preserve 1x/2x and atlas transforms.
6. Keep engine-owned texture and codec lifetimes separate. Destroy codecs on decoder/texture retirement, don't delete GPU handles twice. Handle reload, GLES context loss, Vulkan surface recreation, renderer and quality change. Keep ABI/public SDK stable and introduce a versioned media capability for future plugin detection.

## Qualification gates (not yet completed)
- Android A36 physical Vulkan + GLES1: real silent MP4 and GIF texture frames change in menu, POD character, town/Plains, 1x/2x, alpha; verify time and loop.
- ReLaunch and stock Kiwi ARM64/ARMv7: setup, explicit and stem media, PNG/PVR/TEX regression, failure handling, 100 suspend/resume/scene reload cycles, codec pool peak/cleanup and logcat.
- Actual Vulkan validation and frame times under multi-video load; no GL invocation when Vulkan active.
- GL3/Vulkan Linux + Windows, ensure existing desktop video textures and cutscenes remain working.
- Once 1.5 provides corrected native media, ReMedia 1.5+ compatibility mode must remain passive. Do not publish a new engine release on the strength of host mocks/static ELF inspection alone.
