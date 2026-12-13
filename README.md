# TwinFrame

**External frame generation for Windows · Created by Suyash Jevaria**

TwinFrame takes the frames a game has already rendered and adds motion between them. It can run the game on one GPU and generate frames on the GPU connected to the monitor. The game needs no plugin or code changes.

[Download V1.0 for Windows x64](https://github.com/Suyash-Jevaria/TwinFrame/releases/download/V1.0/TwinFrame-Windows-x64.zip) · [Quick start](#quick-start) · [How it works](#how-it-works) · [Benchmarks](TESTS.md) · [Build from source](docs/BUILD.md) · [GPL-3.0-only](LICENSE)

![TwinFrame V1.0 control panel with Any game, GTX 1660, 45 FPS, 2x and Low lag selected](docs/control-panel.png)

## Quick start

1. Extract the Windows x64 release ZIP and open **TwinFrame.exe**. If you downloaded the source archive, [build the app](docs/BUILD.md) first.
2. Use **borderless windowed** mode at the desktop resolution. Start with HDR, the game's own frame generation and in-game VSync off.
3. Select **Any game** and check the display and GPU name. Set the same FPS cap in the game and TwinFrame. The setting here tells TwinFrame when to expect frames. It cannot limit the game for you.
4. Choose **2×** and **Steady**. Click **Set up game hotkey**. When the app says it's ready, focus the game and press **Ctrl+Alt+F**.
5. Try a slow camera pan. Press **Ctrl+Alt+L** to compare Low lag, then **Ctrl+Alt+F** to compare against native rendering. Give the panel about three seconds to settle after each change.

For a dual-GPU setup, connect the monitor to the GPU you want to use for generation. In Windows Settings → System → Display → Graphics, assign the game executable to the other GPU. Confirm the GPU names. The GTX 1660 warning reflects the original test setup. It doesn't prevent using another display adapter.

| Display | In-game cap | Multiplier | Target |
|---|---:|---:|---:|
| 120 Hz | 60 FPS | 2× | 120 FPS |
| 144 Hz | 72 FPS | 2× | 144 FPS |
| 180 Hz | 45 FPS | 2× | 90 FPS |
| 180 Hz | 90 FPS | 2× | 180 FPS |

Choose a cap the game can sustain. On a 180 Hz display, 90 FPS gives each output frame two refreshes. At 45 FPS, 3× targets 135 FPS and needs uneven refresh intervals. 4× targets 180 FPS with less time to generate each frame.

## How it works

Imagine a car moves 20 pixels to the right between two game frames. **Steady** can draw it 10 pixels along that path. **Low lag** shows the second frame first, then predicts where the car will be if it keeps moving. A sudden turn can make that prediction wrong.

| Mode | What happens at 2× | Best starting point for |
|---|---|---|
| Steady | Draw the midpoint, then the newer real frame. Finish each group when refresh timing allows. | Smooth pans and a stable cap |
| Adaptive | Interpolate but skip unfinished work when newer input arrives. | Variable frame rates |
| Low lag | Submit the newest real frame first, then use recent motion to predict the next image. | Faster response when turning or aiming |

The game still processes input and simulates the world at its own rate. **45 FPS with 2× targets 90 output frames per second, while the game still produces 45 real frames.** Higher multipliers can amplify errors around text, moving edges and sudden direction changes.

### Inside the pipeline

1. **Capture.** Windows Graphics Capture reads the selected game window. Desktop mode uses DXGI Desktop Duplication for the whole monitor.
2. **Find motion.** Direct3D 11 compute shaders compare brightness patterns in two frames at 1/8, 1/4 and 1/2 resolution. A coarse search covers up to 128 pixels per axis. Finer searches refine the displacement of each block.
3. **Draw.** The warp shader tests nearby motion vectors against the two images. Interpolation blends matching samples. Prediction uses the latest image and falls back to its original pixels where confidence is low.
4. **Present.** A click-through overlay on the selected display shows the result. The app requests capture exclusion for the overlay and stops if it cannot verify that setting. It never injects code into the game.

The [shader](motion.hlsl), [capture code](window_capture.h) and [presentation loop](desktop.h) implement these steps.

## Controls

All shortcuts use **Ctrl+Alt** after the worker starts.

| Key | Action |
|---|---|
| F | Select the focused game, then pause or resume |
| L | Toggle Low lag if the shortcut is available |
| H | Show or hide the FPS panel |
| M | Cycle 2×, 3× and 4× |
| V | Toggle the motion-vector tint |
| Q | Stop generation and release hotkeys. In command-line mode this exits. |

**Captured** counts accepted input frames. Windows may deliver repeated content. **Generated** counts synthetic frames per second. **DXGI shown** counts distinct presentation IDs observed through Windows, which can miss some frames. **Submitted** counts successful submissions when display data is incomplete. **P95 gap** estimates the interval that 95% of observed gaps fall within. None of these counters measures mouse-to-screen latency.

## Compatibility and troubleshooting

Use Windows 10 version 2004 or later or Windows 11 x64, an interactive desktop and a Direct3D 11 GPU supporting Shader Model 5.0. The development system used an RTX 2060 for rendering and a GTX 1660 for generation at 3440 × 1440 and 180 Hz.

- **Any game** binds to one foreground window and pauses on focus loss. Stop and re-arm to pick another game. A beep means TwinFrame could not select that window. Check that it covers the selected monitor exactly.
- **Cyberpunk 2077** and **Kerbal Space Program** have optional Steam launch shortcuts and executable filters. These presets are conveniences. Other titles can use Any game.
- **Desktop** starts immediately and includes other windows and notifications. Pause before switching tasks. Try it for ordinary windowed games if direct capture fails.
- **Black screen or stutter** can occur with exclusive fullscreen, protected content or games that throttle under an overlay. Stop generation and check the game on its own. Restart TwinFrame after changing cables or display modes.
- **Competitive games** may restrict capture and overlays. Check the game's rules. Compatibility varies across titles and anti-cheat systems.

See [test results and limitations](TESTS.md), [command-line options](docs/BUILD.md), [release notes](CHANGELOG.md) and [how to report a problem](CONTRIBUTING.md).

## Credits and license

Created and maintained by **Suyash Jevaria**. Copyright © 2026 Suyash Jevaria.

TwinFrame is licensed under the [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`) and comes without warranty. See the [LLVM runtime notice](docs/LLVM-LICENSE.txt) for the LLVM-MinGW build.
