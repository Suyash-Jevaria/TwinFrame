# Building and testing TwinFrame

**Created by Suyash Jevaria · GPL-3.0-only**

## LLVM-MinGW on Windows x64

The release build uses [LLVM-MinGW 20250613](https://github.com/mstorsjo/llvm-mingw/releases/tag/20250613). Extract the x86_64 UCRT archive, open PowerShell in the source folder and supply the extracted folder path.

```powershell
./build-llvm.ps1 -Toolchain C:\Tools\llvm-mingw-20250613-ucrt-x86_64
```

The script writes the app and benchmark to build. The executable embeds the icon and HLSL. A motion.hlsl beside the executable takes priority, so keep it in sync or run the executable alone. The app compiles each compute kernel at runtime. No separate shader compiler install is needed for normal use.

## Visual Studio 2022

Install Desktop development with C++ and a recent Windows 11 SDK. In an x64 Native Tools prompt, run build.bat for the app or build both targets using CMake.

```bat
cmake -S . -B build-vs -A x64
cmake --build build-vs --config Release
cmake --build build-vs --config Release --target TwinFrameBench
```

The release was tested with LLVM-MinGW. The Visual Studio build is provided as an alternative and has not been verified on the test machine.

## Command line

In Command Prompt, change to the directory containing TwinFrame.exe. No arguments opens the launcher. With flags the default source is Desktop, the primary monitor is selected and generation starts off unless --on is present. Monitor and GPU indexes start at zero.

```bat
start "" /wait TwinFrame.exe --list
start "" /wait TwinFrame.exe --game --mult 2 --base-limit 45 --steady
start "" /wait TwinFrame.exe --game --mult 2 --base-limit 45 --low-lag
start "" /wait TwinFrame.exe --cyberpunk --steady --base-limit 45 --on
start "" /wait TwinFrame.exe --ksp --mult 3 --on
start "" /wait TwinFrame.exe --monitor 0 --probe
start "" /wait TwinFrame.exe --gpu 0 --selftest sample
start "" /wait TwinFrame.exe --test a.png b.png sample
```

For --game, focus a borderless game and press Ctrl+Alt+F. The --base-limit option describes a cap you set in the game. Omit it for automatic timing. Offline tests accept --gpu or --monitor. Two same-size PNG inputs produce sample_mid.png.

With the app stopped, probe.bat tests desktop capture, hotkeys, overlay exclusion and a hidden render. Run selftest.bat to write test images under test-results. The scripts expect TwinFrame.exe in their own folder. For an LLVM build you can instead use the commands above from build.

## Reproduce the timing comparison

Run these commands in the directory containing the benchmark. This creates an off-screen window with a moving test pattern and keeps the output hidden. A physical GPU and interactive desktop are required.

```bat
TwinFrameBench.exe 1 2 25 45
TwinFrameBench.exe 2 2 25 45
TwinFrameBench.exe 2 2 22 45
TwinFrameBench.exe 1 2 22 45
```

Arguments in order are mode (0 Adaptive, 1 Steady, 2 Low lag), multiplier (2–4), seconds, positive source FPS and optional jitter (0 or 1). The test prefers a GPU with 2060 in its name for rendering and falls back to the primary display GPU. The generator uses the primary display GPU. Check the printed adapter names. Only a system with different selected adapters tests cross-GPU operation.

CI builds both programs and runs --help. Real GPU tests remain local. See [measurement definitions and results](../TESTS.md).
