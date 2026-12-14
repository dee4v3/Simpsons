# The Simpsons: Hit & Run — Direct3D 9 PC Port

This is the original 2003 PC source code of *The Simpsons: Hit & Run*, updated to build with modern Visual Studio and to run natively on today's Windows PCs through Direct3D 9. You don't need an emulator or a graphics wrapper.

> **Game files are not included.** This repository contains source code only. To play, you need the files from your own copy of the original PC game. See [Add your game files](#2-add-your-game-files).

The first commit is the untouched original source code. Everything after it is the port.

---

## What's new

### Graphics and display

- **Direct3D 9 renderer** in place of the original DirectX 8 one. The character skinning shaders were rewritten and draw exactly what the originals did.
- **Resolutions up to 4K** (3840×2160) in 16:9, 16:10, 21:9 and 4:3. The list shows only the modes your monitor supports.
- **Widescreen without stretching.** Wider screens show more to the sides (Hor+). Menus and the HUD keep their original 4:3 layout, stretched to fit. Movies keep their shape, with black bars.
- **Anti-aliasing** (Off, 2x, 4x, 8x) in the Display menu. It replaces the old Colour Depth option; the game now always runs in 32-bit colour.
- **16x anisotropic filtering**, which keeps textures sharp when you see them at an angle.
- **Longer draw distance** for the world, pedestrians, coins and traffic.
- **Smoother camera moves.** Mission intro and race camera pans no longer move in visible steps.
- **Close-up character fade.** When the camera gets very close, characters fade out smoothly instead of vanishing all at once.

### Gameplay

- **60 fps frame cap.** The original never limited its frame rate. At the hundreds of frames per second a modern PC reaches, the car physics change (for example, cars get less lift off jumps). The cap keeps the original feel and also cuts CPU use.
- **Busier streets.** Up to 20 traffic cars instead of 5, to fill the longer draw distance. Missions that call for light traffic still get proportionally less.
- **Fixed:** your character sometimes kept running after you let go of the keys. This bug was in the original game.

### Camera and controls

- **Reworked mouse camera on foot**, with smooth 1:1 mouse movement and better behaviour near walls. Objects in front of you no longer make the camera pull in close.
- **Mouse look while driving** (with Mouse Look on). Move the mouse to swing the camera around the car; it returns behind the car after 1.5 seconds of driving without touching the mouse.
- **Free Camera** option under *Pause → Options → Settings*, on by default. It turns off the fixed and rail cameras outdoors when you're on foot. Indoor cameras, jump cameras and the Level 7 UFO camera still work as before.

### Sound

- **Fixed** the engine sound cutting out at high speed, and wrong engine pitch.

### Start-up, loading and stability

- **Much faster loading.** Start-up loading went from about 24 seconds to 3–4, and level loads are far shorter too.
- **Starts in your saved resolution**, instead of opening in a small 800×600 window first.
- **Fixed** the game hanging at start-up ("Not responding") when its window wasn't in front, and closing if you clicked it then.
- **Fixed** the "DirectX Error" message and the missing intro movies at start-up.
- **Fixed** broken graphics after the display resets, for example after alt-tabbing out of fullscreen.

---

## Getting started

### What you need

| | |
|---|---|
| **Windows** | Windows 10 or 11 (tested on Windows 11). |
| **Visual Studio 2022 or newer** | With the **Desktop development with C++** workload and the **C++ MFC** component for your build tools (x86 & x64). The game's resource files need MFC. |
| **DirectX SDK (June 2010)** | Installed in its default folder. |
| **The original game** | Your own installed copy of *The Simpsons: Hit & Run* for PC. |

The projects use Visual Studio 2022's **v143** toolset. If your Visual Studio 2026 doesn't have the v143 build tools installed, retarget the projects to **v145** when Visual Studio offers, or add `/p:PlatformToolset=v145` when building from the command line.

### 1. Get the code

Some project files and Pure3D headers use absolute paths, so the repository must be at exactly `C:\ipworkingmain\Simpsons\game`:

```powershell
git clone -b dx9-renderer https://github.com/dee4v3/Simpsons.git C:\ipworkingmain\Simpsons\game
```

### 2. Add your game files

Copy everything from your installed game's folder (the `art` and `movies` folders, the `.rcf` archives, `binkw32.dll` and the rest) into `cd\PC`. Git ignores the whole `cd` folder, so these files stay on your PC.

> If you want to keep the original 2003 `Simpsons.exe` to compare against, rename it first (for example to `Simpsons-2003-original.exe`). The build writes its own `Simpsons.exe`.

### 3. Build

1. Open `build\win32\SRR2.sln`.
2. Choose the **Release** configuration and the **x86** platform. This is the only configuration the port sets up and tests.
3. Build the solution. It builds all 16 projects and writes `cd\PC\Simpsons.exe`.
4. Copy the renderer, which is built in a different folder, next to the game:

   ```powershell
   Copy-Item libs\pure3d\build\win32\obj\pddidx8\Release\pddidx8r.dll cd\PC\
   ```

To build from a Developer PowerShell instead of the IDE:

```powershell
msbuild build\win32\SRR2.sln /m /p:Configuration=Release /p:Platform=x86
```

### 4. Play

Run `cd\PC\Simpsons.exe`. You don't need a DirectX End-User Runtime or a Visual C++ redistributable: the game uses only DLLs that ship with Windows, plus `binkw32.dll` from your game files.

Only one copy of the game can run at a time.

---

## Settings

Settings are saved in `cd\PC\simpsons.ini`. The port adds these entries:

| Entry | Values | What it does |
|---|---|---|
| `antialiasing=` | `0`, `2`, `4`, `8` | Anti-aliasing level, set in the Display menu |
| `freeonfootcamera=` | `yes`, `no` | The Free Camera option |

The old `bpp=` entry is now ignored.

### Launch options

Add these after `Simpsons.exe` on the command line:

| Option | What it does |
|---|---|
| `skipfe` | Skips the menus and goes straight into Level 1 |
| `nosplash` | Skips the splash screen |

---

## For developers: what changed under the hood

| Area | Changes |
|---|---|
| **Renderer** (`libs/pure3d/pddi/dx8`) | Ported to Direct3D 9. The skin vertex shaders were rewritten in HLSL and compiled into the DLL at build time (`vs_2_0`), so D3DX isn't needed. The renderer binds a vertex declaration on every draw, lists display modes for each DX9 format, uses hardware vertex processing, and supports MSAA with fallback, including render-to-texture depth handling. It restores render state after a device reset, wraps draws made outside a frame in their own scene, and adds 16x anisotropic filtering. The original `.vsh`/`.psh` sources are kept in `vsh/old`. |
| **Build** | The library projects were converted to `.vcxproj`, with fixes for the modern C++ compiler. For example, a header-level `using namespace std` clashed with radcore's `ref<T>`. The game's solution and project are now in git; build output is git-ignored. |
| **Game loop** (`code/main/game.cpp`) | 60 fps cap using a 1 ms timer, and frames never last 0 ms. While anything is loading, the cap's wait services the file system and loader instead of sleeping. |
| **Display** (`code/main/win32platform.cpp`) | New resolution list, the anti-aliasing setting, and Hor+ widescreen through `tCamera`. The saved display mode is applied before the window appears. |
| **Camera** | Rewrote `PCCam`, the on-foot mouse camera. `FollowCam` now orbits with the mouse while driving. A thin camera ray test (`IntersectionList::TestCameraRay`) stops objects in front of the player from counting as walls behind the camera. Camera animations interpolate fast smooth moves instead of treating them as cuts (`cameraanimation.cpp`). |
| **Input** | DirectInput no longer retries `Acquire` forever. Raw mouse movement is added up across all buffered packets. |
| **Memory** (`code/memory/srrmemory.cpp`) | Larger Win32 heaps for the longer draw distance: level 20 → 160 MB, zone 8 → 128 MB, temp 1 → 8 MB. |
| **Traffic and vehicles** | Traffic pool 5 → 20 cars, with the level and mission traffic limits scaled to match. Active vehicles 30 → 48, vehicle collision areas 15 → 48, husks 5 → 10. |
| **Sound** | Engine pitch and gear guards, and DirectSound voice cleanup. |

Notes:

- `tCamera`'s memory layout changed for widescreen support, so rebuild every library that includes `camera.hpp` (ScroobyLib, sim, choreo and the game).
- [`CLAUDE.md`](CLAUDE.md) describes the code layout and style conventions.

---

## Credits

This is an unofficial fan project. *The Simpsons: Hit & Run* was made by Radical Entertainment and released in 2003. All rights to the game and to *The Simpsons* belong to their owners. No game assets are included in this repository.
