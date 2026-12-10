# Otogi XUnchain roadmap: Zig + xboxrecomp + GLES3 (Android ARM64 Port)

## Facts already established
- ISO is a redump-style dump (`XDVDFS` game partition at `0x18300000`).
- XBE: base `0x10000`, entry `0x000E43B7`, kernel XDK **5455** for all libraries.
- `.data` virtual size is ~18.8 MB; `movie/` holds a 104 MB XMV intro file.
- `xboxrecomp` v0.16 provides the C toolkit (`xboxrecomp/src/**`) and Python static lifter (`xbe_parser`, `disasm`, `func_id`, `abi_analysis`, `recomp`).
- **Build environment**: **No local PC required** — Zig `0.17.0` cross-compilation (`aarch64-linux-android`) and Gradle `.apk` packaging run entirely on GitHub Actions CI/CD.

## Decisions (Android Port Architecture)
- `xboxrecomp` remains as a `git subtree` of upstream.
- Zig (`build.zig` / `build.zig.zon`) is used for:
  - Cross-compiling `xboxrecomp/src/**` and lifted `src/recomp/gen/*.c` into `libotogi.so` (`aarch64-linux-android` with `-z max-page-size=16384`).
  - Host entry (`src/main.zig` -> `SDL_main` / JNI bridge).
  - Manual overrides (`src/manual.zig`).
  - Native Android `EGL` / `OpenGL ES 3.0+` renderer HLE (`src/gl_hle.zig`).
  - XDVDFS ISO extractor (`src/xiso.zig`) exposed over JNI.
- Android Kotlin launcher (`MainActivity.kt`) replaces the desktop Windows GUI (`otogi-xunchain-setup.exe`), using Android Storage Access Framework (SAF) to select the `.iso`.

## Repo layout
```text
build.zig, build.zig.zon             # Shared library build (libotogi.so) for arm64-v8a
xboxrecomp/                          # Upstream subtree (C runtime + Python lifter)
src/main.zig                         # Boot sequence (sigaction, xbox_MemoryLayoutInit, 0xE43B7)
src/manual.zig                       # Manual function & hor+ widescreen overrides
src/gl_hle.zig                       # D3D8 HLE -> native Android GLES 3.0+
src/input.zig                        # SDL3 gamepad + virtual touch controller input
app/                                 # Android Gradle project, AndroidManifest.xml, MainActivity.kt
.github/workflows/build-android.yml  # Cloud CI/CD workflow outputting downloadable APK
```

---

## M0: Scaffold and cloud toolchain (GitHub Actions)
1. Configure `.github/workflows/build-android.yml` on `ubuntu-latest` with Java 17, Android SDK 35, NDK `27.1.12297006`, and Zig `0.17.0`.
2. Update `build.zig` to compile `xboxrecomp/src/**` and Zig host modules as a shared library (`libotogi.so`) targeting `aarch64-linux-android` with **16KB ELF page alignment** (`-z max-page-size=16384`).
3. Package `libotogi.so` + `libSDL3.so` into `app/src/main/jniLibs/arm64-v8a/` via `./gradlew assembleRelease`.

**Exit check:**
- GitHub Actions compiles and uploads an installable `arm64-v8a` `.apk` artifact without requiring a local PC.

## M1: Lift and link
1. Run or verify the static lifting pipeline (`xbe_parser --json`, `disasm`, `func_id`, `abi_analysis`, `recomp`) translating `6232/6232` functions from `default.xbe` into `src/recomp/gen/*.c` with zero `/* <mnemonic> */` holes.
2. Cross-compile `src/recomp/gen/*.c` with `zig cc` targeting `aarch64-linux-android` at `-O2` / `ReleaseFast`.

**Exit check:**
- `libotogi.so` links cleanly for `arm64-v8a` with zero undefined symbols.

## M2: Boot on Android (`src/main.zig`)
1. Port `src/main.zig` boot order for Linux/Android ARM64:
   1. POSIX `sigaction` (`SIGSEGV`) fault handler (replacing Windows VEH)
   2. `xbox_MemoryLayoutInit`
   3. `xbox_kernel_init`
   4. `xbox_path_init` (`D:` mapped to `/data/data/com.xunchain.otogi/files/game/`)
   5. `xbox_kernel_bridge_init`
   6. Set `g_esp`
   7. `recomp_dispatch_init`
   8. `xbe_entry_point()` at `0xE43B7`

**Exit check:**
- The game reaches its main loop on Android, opens `game/chr` and `game/map` files, and runs 60 seconds without crashing.

## M3: First pixels through native GLES 3.0+ (`src/gl_hle.zig`)
1. Initialize native Android `EGL` + `OpenGL ES 3.0+` via SDL3 window surface (replacing Windows ANGLE DLLs).
2. Warm up pre-recorded shaders from `src/shaders.bin` and upload `3219` DDS textures (`DXT1`, `DXT3`, `DXT5`, `A8`, `P8`), including a software `RGBA8` decompression fallback if `GL_EXT_texture_compression_s3tc` is unsupported on the mobile GPU.

**Exit check:**
- Title screen and 2D/3D menus render correctly on Android.

## M4: Playable
1. **Input**: Wire SDL3 Android gamepad events (Bluetooth/USB controllers) and an on-screen virtual Xbox touch overlay into `src/input.zig` (`xboxrecomp/src/input/mkb_input.c`).
2. **Audio**: Route Xbox APU audio output through SDL3 `AAudio` backend (replacing Windows `XAudio2`).
3. **XMV intro movie**: Verify `movie/` playback on mobile GLES 3.0+.
4. **Saves**: Store save data (`UDATA/4d530040`) in `/sdcard/Android/media/com.xunchain.otogi/UDATA/` for root-free backup.
5. **Pixel shaders**: Translate Xbox register combiners (`D3DPIXELSHADERDEF`) into GLES 3.0+ GLSL shaders.

**Exit check:**
- Stage 1 is playable start to finish at locked `60 Hz` pacing with sound and working save/load.

## M5: Enhancements
1. **Internal resolution**: Support `RECOMP_SCALE` (`1` to `4`, default `1` or `2` on mobile), scaling render targets, viewports, and scissors in `src/gl_hle.zig`.
2. **Widescreen (`hor+`)**: Override Otogi's projection/FOV (`sub_000E983E`) and 2D ortho function in `src/manual.zig` for `16:9` and modern Android screens (`19.5:9` / `20:9`), keeping the HUD anchored/centered without stretching.
3. **`settings.ini` & overlays**: Read `/sdcard/Android/media/com.xunchain.otogi/settings.ini` and provide an on-screen toggle for the `F1` debug overlay.

**Exit check:**
- Renders cleanly in widescreen at native Android screen resolutions with an undistorted HUD (`RECOMP_SCALE=1` and `RECOMP_WIDESCREEN=0` restore the original 4:3 

## M6: On-device ISO unpacker (Replacing `otogi-xunchain-setup.exe`)
1. **Screen**: Android SAF `.iso` file picker, extraction status, progress bar, and scrolling log (`otogi.log`).
2. **Steps** (resumable via `.stamps` files):
   1. Check the ISO: read the XDVDFS image in Zig (`src/xiso.zig`) at partition `0x18300000`, hash `default.xbe`, and verify SHA-1 (`abf12bb6fcbd9`).
   2. Unpack `game/` (`map/`, `chr/`, `movie/`, and DDS textures) directly into app storage.

**Exit check:**
- On an Android phone with no PC, selecting a valid USA `.iso` unpacks `game/` cleanly and prepares the title to launch.

## M7: Android Launcher (`MainActivity.kt` + RmlUi GLES3)
1. **UI**: Native Android Kotlin launcher (`MainActivity.kt`) paired with RmlUi 6.3 + FreeType (GLES3 branch) for in-game menus.
2. **Pages**: **Play**, **Install** (M6 SAF ISO unpacker), **Settings** (`settings.ini` editor), **Saves** (`UDATA` manager), and **What's new** (GitHub Releases notes).
3. **Update**: Check GitHub Releases for newer `.apk` builds without requiring re-extraction of the `.iso`.

**Exit check:**
- Every launcher page works smoothly with touch and Bluetooth/USB controllers, settings changes reach `otogi.log` and `settings.ini`, and the game launches reliably from the Play 
