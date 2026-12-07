# Twilight / Mi Box S 3rd Gen — image quality, stage 1

This branch prioritizes a faithful 1080p60 PS5 stream over the internet. It does not include an APK. The PS5 controls its encoder, resolution adaptation and achieved bitrate; a requested bitrate is not a guaranteed bitrate. No post-filter can restore details discarded by the encoder.

## Implemented
- Remote Sharp on Twilight defaults to 1080p60, direct HEVC output and a 100 Mbps request on PS5; explicit existing preferences are respected. Remote Sharp can request 15/25/40/50/60/80/100 Mbps independently of LAN.
- Amlogic HEVC skips low-latency hints by default, even if the decoder would accept them. AVC and other HEVC components retain their original fast path; the size hint and plain fallback remain available.
- Do not feed oversize access units as separate complete pictures; propagate codec enqueue errors, reject invalid buffers, and join the decoder worker before deletion.
- Wait for sufficient data/FEC or the next frame, not merely the highest UDP unit index. Avoid writes to compacted frame buffers; count genuine late packets separately from recovered data.
- Track actual assembled compressed video bytes per elapsed second, decoded output dimensions, decoder output FPS, display mode, FEC repairs/failures, reference substitutions and decoder rejections. A zero bitrate at first sample is expected. The display mode is not proof that every output buffer reaches HDMI.
- Keep the existing direct SurfaceView path as the reference (no scaling/shaders by default). Do not change PS5 congestion or encoder-protocol flags without controlled tests.

## Evidence
- Xiaomi/Amlogic HEVC fix, tested in Moonlight V+: https://github.com/qiin2333/moonlight-vplus/issues/499
- Device-specific Moonlight notes: https://github.com/farnsworth3010/moonlight-android-mi-tv-stick-gen-2
- Chiaki-ng 1080p/HDR configuration: https://chiaki-ng.github.io/chiaki-ng/setup/configuration/
- Android NDK MediaCodec contract: https://developer.android.com/ndk/reference/group/media

## Verification plan (before any release)
1. On a workstation, clone recursively; use JDK 17, Android SDK 36, NDK 26.1.10909125 and CMake 3.22.1. Run Kotlin and native build tasks and native tests; no APK has been produced by this change.
2. On the actual box, record `adb shell getprop ro.product.device`, `adb shell getprop ro.product.cpu.abilist`, `adb shell dumpsys media.codec`, and `adb shell dumpsys display`. Confirm the MediaCodec component and output format in the session log.
3. PS5 on Ethernet; test 1080p60 HEVC SDR, direct SurfaceView, fit, no shaders. Start at 25 Mbps, then 40, 50, 60, 80, 100 only with sufficient upload/download. Repeat the same scene for 10 minutes per setting. Prefer the highest setting which demonstrably improves quality without extra loss or stutter.
4. Test AVC as a control; compare decoder output FPS and actual visible motion. Record initial ping, assembled payload, FEC and rejection counters, display refresh, temperature and capture comparisons. A stable decoded FPS alone does not prove stable presentation.
5. Exercise late packet ordering and corrupt/FEC frames; confirm no garbage frames, bounded recovery, no crash on stop/reconnect. Test loss bursts and compare with baseline.
6. Test on a native 1080p screen and with box HDMI set to 1080p60, no overscan. For higher-resolution screens compare native scaling vs SGSR separately.

## Deferred until measured
HDR/Main10 (verify 10-bit Surface/HDMI and HDR monitor), CAS/deblocking/chroma filters (can blur or ring), FSR/AI-SR (need driver access and benchmarks), frame pacing/jitter buffering (may increase latency), dynamic bitrate and encoder parameters (protocol-dependent), ABI restrictions (firmware must be confirmed). Do not advertise HDMI-equivalent pixels or guaranteed 100 Mbps.
