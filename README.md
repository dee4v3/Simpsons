# The Simpsons: Hit & Run — Direct3D 9 PC Port

Re-working SHAR has been a passion project for me, and this repo is a re-work of the original source code. I've added a few features to this build, such as converting the rendering engine to DirectX9, more modern camera features, less object culling to reduce object and texture pop-in, and certain gameplay balancing.


### 1. Get the code

Some project files and Pure3D headers use absolute paths, so the repository must be at exactly `C:\ipworkingmain\Simpsons\game`:

```powershell
git clone -b dx9-renderer https://github.com/dee4v3/Simpsons.git C:\ipworkingmain\Simpsons\game
```

This repository is all you need to compile. The build doesn't use the other folders that came with the original source code, such as `Art`, `exportart`, `exportartlibrary` and `tools`.

### 2. Build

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

### 3. Play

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

This is an unofficial fan project. *The Simpsons: Hit & Run* was made by Radical Entertainment and released in 2003. All rights to the game and to *The Simpsons* belong to their owners. 
