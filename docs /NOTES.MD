# Notes (Android Native Port — `otogi-xunchain`)

## Game data
- `default.xbe` SHA-1 `abf12bb6fcbd9`, confirmed base address `0x10000`.
- On Android, Scoped Storage prevents direct root path access; users import their legal USA *Otogi: Myth of Demons* `.iso` via Android Storage Access Framework (SAF).
- `src/xiso.zig` is exposed over JNI to unpack the ISO directly into `/data/data/com.xunchain.otogi/files/game/` (or `/sdcard/Android/media/com.xunchain.otogi/`), extracting all `3219` DDS textures and stage maps (`map/m005`, `map/m007`, `map/m027`, etc.).

## REA
- Static XBE reverse-engineering (`Ghidra` and `zig build pe -- game/default.xbe`) remains identical to upstream since guest Xbox x86 symbols and addresses (`0x10000+`) are platform-independent.

## Lift (M1)
- Static lifting (`xboxrecomp`: `xbe_parser`, `func_id`, `abi_analysis`, `recomp`) translates all `6232/6232` functions from `default.xbe` into portable C/Zig code (`78` untranslated instructions remain dead data, jump-table bytes, or harmless `cli`/`sti` no-ops).
- Because Android phones lack a native desktop Zig/Python toolchain without Termux, the lifting step runs either during GitHub Actions CI/CD or is bundled as pre-lifted C/Zig source compiled via `zig build -Dtarget=aarch64-linux-android`.

## Boot (M2)
- Hardware/kernel stubs (`cli`/`sti` and Xbox NV2A/APU register reads) work natively on `aarch64-linux-android` once aligned to **16KB ELF page boundaries** (`-z max-page-size=16384`) required by Android 15+.
- Entry point switches from desktop `main()` to `SDL_main` / JNI `nativeInit()` invoked after `System.loadLibrary("SDL3")` and `System.loadLibrary("otogi")`.

## Renderer (M3)
- Replaces desktop Windows ANGLE DLLs (`d3d11`) with native Android `EGL` + `OpenGL ES 3.0+` (or Android-targeted ANGLE/SDL3) driven by `src/gl_hle.zig`.
- Handles `3219` DDS textures (`DXT1`, `DXT3`, `DXT5`, `A8`, `P8`); includes a software DXT-to-`RGBA8` fallback path for mobile Adreno/Mali GPUs lacking `GL_EXT_texture_compression_s3tc`.
- Pixel shaders (`D3DPIXELSHADERDEF`), vertex microcode, `CopyRects` backbuffer passes, and `SetViewport` (`0x7FFFFFFF`) execute on mobile GLES 3.0+.

## Playable (M4)
- Frame rate pacing in `CreateDevice` (`0x159D0`) locks Swap to `60 Hz` so guest game logic does not run at double speed on `90 Hz`/`120 Hz` Android displays.
- Input bridges SDL3 Android gamepad events (Bluetooth/USB controllers) alongside a customizable on-screen virtual Xbox touch controller overlay.

## Enhancements (M5)
- `RECOMP_SCALE` defaults to `1` or `2` on Android to balance thermal throttling on mobile SoCs.
- Widescreen (`hor+`, `16:9` default via `sub_000E983E` / `gl_hle.wide_frame`) expands the backbuffer (`853x480` base) and extends edge-touching 2D HUD elements (`extend2d`) cleanly across modern wide Android aspect ratios (`19.5:9` / `20:9`), while preserving `4:3` FMV playback.
- Frame interpolation (`RECOMP_FRAMERATE`) decouples `30 Hz` guest logic from `60 FPS` or `120 FPS` mobile screen refresh rates.

## Stage fixes (after M6)
- All upstream HLE rendering fixes carry over directly in `src/gl_hle.zig`:
  - **In the Heavens (`m027`)**: Prevents full-screen white-out from `CopyRects` backbuffer accumulation.
  - **Raikoh Dash Attacks & Shadows**: Fixes Raikoh invisibility (`0x10681C` Z surface blending) and optimizes `glBlitFramebuffer` stencil shadow passes for mobile tile-based GPUs.
  - **Tower of Water (`m007`)**: Preserves stacked additive waterfall blending (`SRCALPHA`, `ONE`) and `oFog` (`0x130C0300`) interpolation.

## Draw cost (issue #2)
- Mesh caching (`src/gl_hle.zig`), sampler state reuse, `-O2`/`ReleaseFast` lifted code compilation, and a dedicated render thread for `eglSwapBuffers` pacing are critical on mobile ARM64 cores to stay under the `16.6 ms` (`60 FPS`) frame budget.

## Shader cache and the shader list
- `src/shaders.bin` pre-warms vertex microcode and pixel shader programs at startup (`warm()`) to prevent shader compilation stutter on Adreno/Mali drivers.
- Disk blob cache (`shader_cache/`) is redirected from the executable directory to Android's writable `context.cacheDir`.

## Debug menu (F1)
- `src/debug_menu.zig` and `src/cheats.zig` (render timing bars, hex memory viewer, HP/magic/item cheats, and stage **Warp** to `map/m005`, etc.) are accessible on Android via a dedicated on-screen toggle button or controller combo (`L3 + R3`).

## Settings page (F10, issue #10)
- `src/settings_menu.zig` (RmlUi modal overlay) supports touch tap/drag input in addition to gamepad navigation, committing changes directly to `settings.ini` inside app-accessible storage.

## Metrics overlay
- Toggled via `metrics=1` in `settings.ini`, rendering outlined `fps_counter`, backend info, and resolution stats at the bottom-left safe area (inset from Android status/navigation bars).

## Setup (M6)
- Desktop `zig build setup` (`otogi-xunchain-setup.exe`, Win32 GUI, embeddable Python `3.14.7`) is replaced on Android by:
  1. Cloud cross-compilation (`zig build -Dtarget=aarch64-linux-android`) via GitHub Actions.
  2. An in-app Android setup wizard that unpacks the user-selected `.iso` on first launch.

## Launcher (RmlUi, 2026-11-22)
- Replaces `setup/window.cpp` (Win32 + `RmlUi_Platform_Win32`) with an Android Kotlin/Java wrapper (`MainActivity.kt`) + JNI bridge (`android_main.zig`).
- Save data (`UDATA/4d530040`, `OTOGI01 LV02 00:02`) and `settings.ini` are stored in `/sdcard/Android/media/com.xunchain.otogi/` so users can back up or transfer saves without root.

## Versions and release
- Version metadata in `build.zig.zon` (`build_info`) and `CHANGELOG.md` is shared with the Android Gradle build (`versionName` / `versionCode`).
- `.github/workflows/build-android.yml` installs Zig `0.17.0`, Android SDK 35, and NDK r27+, compiles `libotogi.so` + `libSDL3.so` for `arm64-v8a`, and publishes a downloadable `.apk` artifact directly on GitHub—requiring **no PC**.
