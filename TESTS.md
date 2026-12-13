# TwinFrame performance notes

**Suyash Jevaria · TwinFrame V1.0**

## Low lag and Steady at 45 FPS, 2×

The RTX 2060 rendered a moving pattern. The GTX 1660 captured the test window and generated frames at 3440 × 1440 on a 180 Hz desktop. The output window stayed hidden. Each pair ran sequentially, with order reversed for the second comparison.

| Run | Mode | Submissions/s | Median real-frame age | P95 real-frame age | P95 output gap |
|---|---|---:|---:|---:|---:|
| A · 25 s | Steady | 89.98 | 28.20 ms | 39.29 ms | 11.29 ms |
| A · 25 s | Low lag | 89.76 | 0.31 ms | 5.98 ms | 13.44 ms |
| B · 22 s | Low lag | 89.98 | 0.45 ms | 22.55 ms | 13.16 ms |
| B · 22 s | Steady | 90.00 | 22.50 ms | 28.18 ms | 11.28 ms |

Real-frame age spans the Windows capture timestamp to the return of Present for the corresponding real image. It excludes game input, simulation, rendering before capture and any display work after submission. **A 0.31 ms median here does not mean 0.31 ms of input lag.** Low lag submitted real frames sooner in these runs. Steady spaced outputs more evenly.

The built-in self-test checks a static image, a real-frame copy, PNG round trips, interpolation and forward prediction. The GTX 1660 and RTX 2060 each returned zero mean interior channel error to four decimals for the synthetic midpoint and prediction. Uniform motion is easier than a game scene with camera cuts, particles and occlusion. The [build guide](docs/BUILD.md) includes commands to repeat the tests.

## Pre-release baseline
An RTX 2060 rendered a moving pattern in a private window outside the visible desktop. The GTX 1660 owning the 3440 x 1440, 180 Hz monitor ran Windows Graphics Capture, motion estimation, interpolation, panel rendering and a hidden DXGI flip chain. The benchmark did not show the overlay or launch a game.

The first 40 submissions were excluded. Intervals use a high-resolution clock after Present. Shorter P95 and P99 gaps mean fewer long delays. These are submission rates. Hidden-window DXGI statistics were intermittent, so this test does not establish how many frames reached the display or how the mouse felt.

| Mode | Input | Seconds | Submissions/s | Median ms | P95 ms | P99 ms |
|---|---:|---:|---:|---:|---:|---:|
| Steady 2x | 45 | 90 | 89.69 | 11.11 | 11.31 | 13.71 |
| Adaptive 2x | 45 | 90 | 85.28 | 11.15 | 27.52 | 31.52 |
| Steady 2x, earlier run | 45 | 65 | 88.54 | 11.11 | 13.56 | 20.45 |
| Steady 2x, source deadlines shifted up to 4 ms | 45 | 20 | 87.33 | 11.11 | 17.64 | 30.30 |
| Steady 3x | 45 | 12 | 134.27 | 5.64 | 11.29 | 11.89 |
| Steady 4x | 45 | 12 | 177.96 | 5.56 | 6.52 | 8.79 |
| Steady 2x | 30 | 12 | 59.97 | 16.67 | 18.22 | 23.24 |

In the matched 90-second trials, 98.69% of 8,012 Steady intervals fell within 2.8 ms of 11.11 ms, compared with 59.49% of 7,620 Adaptive intervals. These were separate runs on a working desktop. Actual games add GPU load and timing variability. This compares two pre-release modes, with no claim of a live speedup over native Cyberpunk.

## Additional checks

- Synthetic translations from -128 to +128 pixels at ten offsets gave zero measured mean RGB error to four decimal places in the central crop at quarter, half and three-quarter times. Seven static image sizes including odd dimensions and 1 x 1 were exact at six times. This pattern does not cover disocclusions or real game UI.
- Tested cadence totals for 60, 90, 120, 144, 165, 180 and 240 Hz, rolling FPS, missing display statistics, panel controls and off-screen rendering at 100% and 150% scaling.
- Simulated foreground selection with hidden test windows checked size filtering, preset name rejection, binding, rejection of a second window and return to the selected window. Real game focus, protected games and game compatibility remain unverified.

## Technical references

[Windows Graphics Capture](https://learn.microsoft.com/en-us/windows/uwp/audio-video-camera/screen-capture) supports a single window and provides frame timestamps. [Desktop Duplication metadata](https://learn.microsoft.com/windows/win32/api/dxgi1_2/ns-dxgi1_2-dxgi_outdupl_frame_info) describes the desktop, which can change independently of the game. This is why Any game uses window capture and Desktop remains available as a fallback.

[DXGI Present](https://learn.microsoft.com/en-us/windows/desktop/api/dxgi/nf-dxgi-idxgiswapchain-present) defines synchronization intervals. [Flip model statistics](https://learn.microsoft.com/windows/win32/direct3ddxgi/dxgi-flip-model) describe presentation IDs and refresh counts. [AMD's frame interpolation swap chain documentation](https://gpuopen.com/manuals/fsr_sdk/techniques/frame-interpolation-swap-chain/) discusses frame pacing. TwinFrame uses its own shaders and timing code.
