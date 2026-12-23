# 64-bit native port: what the code will have to adapt

*[Version française](../portage_natif.md)*

> In this documentation, "native port" means the C code of the functional decompilation (`src/`), compiled for
> a current machine with the layers of `port/`. It is not a static recompilation: no machine code is
> translated automatically.

Inventory of 2026-12-08 on src/ (95,000 lines), by clang compilation for x86_64, aarch64, i386 and armv7 with the
pointer ↔ integer conversion warnings. The game data is translated at loading
(see `donnees_jeu.md`); this document covers what remains to be adapted in the code.

**As of 2026-12-08, src/ did not compile in 64-bit**: 34 `_Static_assert(sizeof)` failed. Since wave 15
(2026-12-09), it compiles and runs natively on arm64; 3 known 64-bit problems remain, all in `src/mnc/mnc.c`
(`tools/check64_base.txt`). The sections below are the starting inventory; their status is in the dated
sections that follow.

## Established

- **Byte order: almost nothing.** The C code reads fields, not bytes of a word; no bit field (the PC
  tests the same masks at the same offsets). The explicit byte swaps of the Mac (`CByteSwap`, `ApplyTemplate`)
  all convert from little-endian to the host: on a little-endian host, `R3_ByteSwap*` does nothing. To be moved to
  `R3_ReadLE16/32` macros: GF readers outside .cnt (fil.c:755) and demos (demo.c:176-211).
- **Layout**: the 477 `R3_CHECK_OFFSET` and 90 `sizeof` hold on i386 and armv7; only the size of the
  pointers changes the layout. In 64-bit, 372 offset checks fail on 131 structures.
- **Pointers in 32-bit words** (226 conversions, 90 % in the AI):
  - `tdstNodeInterpret.lParam` and `tdstGetSetParam.uParam.lValue` (ubiS32) carry pointers (refs.c,
    cam.c:1076, sons.c:73…); the AI nodes are data: widened node or table of 32-bit handles;
  - memory of the designer variables: `fn_ulSizeOfDsgVar` (ai_interp/dsgvar.c:262) counts 4 bytes per pointer,
    offsets `ulOffsetInDsgMem` read from the file: to be recomputed at loading;
  - MMG allocators (mmg.c:145-157), ai_engine/memory.c, AGO2: chaining in ubiU32;
  - `SND_tduRefEvt` = ubiU32 containing a pointer (snd.h:15).
- **Unions in the data**: `IPT_tduKeyWordParam` (ipt.h:32) and `lParam`: to be converted element by element according to
  the type, not with a single template.
- **Hard-coded sizes and offsets** (about twenty): blocks.c:18-21 and 50, blocs_objet.c:89-114, gli_dx8.c:2013,
  copies of 0x70 bytes (gli.c:1374, 2479, 2764), systeme.c:171-172, misc.c:505-506, anim.c:238, hie.c:1529,
  gam_viewport.c:381, cam_shooter.c:378, cam.c:3796; byte arrays standing in for structures (sect.h:69-72 read
  in zdx.c:441, 546, 661; gam_object.h:255).
- **Arithmetic modulo 2³²** imitated for fidelity (always.c:22, gli.c:840, isi.c:36, geo.c, col.c, hie.c): ordinary
  loops in native.
- **ABI**:
  - `long` (49 occurrences, outside structures): correct in LP64, not on 64-bit Windows;
  - plain `char` (about thirty places, e.g. `cChannel` compared with 255): the bench compiles for powerpc-linux,
    char NOT signed; x86 and Apple arm64 have signed char. The native build must keep the verified semantics
    (`-funsigned-char`, or explicit ubiU8/ubiS8 types) — to be confirmed against the behavior of CodeWarrior;
  - libm (sin, cos, atan2, pow… ~100 calls): results different from MSL in the last bit;
  - protection.c:34 and 97 reads words of the executable: to be neutralized; functions6.c:93 reads a byte of a function
    pointer.

## Proposed priorities

1. Pointers in the AI data (nodes, values, dsgvar, SAI): dedicated types and accessors, ~200 lines.
2. Layout: `R3_CHECK_OFFSET` reserved for the file layout; native layout checked by `offsetof`
   in the translator; hard-coded sizes replaced; allocators in `uintptr_t`.
3. Unions in the data, converted according to the type.
4. Small points: little-endian reads, char, `uintptr_t`, protection, modulo 2³² tricks.
5. Automatic detection in the bench: x86_64/aarch64 build with
   `-Werror=pointer-to-int-cast,int-to-pointer-cast,int-conversion -Wshorten-64-to-32` and `R3_CHECK_OFFSET` forced,
   plus an i386 build to guarantee that only the pointers change the layout.

## To be checked

- compressed octree indices (col.c:914, int.c:854): same stream on PC, only the count to byte-swap?
- re-reading of `MNC_g_ulLastChecksum` (sum of the words of the raw .lvl, depends on the byte order);
- signedness of `char` in CodeWarrior for the cases not covered by the bench.

## Loading a level: what depends on pointers and byte order

Listing from wave 9 on `PLD_fn_vLoadLevel` (0x160bc0, `src/pld/pld_load.c`, verified on 15 constructed scenarios).
It is the work list of the future native loader.

1. **0x160d48 / 0x160e68**: first word of the transition zone = pointer (window management).
2. **Raw copies driven by `PLD_g_stBinaryInfo`** (table of the sizes of the file, to be translated field by field):
   0x160d64 / 0x160e7c / 0x161924 (`uwList604Size`, 12-byte anchor: 2 pointers and a count), 0x16165c
   (Always), 0x1616f8 (ObjectTypes: 3 anchors), 0x16180c (families), 0x161894 (always active persos), 0x161adc
   (SAI: 2 pointers), 0x161c88 (matrices of the persos of the fix: reals only); 0x1617f4 skips 12 bytes.
3. **0x160de0 / 0x160efc**: `PLD_tdstTransitionWorlds`, 5 pointers and a word stored in
   `GLI_BIG_GLOBALS->ulUnknown5a594` (pointer or value: to be established).
4. **0x160f70, 0x161b78**: transition objects (a count and 3 pointers, in two different orders).
5. **0x161030**: level header (words +0x00 checksum, +0x10 data version, +0x44 flag;
   the address +0x14 is kept as is as a date); **0x161138**: path of the vignette, `uwCharSize` × 1024
   bytes — 260 on PC, the only layout difference between Mac and PC.
6. **0x1612e8**: 32-bit word of which only the low byte is kept (`GAM_g_bFreezeEngineAtReinit`): byte-swap the
   word before truncating.
7. **0x161338 / 0x1613e8 / 0x161440**: count n, (1024 − n) texture pointers, (1024 − n) channels on 32 bits.
8. Isolated pointers: 0x1614b4 (light map), 0x1614d8 (BIG+0x5a594), 0x161510 / 0x161578 / 0x1615e0
   (5 worlds), 0x161638 (sub-map), 0x161778 (4 pointers), 0x1617e0, 0x1619c8.
9. **0x1619dc**: 52-byte block `PLD_tdstLevelMisc` (words, pointers, 2 bytes + 2 of padding, identifiers,
   counts, table pointer).
10. **0x161bcc**: count then material pointers; **0x161c28**: for each perso of the fix, pointer, matrix
    of 84 bytes (21 reals), word, byte and 3 of padding.
11. **0x162098 / 0x162280**: animation banks (`PLD_fn_vReadAnimationsBanks`): 20-byte slots with
    a pointer at +8, then words; the family bank zones start with 44 skipped bytes.
12. **0x1623ac / 0x1623e8**: **byte offsets that are not relocated** (absent from the `.ptr`): each word designated contains
    a 32-bit identifier replaced in place by a pointer (`PLD_tduSoundEventSlot`). In 64-bit: translate
    the offsets and widen the slots.
13. **0x160c34**: `PLD_g_p_vFixMemory`, 24-byte blocks (`PLD_C_ulSavedLinksSize`) = hierarchy links
    (5 pointers and a count), probably filled when the fix is loaded: to be replaced by the `sizeof` of the native links.
14. Hard-coded offset: `VIG_g_stVignetteStructure.szVignetteName[1024]`, second half of a 0x800-byte field.

## Native skeleton (2026-12-09)

`tools/native/build.sh [DOSSIER]` compiles all of `src/` for arm64 (macOS), attempts the link and classifies the
missing symbols (`tools/native/inventory.py` → `build/native_inventory.tsv`, `build/native_missing_functions.tsv`).

**Compilation: the 238 files compile**, with one reservation: 31 structures have a size frozen by a
`_Static_assert` at their 32-bit size. These assertions are neutralized for this skeleton only.
- List: `static_sizes.txt` in the output folder.
- Examples: `HIE_tdstSuperObject` 128, `GEO_tdstGeometricObject` 92, `GLI_tdstZNodeBlock_` 176,132,
  `LNK_tdstLinkActor` 5,304, `AI_tdstBatchEntry_` 36.
- These are allocation sizes written as constants, or arrays of blocks. In 64-bit, `sizeof` will be needed, or
  a layout translated at loading for the structures read from the files.

**Link: 1,552 undefined symbols**, no duplicate symbol.

| Category | Count | What is needed |
|---|---|---|
| Globals of the original | 1,218 | Generator from the data section of the fragment. Only 214 have a non-zero initial value; 45 contain relocated pointers (≈ 2,100 to the data, ≈ 900 to the code: function tables); 41 are 4 KB or more. |
| Game functions not written | 241 | See below |
| System imports | 85 | Port layer: Win32 (windows, GDI, registry, .ini files, threads, critical sections, clock), D3DX (textures). Direct3D 8 itself goes through COM objects, not through imports. |
| `R3_…` services | 7 | `R3_New`/`R3_Delete`, `R3_MemMove`, `R3_ByteSwap…`, `R3_Unlink`: trivial. |
| Other | 1 | `GAM_g_szVignetteCntName`, global absent from the registries. |

**The 241 functions not written, by family:**

| Family | Functions | Bytes |
|---|---|---|
| Game logic, to be written | 135 | 147,168 |
| Sound, usnd layer: interface only | 53 | 14,640 |
| libpng and libjpeg: to be linked, not decompiled | 34 | 11,152 |
| Display and window, port layer | 15 | 2,784 |
| Video, port layer | 4 | 2,816 |

In the game logic, the largest are:
- `AGO_vAddParticleContd`, `AGO3_vAddPart`, `AGO_vDisplayPart`, `AGO_vCreatePart` (particles);
- `GLI_fn_vCreateSpecialValueForElementOfObject`;
- `DrawToby`;
- `MEC_fn_vCollideBaseMechanic`, `MEC_fn_vSwimObstacleManagement`;
- **`PLD_fn_vLoadFix`** (loading of the fix);
- `GLI_vDisplayLifeBars`, `GLI_vDisplayBigBossLifeBars`;
- `fn_vInitMenuPages`, `PLA_fn_bDoAnimPlayerForCharacter`, `fn_vOneTrame` (engine tick);
- `DEMO_fn_vReadAndTreatAllExtendedFlag`, dead code.

The bench did not see them as missing: it calls the original for any function that is not recompiled.

## Port layer (`port/`, started on 2026-12-09)

`port/` is compiled only in native (`tools/native/build.sh`). It is linked to the real libpng and the real libjpeg.

**System layer** (`port/sys/r3_sys.h`, decision of 2026-12-09):
- threads, locks, conditions, waiting and clock go through this interface, with one backend per platform:
  `port/sys/posix/` today;
- some platforms create threads only through a proprietary API (PS Vita: `sceKernelCreateThread`…). The
  rest of the port, the Win32 emulation included, therefore never calls pthreads or the API of a platform;
- the backend is chosen at build time: `R3_SYS=posix tools/native/build.sh`;
- minimum thread stack: 8 MB, because of the 426 KB of locals in `GLI_vSendEITToSpriteGenerator`.

**Win32 threads and time** (`port/win32_sync.c`, on top of the system layer):
- `CreateThread`, including threads created suspended;
- semaphores, including the drawing one, created by `R3_hCreateSemaphore`;
- reentrant critical sections;
- `WaitForSingleObject`, `Sleep`;
- `timeGetTime` and the performance counter. The counter is stored high word first, like the Mac port
  (`_stTimerCount`);
- `GetLocalTime`, the Win32 strings, `GlobalAlloc`.

**Files and paths**, on top of the system layer, which also carries the primitives for files, folders and
locations:
- `port/r3_path.c`: translation of Windows-style paths. It handles the drive, mixed `\` and `/`, and a virtual current
  folder (`chdir`, `getcwd`, `SetCurrentDirectoryA` never change that of the host). Case is
  resolved component by component.
- Virtual executable `C:\Rayman3\Rayman3.exe`. `\Rayman3\…` corresponds to the data folder (`R3_DATA_DIR`,
  otherwise the folder of the executable). `\Rayman3\SaveGame` and `\Rayman3\Options`, as well as any other absolute
  path, correspond to the user's folder (`R3_USER_DIR`, otherwise `~/Library/Application Support/Rayman3`
  or the XDG folder).
- `port/win32_files.c`: `fopen` and related functions, `_open`/`_read`/`_close`/`_filelength`, `FindFirstFileA`,
  `_findfirst` from MacDoze, `GetModuleFileNameA`, `GetVolumeInformationA`.
- In native, `src/platform/r3_port.h` renames the file functions of the game to `R3_fopen`… (section `R3_NATIVE`).
  The C library of the host stays intact for libpng and the others.
- The decorated names of the C++ classes of the port (`R3_GetMacGame`…) are used only by the bench: in native, `port/` defines
  the readable name.

**Window and inputs** (SDL3, decision of 2026-12-09):
- `port/host/r3_host.h`: host interface (window, modes of the main screen, events, keyboard in DIK
  codes, mouse, controllers, vibration). The full-screen modes of the screen (distinct sizes, at least 640 × 480) are
  those offered by `CDisplayManager` and by the mode enumeration of the fake Direct3D; without a screen ("dummy" driver),
  a default list. Backend `port/host/sdl3/`, chosen by `R3_HOST` in `tools/native/build.sh`. Nothing other than the
  backend calls SDL.
- `port/win32_window.c`: messages, `GetAsyncKeyState`/`GetKeyState`, `MapVirtualKeyExA`/`ToAsciiEx` (tables
  DIK ↔ virtual keys, character according to the host's keyboard layout), cursor, title, rectangles. The GDI (restoration
  image when focus is regained) has no effect.
- `port/dinput8.c`: DirectInput 8 at the positions of the game's method tables (`src/ino/ino.h`).
  - Devices: one keyboard, one mouse, and one controller per host controller, with range and dead zone of the axes.
  - Constant force rendered by the vibration of the host.
  - GUIDs and `c_dfDI*` formats served as `R3_IMP_…` imports.
- `port/glue/r3_glue.c`, glue on the game side, compiled with the headers of `src/`: `main`, which does what
  CMacGame did before calling `WinMain` (wave 16, `src/main/main_v16.c`): the real startup of the game (window,
  drawing semaphore, initializations, Direct3D, main loop). Focus is reported at each `PeekMessageA`;
  closing the window becomes a `WM_CLOSE` passed to the game's procedure.

**Rendering** (`port/render/r3_render.h`, reworked on 2026-12-10 from the trace of the game's calls):
- interface: B8G8R8A8 textures (creation, update of a rectangle, render targets), compact state of the fixed
  pipeline (`R3REN_State`: blending, depth, faces, stencil, alpha test, fog, lighting, 4 texture stages
  with their samplers), transformations, viewport, lights, material, vertex layout
  (derived from an FVF or from a two-stream declaration), drawing (vertices and indices in memory, optional buffer
  identities), clearing by rectangles, presentation, readback of the back buffer. Direct3D enumerations
  kept. Common services: `port/render/common/` (PNG of the captures, zlib only).
- backends: `vulkan` by default (`R3_RENDER` of `tools/native/build.sh`, which reads `port/render/vulkan/build.sh`:
  shaders compiled by glslc into the output folder, Vulkan headers and loader); `null` (counts the
  calls, `R3_RENDER_STATS=1`).
- `port/render/vulkan/`: Vulkan 1.1 without dependency on macOS (MoltenVK: portability extension enabled if
  advertised); instance, surface and size in pixels through the host (`R3HOST_Vulkan…`, `R3HOST_WindowPixelSize`); without a
  surface, off-screen rendering. An uber-shader (`r3_fixed.vert/.frag`) emulates the fixed pipeline from one
  uniform block per draw; pipeline cache by key (layout, primitive, blending, depth, stencil, faces);
  circular vertex, index and uniform buffers per frame in flight (2); textures sent through a staging
  buffer before the frame; off-screen back buffer at the game's resolution, copied with scaling into the
  swapchain. Validation: `R3_VK_VALIDATION=1` (with `DYLD_FALLBACK_LIBRARY_PATH=/opt/homebrew/lib` under Homebrew).
  `r3 --help` (or `-h`, `port/glue/r3_glue.c`) summarizes folders, ini settings and useful variables, then exits
  without starting the game.
  Port settings (`\Preferences\Rayman3Port.ini` in the user's folder, section `[Rayman3]`,
  `port/win32_config.c`): created at the first launch with all the keys at their default value and commented
  (Width, Height, BitDepth, VideoOption0, FullScreen, MaxFPS, ShowFPS, AdaptiveSync, FrameRateLimit, LanguageCode, PCVideosDir,
  FilmsDir, VideoSource, the Xbox effects, TexturesAlpha32, TexturePack); an existing file is never touched by the port. `--set Clé=Valeur` (or `--set=Clé=Valeur`,
  repeatable) replaces a value for this launch only, without writing the file; if the game writes the key during
  play (options menu, full screen), its write wins. An unknown key is reported and applied;
  a malformed option stops the launch (code 2) before any file is created.
  Settings of a pack (`reglages_pack.ini` at the root of the data, same section, written by `tools/pack/r3pack.py`
  except in the faithful profile): a key absent from the user's file is looked up there before the default value, and
  the file created at the first launch takes its values from it; a choice of the user always wins (a
  key already written, even at 0, is not replaced: delete it, or delete the file, to take that of the pack).
  `XboxGrading=1` (or `R3_XBOX_GRADING=1`): "restored" grading of the baked lighting of the Xbox;
  `XboxDataDir` (or `R3_XBOX_DATA_DIR`): extraction of the Xbox version, whose `.spc` files give the tint of each
  level; when empty, the `.spc` files are looked up in the game data (`GAMEDATABIN/<niveau>/`, where a pack puts them); `R3_XBOX_GRADING_TRACE=1` displays the file read and the number of colors adjusted
  (`port/glue/r3_xbox_grading.c`, `shaders_hd.md` §6).
  `ShowFPS=1` (or `--set ShowFPS=1`): frames presented per second and average duration of a frame in the title of
  the window ("Rayman III — 60 images/s (16.7 ms)", images/s = fps), updated twice per second (`port/glue/d3d8.c`, title
  suffix held by the host: `R3HOST_WindowSetTitleSuffix`).
  `R3_VK_NOVSYNC=1`, `R3_RENDER_STATS=1` (frames per second, backend and GPU time, pipelines and duration of
  their creation), `R3_VK_NOSPEC=1` (non-specialized pixel shader), `R3_VK_NOLOADCLEAR=1` (clears by
  `vkCmdClearAttachments` only); the last two for comparison.
- `port/glue/d3d8.c`, game side: emulation of Direct3D 8 with the method tables of `src/gli/gli_dx8.h`,
  translated to the interface (modified texture levels converted and sent at the first draw that binds them, state
  built at each draw, shader declarations, texture render targets, `GetFrontBuffer` by readback).
  Trace: `R3_D3D_STATS=1`. Captures: `R3_RENDER_CAPTURE=n1,n2,…` and `R3_RENDER_CAPTURE_DIR`. Textures:
  `R3_D3D_TEXDUMP=dossier`.
  - Source images of `D3DXLoadSurfaceFromMemory` in 16 and 32 bits read as big-endian words (convention of
    the Mac's Direct3D wrapper, "IndirectX"; the 8888 GF files of the Mac arrive as A, R, G, B); 24 bits as R, G, B (big-endian word, GF planes stored in reverse).
    `R3_TEX_NATIVE_WORDS=1` for data in host words (PC data: to be checked).
  - Zero stride in `DrawPrimitiveUP`: size of the current FVF, like IndirectX (copy quad of `gli_2d.c`).
- Trace of the menu (menumap, 600 frames): `DrawIndexedPrimitive` only (plus 14 `DrawPrimitiveUP`), triangle lists and
  strips; FVF 0x144 (2D: XYZRHW, diffuse, 1 set; 200 draws per frame), 0x352, 0x312, 0x112, 0x002
  (shadow volumes), two-stream declaration (position, normal, 3 sets; color in stream 1); textures R8G8B8,
  A8R8G8B8, X8R8G8B8 (128 to 512, 5 to 10 levels, managed); blends ZERO/ONE, SRCALPHA/INVSRCALPHA, DESTCOLOR/SRCCOLOR,
  ONE/ONE; depth LESSEQUAL/EQUAL/ALWAYS; stencil INCR/DECR (shadows); stages: MODULATE, SELECTARG1/2,
  MODULATE2X (stage 1, light map), coordinates 0 to 2 and texture matrices (COUNT2); linear fog
  per vertex; one directional light (a single lit draw, the others in precomputed colors). No texture render
  target, no palette, no `CopyRects` in the menu.
- Checked against the rppc captures (`$R3ENV/run/shot4.png`, `menu0.png`, 1024 × 768): title screen and main
  menu rendered correctly (mean difference 4.8 and 2.6 out of 255). Remaining: the 3D background of the title screen darker
  than the reference (precomputed vertex colors, to be studied on the data side; geometry and textures conform);
  depending on the launch, the game does not draw this background (non-deterministic sequence, outside rendering).
**Sound** (`port/sound/r3_sound.h`, decision: usnd is not decompiled, interface only):
- `port/glue/snd.c`, game side: the 53 functions of the usnd layer that the game calls (actor types, actors,
  channels, handles, semaphores, volume lines, jingles, theme, microphones), well-formed objects where `src/snd/snd.c`
  walks through them;
- abstract sound layer (banks, events, buses in dB, voices, 3D, listeners, markers); backend chosen by
  `R3_SOUND`: `sdl3` by default, or `null` (silence; a voice is "in progress" until the next frame);
- catalog, behaviors to preserve and 64-bit points: [`docs/en/son_usnd.md`](son_usnd.md).

**Already written** (`port/r3_services.c`):
- `R3_New`, `R3_NewArray`, `R3_Delete`, `R3_DeleteArray`;
- `R3_MemMove`;
- `rand` and `srand` from the MSL (linear generator, seed 1). The game depends on the exact sequence: the C library of the host must not provide them.
- `CByteSwap`. The PC files are little-endian: nothing to do on a little-endian host. `ApplyTemplate` remains to be written for a big-endian host.
- `R3_Unlink`, with path conversion.

**Points to settle for the image libraries:**
- `png_check_sig` no longer exists in recent libpng: use `png_sig_cmp`.
- The reference code calls `jpeg_CreateCompress` with the 32-bit version and structure size of the original (356 bytes). A relay is needed that builds the structure of the host library.

**Still to be provided** (98 system imports at the link of 2026-12-09), by family:

| Family | Imports | Target |
|---|---|---|
| Threads and synchronization | `CreateThread`, `SuspendThread`, `ResumeThread`, `SetThreadPriority`, critical sections, `WaitForSingleObject`, `ReleaseSemaphore`, `Sleep`, `GetCurrentThreadId` | pthreads |
| Time | `QueryPerformanceCounter`/`Frequency`, `timeGetTime`, `GetLocalTime`, `CTimeUtilities::GetTimeInUS` | `clock_gettime` |
| Files and paths | `FindFirstFileA`/`NextFileA`/`FindClose`, `_open`, `_read`, `_close`, `_filelength`, `_access`, MacDoze `_findfirst`/`_findnext`/`_findclose`, `SetCurrentDirectoryA`, `GetModuleFileNameA`, `GetTempPathA`, `GetWindowsDirectoryA`, `GetVolumeInformationA` | POSIX, Windows paths converted |
| Configuration | `Get`/`WritePrivateProfile…` (.ini files), `RegOpenKeyExA`, `RegQueryValueA`, `RegCloseKey` | .ini parser; simulated registry |
| Window, messages, GDI | `DefWindowProcA`, `PeekMessageA`, `TranslateMessage`, `DispatchMessageA`, `PostQuitMessage`, `UpdateWindow`, `SetWindowTextA`, `SetForegroundWindow`, `GetClientRect`, `GetWindowRect`, `GetDC`/`ReleaseDC`, `BeginPaint`/`EndPaint`, `BitBlt`, `DrawTextA`, `SetTextColor`, `SelectObject`, `CreateCompatibleDC`/`DeleteDC`, `GetObjectA`, `MessageBoxA` | **SDL** (decision of 2026-12-09; SDL3 preferably); the GDI text is used only for the loading screen |
| Inputs | `GetAsyncKeyState`, `GetKeyState`, `MapVirtualKeyExA`, `ToAsciiEx`, `LoadKeyboardLayoutA`, `GetKeyboardLayoutNameA`, `GetCursorPos`, `SetCursorPos`, `DirectInput8Create` (then COM objects) | **SDL**, presented to the game as DirectInput 8 (keyboard, mouse, controller, force feedback through SDL haptic) |
| Rendering | `D3DXCreateTexture`, `D3DXCreateTextureFromFileA`, `D3DXLoadSurfaceFromMemory`, `D3DXGetErrorStringA`, `glPixelStorei`, `gluScaleImage` (remains of the Mac port); Direct3D 8 through COM objects | rendering abstraction (Vulkan/MoltenVK) |
| C++ classes of the port | `CMacGame` (`GetMacGame`, `GetGameFlag`, `GetLanguageCode`), `CString`, `CDisplayManager::GetResolution`, `IndirectX::IdxSystem::SetMode`/`IsInMode` | rewritten in C |
| Strings | `lstrcatA`, `lstrcpyA`, `lstrlenA`, `stricmp`, `strcmpi`, `strupr`, `itoa` | trivial |
| Process | `ShellExecuteA`, `WinExec`, `GlobalAlloc`/`GlobalFree`, `GetModuleHandleA`, `CloseHandle`, `__msl_filelength` | to be studied (launch of a link or of the configuration program) |

In addition:
- sound: 53 functions of the usnd layer, interface only;
- video: 4 `VIDSPE_…` functions;
- display: `GLI_DRV_xInitDriver`, `GLI_fnv_SetModeByString`, `GAMITF_…`;
- `main`.

## Native loader: study (2026-12-09)

Study with no code change. Measurements made on the Mac data (`fix`, `intro_15`, `wood_11`, `menumap`) and on
two rppc snapshots: `snap/01012a90_0` (Intro_15) and `snap_v9d/01028eb0_0` (Wood_11). Scripts in the session's
scratchpad (temporary folder: to be moved into `tools/`
if the study is followed up):
- `snapmem.py` reads the memory of a snapshot; `zones.py` gives the loaded zones (`MNC_g_a_pvAreaBegin/End`);
- `relog.py` relocates a .lvl the way MNC does and compares it with the snapshot's memory;
- `refs.py` and `refs_globals.py` count the words outside the zones (globals, heap) that point to a zone;
- `fixdir.py` simulates the cursor of `PLD_fn_vLoadFix`;
- `mesures.py` gives the share of pointers, the targets and the ranges without pointers;
- `layouts.py` produces the i386 layouts of all the structures in `src/` (clang, 1,175 structures);
- `walk.py` types the pointers of the .ptr by walking the graph (options `--strict`, `--ovr`, `--diag`).

### 1. Data used in place, data rebuilt

**Almost everything is used in place.** The zone is a dump of the engine's memory: the loader reads with the cursor
only a small directory of roots, then the game follows the pointers.

- **Relocation alone reproduces the game's memory.** After relocation by the .ptr, the zone is identical to the
  snapshot, except for the words the game wrote afterwards:

  | Zone | Size | Pointers (.ptr) | Words modified by the game | Of which relocated pointers rewritten |
  |---|---|---|---|---|
  | fix | 3.85 MB | 18,563 | 2,911 (0.29%); 3,271 in the 2nd snapshot | 16; 19 |
  | intro_15 | 7.48 MB | 39,167 internal, 381 external | 10,820 (0.55%) | 471 |
  | wood_11 | 6.44 MB | 41,071 internal, 321 external | 9,315 | 508 |

  The rewritten pointers are mostly hierarchy links: the zones are the live state of the game.
- **Directory read with the cursor**:
  - fix: 0x51b8 bytes (20,920 bytes, 0.52% of the zone);
  - level: 0x2418 bytes (0.12%), including 1,024 bytes of vignette path and the texture table.
- **Rebuilt, that is, copied from the zone to globals** (`PLD_M_vReadStruct`, `PLD_fn_vCopyBlock`), less than
  25 KB per zone:
  - `FON_tdstGeneral` (20 bytes);
  - `IPT_tdstInput`: 6,876 bytes in the file, but **5,848 in the C header** (1,028 bytes missing);
  - debug inputs (256), `RND_tdstRandomStructure` (220), fonts (2 × 4,786), `VID_tdstVideoList` (24),
    identifiers of the menu texts (524);
  - `tdstAlways` (28), `tdstObjectType` (36), 12-byte anchors (families, always active characters, list 604),
    `SAI_tdstInternalStructure` (8), matrices of the characters of the fix (84);
  - animation bank slots (20 × 13 per bank) and their parallel words.

  Almost all of them contain pointers to the zone: they are converted field by field, like the rest.
- **The rest is referenced in place**: 99.5% of the fix and 99.9% of a level. In the Intro_15 snapshot, 2,318 words
  of the data section (428 globals) point to a zone. Examples:
  - `AGO2_g_a_ucMemHeap` 517, `GLI_g_a_p_stTextures` 208, `A3D_g_a_stPlayanimTempGeo` 199;
  - `GAM_g_a_hGeometricObjects` and `GAM_g_a_hGeometricRLI`, 162 each;
  - `COL_g_stGVForCollision` 117.

  About 13,000 words of the heap come on top.
- **Types in place**: the whole game world. Hierarchy (`HIE_tdstSuperObject`), engine objects and their 11 blocks,
  families, states, animations, AI (models, behaviors, nodes, designer variables), geometry (objects,
  elements, vertex and index arrays), materials, textures, lights, sectors, collisions, SAI, cinematics,
  menus.
- **Volumes, measured without types**:
  - pointers take up 1.8 to 2.4% of the bytes;
  - **84 to 88% of the bytes are in ranges of at least 256 bytes with no pointer and no pointer target**: bulk
    data (vertices, indices, normals, UVs, animation keys, octrees);
  - the part dense in structures makes up 12 to 16% of the bytes, i.e. 0.5 to 1 MB per zone;
  - distinct targets: 12,141 in the fix and 28,000 to 30,000 per level. Between 19 and 69 targets are not aligned
    on 4 (strings, 16-bit arrays).
- **Touch-ups made in place after loading**, to be redone on the native structures:
  - `fn_vInitMaterialAfterBinaryLoad`;
  - sound event identifiers replaced by addresses, through tables of non-relocated offsets (fix and
    level);
  - external pointers of each level (≈ 412): ≈ 405 written into the transition, 32 words into the fix (wave 18; the study said 321 to 381 in the fix), restored at unload. The unload also
    tests whether a value falls within [start, end] of the zone;
  - hierarchy links set aside (24 bytes per object);
  - parallel data of the animation banks.

### 2. Typing every relocated pointer

**The .ptr is a perfect completeness oracle.** Every relocated word must belong to a pointer field of a typed
instance. Conversely, a pointer field is 0 or a relocated word. Only one exception: 0xcdcdcdcd, uninitialized
memory dumped as is (8 words in the fix, 166 in intro_15, for example
`tdstBrain.hLastCollidedGoThroughMaterial`), to be translated to NULL. `walk.py` applies this shape check to each
instance and rejects those that fail.

**Method evaluated**: walk from the roots of the directory (simulated after `PLD_fn_vLoadFix` and
`PLD_fn_vLoadLevel`), with the i386 layouts of the headers. Share of the .ptr pointers reached:

| Zone | Headers alone, no heuristic | + guessed arrays (name of the neighboring count, `T**`) | + 25 annotations of `void *` fields |
|---|---|---|---|
| fix | 10.0% | 16.2% | 21.7% |
| intro_15 | 14.9% | 15.7% | 45.3% |
| wood_11 | 17.6% | 18.4% | 48.0% |
| menumap | 9.4% | 10.1% | 33.9% |

With the annotations, the typed instances cover a third of the bytes of a level.

What blocks, in order of effect:
- **`void *` handles**: 399 of the 1,338 pointer fields of the headers. The real type appears in a comment or in a
  cast: `hLinkedObject`, `hLocalMatrix`/`hGlobalMatrix`, `tdstObjectsTableElement.h_Target`,
  `tdstState.h_LinkedMechanicsIdCard` and the transitions, `p_stScriptAI`… Twenty-five annotations take a
  level from 16 to 45%.
- **Polymorphic fields, which require a discriminant**:
  - `hLinkedObject` according to `ulTypeOfLinkedObject`;
  - geometric elements according to `d_xListOfElementsTypes`;
  - AI nodes according to `ucType` (union `lParam`);
  - parameters of `IPT_tdstKeyWordElement` (unions);
  - bounding volumes (sphere or box);
  - Zdx lists of the collisions and unions of `SECT_tdstSector`;
  - `SAI_tdstListEntry.p_vData`, which points to any field and whose save copies N raw bytes. In
    64-bit, the size changes when the targeted field is a pointer.
- **Array lengths**: absent from the C types. Guessing them from the name is dangerous. One wrong count and
  one bad annotation (`hVisualSet` taken for a geometric object) produced 665,000 false instances. The
  shape check detected it. Explicit annotations are needed, or an end rule for terminated sequences
  (AI node trees).
- **Partial headers**:
  - 336 `aUnknown`/`aPad` fields;
  - `tdstTransition` is 13 bytes, 12 of them unknown, which carry 231 pointers in the fix;
  - several partial views of the same structure: `GEO_tdstVisualSet_`, `MOR_tdstVisualSet_`,
    `tdstPlayanimVisualSet`, `SCT_/PLA_tdstVisualSetView_`;
  - `IPT_tdstInput` too short (see point 1).

  The shape check also points out errors: a pointer in `MAT_tdstTransformation.eType`, or a list of
  dynamic lights with a wrong count.
- **Typing by the target**: only a supplement. Among the pointers not reached, 13 to 23% point to the start of an
  instance already typed.

**Verdict**: the method works, and it verifies itself thanks to the .ptr. But describing all the types is most of
the work. Estimate: 150 to 250 types and 150 to 300 annotations (real type, discriminant, length). Raymap, an external
OpenSpace reader not consulted here, shows that a complete typed read of Rayman 3 is possible.

### 3. Byte order

- **Mac (PowerPC)**: the zones and the .ptr are read in place, in native big-endian. MNC and PLD swap nothing.
  Only the formats that are little-endian on both versions are swapped: .cnt, GF, sound banks (usnd) and
  saves (`CByteSwap`).
- **Little-endian host with the Mac data**: every scalar of the zone must be swapped according to its size, **including
  the 85% of bulk data** (reals, 16-bit indices, color and string bytes). A blind
  swap is impossible: about 30% of the words are not 32-bit words. So the type of the
  elements of each array is needed as well. These arrays are almost all reached by typed pointers that come with a count,
  so the same schema is enough.
- **PC data on a little-endian host**: no swap. The .lvl and the .ptr are read as little-endian. Only
  the translation of the pointers remains. A big-endian host with the PC data is the mirror case of the Mac.
- **`MNC_g_ulLastChecksum`**: to be computed on the words in file order, whatever the host. The comparison
  with the level header only does a `printf`.

### 4. Strategy

| | (a) Full translation | (b) Hybrid: bulk in place, structures translated | (c) 32-bit handles (accessors) |
|---|---|---|---|
| Principle | Native copy of every instance, bulk included | The zone buffer stays (bulk used in place, swapped if needed); the structures with pointers (12 to 16% of the bytes) are copied into native layout; a table file offset → native address is used to retarget all the pointers, interior ones included | Zones and heap of the game in a reserved arena of less than 4 GB; pointer fields as 32-bit offsets (`R3_PTR32(T)`); MNC unchanged |
| Typing required | Complete, extent of the bulk included | Complete for the structures with pointers; type of the bulk elements only for the Mac data on a little-endian host | None for the pointers; complete for the byte order |
| Game code | Unchanged (native pointers) | Unchanged; cursor readers kept, connected to the table | 1,338 fields to change; up to ~31,000 `->` to examine; heap addresses written into the zones, hence HMU in the arena; contrary to the decision taken |
| Memory | Zone copied in full | +12 to 16% | Unchanged |
| Risk | Bulk wrongly bounded | Forgotten pointer, but detected by the .ptr | Huge diff in `src/`; Mac data on a little-endian host still to be typed |

**Recommendation: (b).** It keeps the decision taken (translation at load time, native layout, no 4 GB
limit). It limits the translation to the pointer-dense part and does not touch the game code. Its completion
criterion is automatic (the .ptr). (c) would avoid the typing only with the PC data, at the cost of all the code.

**Plan in verifiable steps**, about 4 to 6 waves:
1. **Schema** (½ wave): `walk.py` becomes `tools/donnees/schema/`.
   - i386 layouts (file) and native ones (clang x86_64/arm64, for the translator);
   - annotation file: real type of the `void *`, discriminants, lengths, end rules;
   - criterion per zone: 100% of the .ptr entries claimed, 0 shape rejects, no incompatible overlap.
2. **Complete fix** (1 wave): AI, inputs, fonts, menus, animations, `IPT_tdstInput` completed, `tdstTransition`.
   Criterion: 18,563 pointers out of 18,563.
3. **Levels** (1 to 2 waves): hierarchy, geometry, sectors, collisions, lights, cinematics, SAI. Criterion on
   the 61 Mac levels and 61 Mac transitions, then on the PC data (the same schema, only the 260-byte path changes).
4. **Bulk for the Mac data on a little-endian host** (½ wave): type of the elements of each array reached. Check:
   round trip big → little → big identical, and no byte of the zone without a type.
5. **C loader** (1 wave), generated from the schema:
   - one arena per zone and the mapping table;
   - external pointers written into the fix and their restoration, with the range test of the unload redone on
     the arena;
   - sound event offsets and links set aside, translated through the table;
   - sizes of the SAI entries in 64-bit;
   - `PLD_fn_pvReadPointer` and the structure copies connected to the translated directory.
6. **Structure by structure verification** (½ to 1 wave):
   - the reference Python translator is first compared with the rppc snapshots. The raw relocation is already
     identical to within 0.3–0.6%, and those words are the ones the game writes;
   - then each native instance is compared field by field with the snapshot of the same level. Scalars swapped if
     needed; pointers compared through the table (native address → (zone, offset) = value in the snapshot − start of
     the zone); words written by the game excluded;
   - then the C loader is compared with the Python translator (same graph, same values);
   - finally, boot of the native build up to the menu.

**Main risk**: steps 2 and 3 (unknown fields carrying pointers, polymorphic fields). No omission goes
unnoticed, since the .ptr names every word to process. However, the code or the assembly must be read for
each discriminant and each length.

### Native loader, step 1: type schema (wave 17, 2026-12-09)

Schema in `tools/loader/schema/*.py` (base, objets, geometrie, ia, fixe), measured by `tools/loader/walk.py ZONE`.
Each annotation cites the function that reads the field; the shape check (a relocated word falls in a pointer
field, a pointer field is 0, 0xcdcdcdcd, a declared sentinel or a relocated word) no longer rejects any
instance.

| Zone | Before | After |
|---|---|---|
| fix | 21.7% | **100%** (18,563 pointers) |
| intro_15, wood_11, ballmap | 45 to 48% | 99.9% |
| menu_00 | 42.2% | 99.6% |
| 114 readable zones (levels and transitions) | — | 99.54% of 1,803,233 pointers, 0 rejects |

Exact roots (order of the cursor reads) for the fix, the levels with and without transition memory
(`transit.lvl` not empty) and the transition zone; no relocated word of the directory is outside the roots (115 zones).

Headers made more precise without changing the assembly (asmdiff: 0 modified): transitions (`tdstTransition`: brother, target
state, state to reach), animation bank slots (stack size, number of elements), `IPT_tdstInput`
(0x1adc bytes: the fix copied 6,876 of them into a global of 5,848, an overflow in native), outline of the geometric
objects, static lights of the sectors (8-byte nodes), sound material (identifier, not a pointer),
collision volume of the physical objects, texts and languages of FON, list of the demo superobjects, face count
of the octree.

Remaining, for the next steps:
- roots of the transition zones (only 12 to 34%) and animation banks of the families (zones `ani%d`);
- sound event offsets not relocated (209 in the fix, 1,176 in intro_15): fields to widen and to
  recompute after translation;
- targets interior to the directory (anchors of the cameras and of the main characters);
- `AI_fn_vInsertDsgVarValue` copies pointer variables (types 13, 15, 20, 22, 23) as 4 bytes: truncated in
  64-bit; `GLI_BIG_GLOBALS->ulUnknown5a594` receives a texture pointer in a `ubiU32`;
- a few `void *` with unknown targets (nodes 21, 26, 28, 31, 35; variables 14 and 23; SAI copies).

Libjpeg: in native, `src/fil/fil.h` takes the host's `<jpeglib.h>`; the source and the destination on a file of the
game (`jpeg_stdio_src/dest` of the original) are in `port/glue/jpeg.c`.

### Native loader, wave 18 (2026-12-10): complete schema, 64-bit truncations, reference translator

**Schema**: 123 zones (fix, 61 levels, 53 transitions with pointers, 8 without): 99.996% of the 1,821,796 relocated
pointers reached, 99.99% typed, no instance rejected; transitions from 48.7% to 100%. The transition zone
is pointed to only by its level: walk.py takes as roots the typed pointers from the level to it
(`ROOTS_EXT`). External pointers (`MNC_tdstPtrExternal`, 412 per level) read: about 405 are written into the
transition (transition objects → level objects), only 32 words into the fix. There is no
`ani%d` animation bank (neither Mac nor PC): the families are in banks 0 (fix), 1 and 2 (level). New globals of
walk.py: `DSGBUFS` (design variable buffers: offset, type of each variable), `ARRAYS` (scalar
arrays), `EXTS`. Remaining: `PLD_tdstLevelCharacters.p_vUnknown00`, 62 SAI copies of pointer type (type of the
targeted variable, in another zone), 2 mechanics cards of type 0, 55 relocated words in orphan blocks.

**64-bit (src/, identical assembly)**: design variables at native size (pointers, `tdstList`,
arrays with the word `AI_tdxDsgVarWord`), SAI and list copies, `p_stTexture5a594`, pointer arrays allocated at
4 bytes per element (links, geometry, waypoints, files, saves), sound event fields as an
identifier / address union. check64: 3 problems, all of them the in-place relocation of `mnc.c`.

The native loader will have to:
- recompute `ulOffsetInDsgMem` and `ulSize` of each `tdstDsgVar` (alignment 8) and rearrange the three buffers
  (`p_cDsgMemDefaultInit`, `p_cDsgMemBufferInit`, `p_cDsgMemBuffer`) variable by variable;
- after the sound banks are loaded, for each offset of `PLD_g_d_ulFixSoundEventOffsets` and
  `d_ulSoundEventOffsets` (the first `ulNbTransitionSoundEvents` target the transition), read the u32 identifier
  from the file, find the native address of the field (pointer member of the union) and write
  `SND_fn_pstGetBlockEventFromId(id)` there;
- handle 0xffffffff (sentinels) and 0xcdcdcdcd (NULL) in the pointer fields.

**Reference translator** (`tools/loader/translate.py ZONE`, native layouts `native_layouts.py`): fix and
intro_15 (with transition and fix) translated to arm64; self-check without errors (fields and pointers
read back; the round trip to 32-bit big-endian gives the zone back, except for the 0xcdcdcdcd). Native size: +29.5%
for the fix, +20% for intro_15 (bulk left in the buffer; 65,000 and 48,000 units copied, mostly
AI nodes). Missing: rearrangement of the design variable buffers.

**C loader (next step)**: `gen_loader.py` generates the table of types and fields (≈ 300 types, ≈ 3,000 fields)
from the schema and the two layouts; the annotations with a function become ≈ 20 manually written C
functions; the cursor readers are kept (`PLD_fn_pvReadPointer` goes through the table); specific passes
(design variables, sound events, external pointers); check: image of the C loader compared
byte by byte with that of translate.py. Estimate: ≈ 1,500 generated lines, ≈ 600 written manually.

### Native loader, wave 19 (2026-12-10): C loader, PC data

**C loader** (`port/loader/`, C standard library only): engine `r3_loader.c`, 21 manually written
rules (`r3_loader_rules.c`) and tables generated from the schema by `tools/loader/gen_loader.py` (475 types,
1,453 fields, 177 annotations; `r3_loader_tables_<cible>.c`, arm64 and x86_64; a modified Python rule stops the
generation and names the C rule to review). Image byte-for-byte identical to that of `translate.py --dump` on the
62 Mac zones (fix and 61 levels with transition, under AddressSanitizer and UBSan) and the 62 PC zones
(`tools/loader/ldrtest.c`, `build_ldrtest.sh`, `ldrcompare.py`). Times: fix ≈ 50 ms, intro_15 (the largest
level, transition included) ≈ 90 ms. The design variable buffers are rearranged (native sizes,
alignment 8; `ulOffsetInDsgMem` and `ulSize` rewritten) in the C and in `translate.py`.

Interface (`r3_loader.h`): `r3l_world_new(ordre, taille du chemin)`, `r3l_load_fix`, `r3l_load_level` (level and
transition together), `r3l_apply_externals` / `r3l_restore_externals`, `r3l_unload_level`, `r3l_addr` (file
offset → native address), `r3l_read_pointer` (cursor readers), `r3l_zone_contains`, `r3l_sound_events`.

**PC data**: walk.py and translate.py also read the PC data (`--pc`); byte order detected per zone;
a single structural difference, the path in the level header (1,024 bytes Mac, 260 PC). 123 PC zones:
99.997% of the pointers reached, no instance rejected.

Remaining: 804 sound events (out of 29,894) fall in untyped bytes (4-byte field); 56 orphan relocated
words; size of the pointer SAI entries; `PLD_g_stBinaryInfo` sizes taken from the Mac.

**Integration into the game (next step, under `R3_NATIVE`)**:
1. `MNC_fn_pcLoadAreaWithAllocator` / `PLD_fn_vLoadLevel`: `r3l_load_fix`, then `r3l_load_level` and
   `r3l_apply_externals`; zone ranges through `r3l_zone_contains`; checksum on the bytes of the file.
2. Cursor readers (`pld.h`): the cursor remains a file offset; `PLD_fn_pvReadPointer` →
   `r3l_read_pointer` (advances by 4); structure copies from `r3l_addr` with the native size, the cursor advancing
   by the size in the file; header path 1,024 or 260.
3. Unload: `r3l_unload_level` (restores the external pointers).
4. Sound events: after the banks, loop over `r3l_sound_events` (`*(void **)slot =
   SND_fn_pstGetBlockEventFromId(id)`).

### Wave 20 (2026-12-10): the C loader connected to the game

**The native game loads the fix and the first level (menumap and its transition) with the C loader, then runs in
the game loop** (engine, AI, null display and sound), and reloads the level when the scripts ask for it, without
crashing (400 s under AddressSanitizer; 90 s without). Mac data and PC data (test tree). Log:
`R3_LOADER_VERBOSE=1` (fix ≈ 50 ms, menumap ≈ 67 ms; 0 rejects, 0 orphans, all the sound events set);
`R3_LOADER_CHECK=1` (read checks: date of the fix, textures, languages, texts).

Integration (under `R3_NATIVE`, PowerPC assembly unchanged): `port/glue/r3_zones.c` (single world, byte
order detected, checksum on the file, cursor readers, sound events, unload);
`src/mnc/mnc.c`; `src/pld/` (`PLD_fn_pvReadPointer` advances by 4, structures copied from `r3l_addr` at their
native size, header path 1,024/260); `tools/native/build.sh` builds `port/loader` (`R3_LOADER_TARGET`).

Fixes found by running:
- loader: strings and scalar arrays of the bulk typed (they were swapped as 4-byte words on the Mac data);
- link aliases wrong in native (same PowerPC code, different structures): 13 accessors written with
  their real type (`port/glue/r3_accessors.c`); `gen_aliases.py` will have to limit itself to functions without memory access;
- globals too small (`M2D_g_a_stPages`: 35 pages; `PLD_g_stLevelObjectList`: 20 objects); partial views whose
  padding hid pointers (`SCT_tdstSectorInteractions`, `GEO_tdstViewportView`, `GAM_tdstSectorView`,
  `FIL_tdstConcatFile`, `IPT_tdstKeyToTest`, `IPT_tdstJoyButtonCode`); `fil.c`: 8-byte `long *` in native;
- table functions of the design variables and of the fields written for native (`#ifdef R3_NATIVE`);
  guards on the null entries of the AI and AGO3 tables (reported once);
- **decompilation error** (not in the original): `fn_p_stDotOperator` and `fn_p_stAffectOperator` (×2)
  raised the "field not found" error when reading the field returned 1; the original (0x6a390, 0x69994,
  0x69b20: `clrlwi.` then `bf eq`) raises it when it returns 0. Fixed for all targets, verified at the bench;
  the random bench did not go through this path.

Open problems:
- overflows reported by ASan: `szCommandLine` (`main_v16.c`), 128-byte copy in `GLD_bCreateViewport`
  and `viewport_v7.c`, `fn_vInitSoundStruct`, `fn_vInitDeadLoop`, `INO_fn_wLinkMouseWithGLD`, `INO_fn_lMouseAxis`;
- 25 headers with partial views with padding to review; unwritten functions encountered: procedure 681,
  functions 173 and 175, AGO3 methods, `fn_ulDynamSizeOf`, `fn_ulBrainSizeOf`, `fn_ulMSWaySizeOf`,
  `fn_vSectInfoCopyClone`, `fn_ucSetFieldOrientation`, `fn_ucSetFieldSystemDate/Time`;
- only one transition zone at a time; restoration of the external pointers without the range test;
- PC data: `tex16.cnt` / `tex32.cnt` absent (PC: `tex*_1.cnt`, `tex*_2.cnt`, to be merged); `drivers`, `Mac Strings`
  absent from the PC tree; `\lightmap\lm.gf` not found. **Settled on 2026-12-12**, section "PC data";
- sound: the 3D of the SDL3 backend is waiting for the superobjects to stop going through 32-bit integers in the game's
  callbacks.

Batch evsons (same wave): the 804 untyped sound events were in `SECT_tdstSector` (+0x9c transition
value, +0xa0 transition music, as an identifier/address union); a partial view with offsets wrong in
native is replaced by the real structure. The 55 orphan relocated words are typed (per-vertex transparency: 8
lists in the Mac data, 4 read; sprite description). 100% of the pointers reached on Mac and PC, 0 rejects.

**SDL3 sound connected** (2026-12-10): `R3_SOUND=sdl3 tools/native/build.sh`; the glue sets the language of the voices
(code of the Mac port: 01 fr, 02 de, 03 it, 06 es, otherwise en) and adds `R3SND_StopAll` to the general stop. The native
game runs with this backend (menumap, 40 s, audio driver `dummy`). `tools/native/run.sh` sets `SDL_AUDIO_DRIVER=dummy`
by default (no sound on the speakers unless asked for). The default backend of `build.sh` remains null.
**Read-only data**: the game opens its levels for reading and writing (MNC, 0x8002) without writing to them; `_open`
falls back to read-only for an existing file (CD, protected installation).

### First games played (2026-12-10)

Feedback from the user on the playable version (Vulkan, SDL3 sound), and fixes:
- **Crash on a new game** (after entering the name): AI functions that find no perso
  wrote a "null" on 4 bytes (`uParam.lValue = 0`); the 8-byte pointer kept the high half of a
  previous value. Macro `AI_M_vSetNullRefParam` (null pointer in native, same code in 32-bit) in 18 places; the
  scripted game goes as far as Intro_10. Other fixes along the way: globals too small in native, partial views
  with 32-bit offsets, hard-coded allocation sizes, face edges translated by the loader, transition
  zone kept until the next unload, `SetTexture` which keeps a reference (D3D8).
- **Scripted input** (`R3_INPUT_SCRIPT=fichier`, SDL3 backend): `T down|up|press TOUCHE`, `T text CHAÎNE`,
  `T focus out|in`, `T quit`; T in seconds, in frames (`120f`) or relative (`+0.5`).
- **Yellow logo and vignettes**: the copy surfaces (Ubi Soft logo, vignettes, AGO images) arrive as PowerPC
  words like the rest of IndirectX; `gluScaleImage` swaps them.
- **Title screen music stuck on 1 s**: minimal virtual machine for the themes (initialization and
  `GetNextPart`, 803 themes executed) and gapless chaining of the parts. Remaining: fade between themes, outro
  part, markers; the theme is paused when moving to the menu (to be confirmed on the original).
- **Title screen camera frozen in the cave**, then a trajectory that sank into the ground:
  - `fn_p_stCloserWPInGraph` (functions 173 to 180) and `fn_p_stMultiPlayerProcedure` (procedures 680 to 692), never
    written before, are written and verified (`src/ai_fn2/graphes_v21.c`);
  - partial view `GAM_tdstCineListView` with 32-bit offsets: "cinematic in progress" always true in native, the
    camera management was never called (`gam_engine_loop.c`, real structures);
  - **decompilation error**: `fn_p_st3DProc` passed the rotation to the dynamics when there was a
    channel; the original (0x62df4) does it when there is none. Fixed for all targets, verified at the bench.
  The camera orientation and the Direct3D → Vulkan conventions were checked (no flip).
- **Crash on closing**: `ReleaseSemaphore(NULL)` (the game resets the drawing semaphore to NULL on closing
  then releases it); returns "failure" like Windows.
- **Crash in the camera collision** (`COL_fn_vCollideStaticElementSpheresWithStaticOctree`, a few
  seconds after the title screen is loaded): two arrays of the octree had no length in the loader's
  schema, and their untyped bytes were swapped as 4-byte words on the Mac data:
  - `COL_tdstOctree.d_xElementBasesTable` (16 bits per element): only the first entry was read correctly, the
    second was for example 36,096 instead of 141, hence a read and a write outside
    `COL_g_d_lOctreeFaceStamp`;
  - `COL_tdstOctreeNode.d_xFaceIndexList` (number of faces then packed indices of one or two bytes): indices scrambled.
  Rules `_octree_bases` (largest element index of the leaves + 1) and `_octree_faces` (length of the list) in
  `schema/geometrie.py` and `r3_loader_rules.c`. The reference translator also translates `aPad1c` as a pointer, as
  the C loader already did (the comparison passed with an older `ldrtest`).
- **Red lums blue, bluish forest**: the 24-bit textures (GF 888, most of the sets and characters)
  had red and blue exchanged. The Mac GF loader (`FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture`)
  stores the planes of the file (B, G, R[, A]) in reverse in each pixel: A, R, G, B in 32-bit, but R, G, B in
  24-bit, which IndirectX read as a big-endian word. `D3DXLoadSurfaceFromMemory` now also swaps the
  3-byte pixels (`port/glue/d3d8.c`, `r3d_lLoadSurface`). The 8888 textures of the menus and the copy surfaces
  (logo, vignettes) were not affected.
- **Missing dialogues and end of Intro_10 never reached** (Murfy flies off out of the set):
  `fn_p_stMiscFuncOnTypeOfWP` (0x46650) and `fn_p_stMiscProcOnTypeOfWP` (0x591c0) read their first argument with
  a "list of types" view (`WP_tdstTypeOfWP`). It is actually a graph: the original walks `WP_tdstGraphNode`
  (next +0, point +0x0c, type +0x10). In 32-bit it is identical; in native the key was read in the low half
  of `hFather` and the type of a point was always 0. The events of Murfy's flight are carried by the types of the
  nodes (graph of 143 nodes): `CheckCapabilities(MiscFuncOnTypeOfWP(graphe, point), n)` starts the lines
  `VD_IN10_Murf_01_xx` and the texts, and bit 15 (node 113) starts `cine_intro10_01` then the end. The two
  functions are rewritten with the real types (PowerPC assembly unchanged, asmdiff). The end requires steering
  Murfy at the fork of node 24: to be confirmed by playing. **Confirmed by playing on 2026-12-13.**
- **Superimposed music**: at the start of a level, the theme is requested twice in the same frame (initialization
  loop, then procedure 758). The SDL3 backend now plays the role of the theme manager (a single
  audible theme, GetFadeLength fade or takeover at the end of a part, OnStop).
- **3D sound enabled by default** in the SDL3 backend (`R3_SOUND_3D=0` for flat sounds): the sound objects are
  pointer-sized integers throughout the game. Without 3D, all the positioned sounds played at full
  volume everywhere.
- **Tool: direct loading of a level** (`R3_LEVEL=<niveau>`, native only). `-level:` still has no effect: the
  Mac port does not fill the command line. With `R3_LEVEL`, once the first level (menumap) has been in game for
  200 engine frames, the glue (`port/glue/r3_glue.c`, before each engine frame, when the messages are pumped) requests the level
  change as a script would (`GAM_fn_vAskToChangeLevel`), only once; nothing changes in `src/`. Example:
  `tools/native/run.sh 150 journal R3_LEVEL=Intro_15` (log: `[R3_LEVEL] menumap -> Intro_15`).
- **Crash at the start of the next level (Intro_15)** in `CAM_fn_bIsMaterialIgnoredByCamera`: the "absent" collision
  material is 0xFFFFFFFF in the data (word not relocated, zero-extended in native), but `cam.c`,
  `functions3.c` and `conditions2.c` compared it with `(GMT_tdstCollideMaterial *)-1`, which is 0xFFFFFFFFFFFFFFFF in
  64-bit: the camera dereferenced 0xFFFFFFFF. Comparison with `GMT_C_InvalidCollideMaterial` like the rest of the code
  (PowerPC assembly unchanged). Procedure 70, reported as "not written", is `fn_p_stNoneProcedure` (empty).
- **Red lums of Murfy's flight sometimes impossible to catch**: the view `AI_tdstSector` (`ai_fn1.h`) described as
  unknown bytes some list anchors that contain pointers; in native it kept the 32-bit offsets
  and read the number of graphic neighbors and their list in the anchor of the static lights (0 neighbors read in
  Intro_10 instead of 2 to 6). The search for the closest perso (`fn_p_stCode4PersoLePlusProche` →
  `fn_hGetClosestPersoInSector`), through which Murfy catches a lum (AI bit 0x10000000, 2 m at most), looked
  only at the current sector, whereas most of the lums close to the path are stored in a neighboring sector. The same
  view was used for the aiming test (`fn_bPerso1Point1IntersectPerso2Point2`) and the transition identifier (function
  0x39630). View rewritten with typed fields like `SECT_tdstSector` (offsets checked in arm64 and i386,
  PowerPC assembly unchanged). To be confirmed by playing: a lum missed on the first lap can be caught afterwards. **Confirmed by playing on 2026-12-13.** The reset
  of the nodes marked "missed" (type 0x10 → 4) is done only by a macro of Murfy's initial behavior
  (4733576).
- **Sets and lights that appear only at the last moment** (Intro_10 and following): `fn_xGetSectorZFar` and
  `fn_cGetSectorCameraType` (`src/ai_interp/misc.c`) read the sector with a partial view with 32-bit offsets
  (`xZFar` at +0x78). In native, these bytes are the low half of the pointer `stActivityInteractions.hFirstElement`:
  a far plane of about −0.03 instead of 0 (none). `GEO_lCullingBox` then eliminated any box entirely
  in front of the camera: the graphic neighbor sectors (0 visible out of 4,522, against 3,657 out of 4,533 after the fix)
  and their characters (set objects, carried lights) appeared only once the camera had entered their
  box. The camera type of the sector was wrong too. The view follows the native offsets of `SECT_tdstSector`
  (static assertion; PowerPC assembly unchanged). Other partial views of the sector checked (col,
  gam_viewport, sct, think, ai_fn1).
- **Crash in the camera collision, continued** (write to the octree face buffer):
  `COL_g_a_stStaticObstacles` was defined in native with a single obstacle (size unknown to the registry), whereas
  it is the obstacle table of the camera (`CAM_g_d_stCollisionObstacles`) and of the static collision (75 at most,
  end compared with element 76). The 2nd obstacle (0x78 bytes in native) overwrote `COL_g_d_lOctreeFaceStamp`, placed
  right behind, during `COL_fn_vAddInStaticCollisionTable`, between the read and the write of the buffer (ASan:
  global-buffer-overflow). Table defined in native outside the generated block, with 76 obstacles. Once this crash was out of the way,
  the end of Intro_10 revealed other native differences, now fixed:
  - `fn_vSectInfoCopyClone` (empty in the original, 0x188be0) was missing from the block table of the "always" objects;
  - the dynamics was allocated at the 32-bit sizes (`blocks.c`, `dnm.c`: bounds taken from the native layout);
  - `fn_vSimulateMindAllocationFromAnotherMind` carved the mind of an "always" out of the memory that follows the translated
    mind (separate native buffer);
  - the view `AI_tdstCine` erased the high half of a cinematic's `p_stNext`;
  - the view `HIE_tdstPickInfo` read the element and the face in the hit point;
  - the AGO3 blocks were 16 bytes too small (base AGO3_Part of 0x30 bytes in native);
  - `AGO3_DigitalScoreDisplay_vDesInit` (0x288f0) was absent: written from the assembly, **not verified at the
    bench** (global state to be supplied). `Process` and `Display` of the counter are not written: the end-of-level
    score screen is not displayed yet.
  The reporting of null methods covers the 2,048 AGO3 slots (beyond 1,024 it filled the log
  to the point of cutting the game off). The signal handler (`R3_TRACE_EXIT=1`) displays the faulting address and pc, lr, fp; in
  its stack, the line after `_sigtramp` is the lr (the fault is in the called function or just after the call).
- **Glide (helicopter) far too slow in Intro_15**: the "speed" field of the AI (`fn_ucGetFieldSpeed`,
  0x6be80, field 2) read the dynamics as raw floats at the 32-bit offset +0x3c (`p_xSpeed[15..17]`); in native,
  the pointer `m_pCurrentIdCard` shifts what follows by 4 bytes and the Z component read was the X speed. In helicopter mode,
  Rayman imposes vz = −4 + (vz + 4)·0.95ⁿ (`fix.lvl`, gravity 0), which must converge to −4 m/s; in native it
  fell at only −0.20 m/s (60 fps), −0.39 (37 fps), and even rose when moving towards +X. Read through the fields of
  `DNM_stDynamics`; measured afterwards: convergence to −4.0 m/s. Same defect in `fn_p_LinkControl` (0x5e620):
  `p_ulDynamics[2] |= 0x40000000` targeted `ulFlags` but wrote the low half of `m_pCurrentIdCard` (reset
  of the mechanics on the next frame). PowerPC assembly unchanged for both. Function 298
  `fn_p_stComputeRebondVector` (0x42180, k·(V − 2(V·N)N), rebound of a speed off a wall) written and verified at the
  bench. For scripted
  games: the jump key is C (DIK 0x2E, `Key_Sauter` of `fix.lvl`); the tutorial at the start of Intro_15 displays
  "To jump, press the jump button." without blocking Rayman (corrected on 2026-12-12: it was first believed to be blocking,
  from a wrong reading of the code; in game, Rayman moves during the display).
- **Effects, targets and score that were not displayed** (broken objects, hoodlums' shots, aiming indicator,
  "+10", counter): the 29 AGO3 method tables had 73 null slots (Process, Display, DesInit,
  Kill_Enabled not written). Without Process, the targets (AGO3_Target, AGO3_OrientedTarget), recreated at each engine frame by
  the AI, never died: the 2,048 places filled up (2,048 "null method" lines). Wave 22: the 73
  methods, plus `GLI_vDrawWorldSpriteWithUVsOrientedOpt`, `GLI_vDrawWorldQuadWithUVsAndFade` and
  `GLI_vDrawWorldQuadWithUVsAndAlpha`, verified by grafting onto real state (100% coverage of the original excluding unreachable
  code): `src/ago/ago3_methods_v22.c`, `ago3_meth_[a-e]_v22.c`, `ago3_init_b_v13.c`, `src/gli/gli_quads_v22.c`.
  Four partial views of AGO3 objects started with raw bytes at the 32-bit offsets instead of the base
  `AGO3_tdstObject` (0x30 bytes in native): that of `DisplayScore` read the state, the material and the position of the
  counter in the wrong place; likewise transition, SphericalRadiance and LinkChainComputing (PowerPC assembly unchanged).
  Diagnostic: `port/glue/r3_ago3.c` (one line per class/null method pair, summary on exit). To be confirmed by
  playing: the digital counter and the end-of-level score screen. **Confirmed by playing on 2026-12-13.**
- **Tool**: `build.sh` runs `gen_globals.py --apply` on the shared tree when linking fails; if a
  file being written does not compile, the generated global blocks of dozens of files are emptied or
  regenerated differently. With several agents, build in an isolated copy or with `R3_BUILD_PASS=2`.
  Since 2026-12-23, this regeneration is disabled by default (`R3_REGEN=1` to ask for it).
- **Opening cinematic of Intro_15 silent, then camera frozen on Murfy**: the sequence chains
  `cine_intro15_01a` to `01d` (started by `NIN_ODA_MultiCineTextLcher`); 01d (42 to 70 s) has no camera channel,
  the camera is forced there by the AI (ODA_Director and Murfy, SetForce 620/621). Three native differences fixed
  (PowerPC assembly unchanged):
  - `fn_vPlayEvent` read the target of the cinematic events with a 32-bit view (0x174 unknown bytes then a
    pointer): the event never reached `CINE_tdstCine_.ulLastEvent` (AI function 239), Murfy's lines
    and the texts did not start. Now uses `CINE_tdstCineActor_.p_stCine`;
  - `r3snd_vObject3D` (`port/glue/snd.c`) truncated the object of the lip channel to 32 bits (crash in
    `fn_bObjectTypeAnimationPosition` on the first cinematic voice);
  - `fn_vStopEngineCinematics` erased the high half of `tdstState.hNextBrother` instead of the animation of the cinematic
    state.
  **Camera frozen on Murfy during 01d, next music never requested**: decompilation error in
  `fn_vPlayEvent` (0x195320): the sound types 0 and 2 of the animation events were swapped. The original
  sends type 0 to `SND_g_lObjectTypeVoice` and type 2 to `SND_g_lObjectTypeSound` (crossed names: the "Voice"
  global carries the sound effects). The loop of Murfy's wings (0x00460006, type 0) arrived on the type of the voices, and
  AI condition 176 ("is a voice playing?"), through which Murfy waits for the end of his line, stayed true.
  Proof in the rppc snapshots: in the original, the wings are on type 1 and type 2 carries only the
  lines; the random bench does not see the difference. Fixed (only `fn_vPlayEvent` changes assembly):
  Murf_08_01 to 08_07, then 005b0006, the "To jump…" tutorial and the return of the camera behind Rayman.
  `mfn_bSoundPlaying` (0x1eaa00) is rewritten from the original, and the actors are inserted at the head as in
  usnd (see son_usnd.md).
- **Saves never written, load menu empty**: the game saves in `GAMEDATA\SaveGame\<nom>.sav`
  (`fn_vSetDataPathsInBinaryMode`); the Mac port redirects this folder to `~/Library/Preferences/UbiSoft/Rayman 3/
  Saved` (`CRayman3Game::GetDirectoryMappings`: "GameData:SaveGame" → "Saved"). Here the path fell in the
  data folder (read-only): `\Rayman3\GameData\SaveGame` now maps to `<R3_USER_DIR>/SaveGame`
  (`port/r3_path.c`). As the current folder is virtual, `FIL_fn_bValidatePath` created nothing: an open for
  writing that fails creates the parent folders under the user's folder (`R3_fopen`). Three native differences
  then corrupted the file (PowerPC assembly unchanged):
  - `SAV2_C_ulElementSize` hard-coded at 24 bytes (48 in native): field name overwritten by its flags and its value;
  - view `SAV2_tdstAIValue` which read the type of the AI parameter at the 32-bit offset +0x0c (+0x10 in native; it is
    now `tdstGetSetParam`): "save max life" and "save current life" written with an unknown type, without a value;
  - game options copied over 36 bytes from `GAM_g_ulDetailsValue`, which in native is a 4-byte global
    distinct from `GAM_g_stOptions` (same address data+0x24c480): wrong volumes on writing, 32 bytes overwritten on
    loading. They go through `GAM_g_stOptions`.
  `fstat` returns the date of the file (word at +0x24 of the MSL's `struct stat`: date displayed and sorting of the load
  page); `fclose` frees the slot of `fileno`. Verified: new game (save written), reload
  through Continue, passage from Intro_10 to Intro_15 (save rewritten); `tools/savetool.py check` gives the file back to
  the byte. Same defect "two globals for one address" not fixed: `GAM_g_p_stMicroInfo` and
  `GAM_g_stMicroList` (data+0x278bb4; `GAM_fn_vChangeCharacterForMicro` would dereference a null pointer).
- **Level not found**: `MNC_fn_hOpenAreaFile` waits for the CD in an endless loop (`fn_TestTheCDLabel` only
  rereads Ubi.ini). In native: message (standard error and SDL box, except with the dummy driver) then exit
  (`R3_vFatalMissingDataFile`, `port/win32_window.c`). Case encountered: in-game menu, Load with an empty list, then
  confirmation (see bugs_originaux.md): level with an empty name (`GAMEDATABIN\\transit.lvl`). Same handling for
  missing loading pictures, textures and demos, where the "insert the CD" request repeated endlessly.
- **Camera frozen sideways after the Intro_15 cinematic, black triangle at the bottom of the screen during the tutorial**:
  decompilation error in `fn_p_stCollisionWP` (condition 86, 0x34d20). The original returns 1 when the perso is
  **inside** the radius of the waypoint (`fcmpo d² − r², 0` then `bf gt` to 1); the C returned the opposite. The random
  bench did not reach the comparison (1 fault-free case out of 4,001) and snaptest does not compare the stack, where the
  result is written. Effect: ODA_Director entered `ODA_rul_Director_ExecuteEffect` from the 4th engine frame and never
  left it; it imposed the camera at each engine frame (SetForce 621, flag 0x2000 never removed). StdCam stayed
  in `CHR_Mario` without moving to `ODA_Mario`, and the imposed camera, under the slope of the ground, showed the underside of the terrain
  (the black triangle). According to the rppc snapshots, the camera of the original goes to `ODA_Mario` (flags 0x4020,
  dsgvar 64 = 3) when Rayman goes from `YAM_C_Init` to `YAM_C_Attente`; this is now the case in native, same
  camera position. Graft on 5 real snapshots (result outside the stack): old code fails, new code identical;
  only `fn_p_stCollisionWP` changes assembly. `CollisionWP` is used by many AIs: the behaviors that
  depended on the inverted value return to those of the original. The X key (`Key_Camera_Look`) switches to
  `ODA_Look`. Diagnostic: `R3_TRACE_CAM=1` (`port/glue/r3_camtrace.c`) writes a line at each change of
  behavior of each actor (model as a Mac offset, to be named with `build/hd/noms_<zone>.json`), of the flags and
  of dsgvars of the camera, and the camera/player position every `R3_TRACE_CAM_EVERY` engine frames;
  `R3_TRACE_DSG=perso:i,j,…` follows any dsgvars.
- **Yellow lums in the sky of Intro_15** (Murfy's cinematic): lums of the manager `FRG_Pickup_Manager_A`
  (NIK_mPickup, `NIK_C_mPickup_DetectFake`), drawn as fake instances
  (`HIE_fn_SendListOfFakeInstanceToViewport`) at the positions of a design variable of type 26 (array of
  vectors, operator 27). The native loader stored each real of an element in its own 8-byte word, whereas
  the game reads the element at `&a_ulData[3 i]` as 3 contiguous reals (`fn_ucGetDsgVarVector`): each vector was
  read (X, 0, Y). Defect common to all the vector arrays of all the levels. Fix: `dsg_word_offN`
  (`port/loader/r3_loader.c`, `tools/loader/translate.py`) keeps the 3 reals contiguous at the start of the 3 words of the element
  (native size unchanged). Tools: `R3_OBJ_DUMP=1` (persos of the world at each captured frame: names, positions,
  state and behavior as zone offsets, to be named with `build/hd/noms_<zone>.json`), `R3_OBJ_HIDE=préfixes|*`,
  `R3_DRAW_PROBE=x,y,r` (draws close to a point of the captured frame); `port/glue/r3_objdiag.c`, `d3d8.c`.
- **Projectiles of the Hoodlums never fired**: decompilation error in `fn_p_st_UserEvent_IsSet` (0x35a80,
  conditions 43 and 44) and `fn_p_stMiscCondition` (0x36290, case 85): the original returns false when storing into the
  design variable fails (`clrlwi. r0,r3,24 ; bf eq`), the C when it succeeded. The shot ("if user
  event 0 of the animation → AGO particle 49 + function 78, always `ODA_CagProjMenuE3`") never went off
  (reproducible on the title screen, shots around frames 620, 900, 1050). Fixed; only these two functions change
  assembly. Random bench and snapshots blind to it; graft with constructed nodes (snap_r4): original 1, old C 0,
  new identical. Condition 43 is used in most levels and in the fix: other effects tied to
  animation events may come back.
- **Murfy shaking during the Intro_15 tutorial** ("To jump, press the jump button."): AI functions
  268 to 270 (`fn_p_stVectorAndAngle`, 0x41be0) were not written; the interpreter skipped their arguments without
  storing anything. `NIN_C_Murfy_MoveInFrontOfRay` (active as long as Murfy's line is playing, condition 176) reverses dsg25
  if |angle(dsg25, dsg26)| > 90 before placing Murfy (`FixePositionPerso`): with a missing result, the direction
  changed from one frame to the next (cycle of 4 frames over ≈ 0.95 m, heading ±1.4°). Function written
  (`src/ai_fn1/maths.c`): normalized vectors (zero below 1e-5), 269 clamped cosine, 268 angle in degrees, 270 clamped norm of the
  cross product; for 268 and 270, argument 3 chooses the component of A × B that gives the sign (0: Z,
  1: X, 2: Y). Bench (2,504 cases) and graft on an Intro_15 snapshot with constructed nodes (385 identical cases,
  97% coverage). Murfy is motionless in front of Rayman, at the position and heading of the original (rppc snapshots). With
  the null sound backend, the behavior lasts only 4 engine frames: build with `R3_SOUND=sdl3` to reproduce it.
- **Game closing on the first ledge grab** (Intro_15, clean exit without a signal): decompilation
  error in `fn_p_stAffectOperator` (0x697a0). After writing an engine field, the original reports
  error 34 when the write returns 0 (read-only field: `clrlwi. r0,r3,24 ; bf eq` at 0x6a12c); the C had
  the test inverted: every successful write of a field (pad, shadow) became a fatal AI error (34 < 67:
  `Erm_g_p_fnCallBackForExit`, then `exit`). In the fix, the first field assignment is `PadGlobalVector` in
  `YAM_C_AccrocheAuBord` (rule 23 of Rayman); then come the `*=` on fields 11 to 16 of `YAM_C_AccrocheRemonte` and
  `PadSector` in `YAM_C_AccrocheTentativesZencours`. Fixed (only this function changes assembly); graft on
  `snap_v6b` with constructed nodes (successful writes and read-only field): new C identical, old C
  fails. The writes of the orientation, the date and the time (null entries in native) return 0, 1 and 1 like
  the original. Tools: `[erm] error N module M …` in the log (the Erm messages are empty in this version);
  `R3_TRACE_FIELD=1` (`port/glue/r3_fieldtrace.c`) displays each field read or write by the assignment
  (number, returned value, value, perso, target, model, rule and reflex), and the line is always written before
  the field error. To be confirmed by playing: grabbing ledges. **Confirmed by playing on 2026-12-13.**
- **Black bars and counter during cinematics (Intro_15)**: both depend on an AI counter, design
  variable 190 of `ODA_Director`. Each launcher `ODA_MultiCineTextLcher` adds 1 to it at the start of a
  cinematic and removes 1 at the end; Murfy's help (`Trigger_Wait` / `Trigger_Help`), `ODA_DemonStratorTxt`, Rayman's
  idle "super-animations" and the camera effects of the Director (bit 29) do the same. The macro
  0x8817c28 of the Director, called only in its rules 2 to 4, starts procedure 565 and sets
  `YAM_GenGratificator.31` to 0 as long as the counter is nonzero (digital counter hidden by
  `fn_p_stAGOProcedure 10028`, command 2); on the return to 0, it starts 566 and shows the counter again. Reported while playing:
  `cine_intro15_02` (wooden door, started by Murfy through `NIN_ODA_MultiCineTextLcher_I3`) without bars and with the
  counter, on a version earlier than the fixes to `fn_p_stVectorAndAngle` and `fn_p_stAffectOperator`. Not
  reproduced on the current tree (cinematics 01, 02 and the switch one, null and SDL3 sound): counter balanced and
  bars present. Tools (`port/glue/r3_hudtrace.c`): `R3_TRACE_HUD=1`, `R3_DEBUG_BIT=perso:bit@trame[;…]`,
  `R3_DEBUG_TP=perso:x,y,z@trame[;…]`, `R3_DEBUG_WHERE=perso,…`, `R3_DEBUG_NOFN=id`; Intro_15:
  `R3_DEBUG_BIT=NIN_ODA_MultiCineTextLcher_I3:33@N` starts 02. For a real in-game state:
  `R3_TRACE_HUD=1 R3_TRACE_CAM=1 R3_TRACE_CAM_EVERY=0 R3_TRACE_DSG=ODA_Director:189,190`. `R3_TRACE_POS=perso1,perso2`
  (`port/glue/r3_camtrace.c`) writes at each engine frame the position, axes, state, behavior and animation frame.
- **Black water around the plateaus of Intro_15** ("almost black" ground): decompilation error in
  `GLI_vAdjustCameraToMirror` (0x173e90, `src/gli/gli.c`). The helper that tests the projected box of the mirror returned
  `minX > maxX && minY > maxY`, always false; the original (`fcmpo … bf gt`, 0x1740c0 and 0x1742f8) returns true when the
  box is not empty. `SCT_fn_vSendSectorWhereIAmToViewportWithMirror` then cut the reflection and the mirror object
  (the surface of the water, an IPO of type 0x40): the background stayed black. Fixed (`GLI_fn_bProjectedBoxIsVisible`): the water
  reflects the sky. Clues: the snapshot `snap/01012a90_0` of Intro_15 is taken in `GLI_fn_vDrawMirror`; before the
  fix, 0 calls to this function.
- **Incomplete water reflection and flickering duplicate surfaces** (Intro_15): decompilation error in the mask
  test before a module is sent, `HIE_fn_bModuleIsDrawn` (`src/hie/hie.c`). The original draws a module in mode A
  (0x00800000) if bit 0x02000000 is set, and in mode B (0x01000000) if it is not (`rlwinm.` on bits 8, 6
  and 7, in 5 functions: 0x1cf930, 0x1cdf70, 0x1cf790, 0x1cf630, 0x1ce8f0). The C required bit 0x02000000 and one
  of the two modes. The reflection of a mirror, sent with the mask minus 0x2100000 (bit 0x02000000 removed, 0x16784c), then
  contained only the AGO particles: no set, no sky (very dark violet water). Conversely, the modules of
  mode B were drawn in normal view on top of their mode A double: patches and depth-fighting points
  on the pillars of the door and the arch. Fixed (`HIE_fn_bMaskSelectsModule`); bench identical to the original on the
  5 functions. Emulating the D24 rounding of the depth was not necessary. Probes: `R3_PROBE_MIRROR=1|2`.
- **Multiple passes fighting each other** (pillars of the door in Intro_15): the game redraws the same geometry (texture,
  next stage, lightmap, second mesh) with ZFUNC LESSEQUAL or EQUAL. Under MoltenVK, the vertex
  shader compiled per pipeline with fast math did not always give the same depth: whole triangles
  flipped from one frame to the next. `invariant gl_Position` in `r3_fixed.vert`. Thin streaks remain where the
  data has distinct, almost coplanar faces.
- **IndirectX capabilities** (snapshots of the original): MaxStreams 8, no D3DPTEXTURECAPS_PERSPECTIVE, nor
  D3DTEXOPCAPS_DISABLE, nor ADDSIGNED/SUBTRACT together (`HEA_g_bCapsOk = WAT_g_bCapsOk = 0`, effect options
  0xfffffffc). The fake Direct3D reproduces them: ripples in the water and light reflections are cut as on the Mac.
  `R3_CAPS_PC=1` returns the capabilities of a PC. The reductions of the Mac textures (sampled points, empty 1×1 level) remain
  in use as in the original.
- **Tools**: `R3_TELEPORT=image:x,y,z[;…]` and `R3_TELEPORT_WHO`, `R3_DRIVERINFO=n` (`port/glue/r3_teleport.c`);
  `R3_PROBE_PIXEL`, `R3_PROBE_WORLD`, `R3_PROBE_MIRROR`, `R3_PROBE_ALPHA`, `R3_D3D_TEXDUMP` on all levels and
  formats (`port/glue/d3d8.c`). Places in Intro_15: plateaus and water (228, 66, 0), arch of the door (262, 50, -4), from
  frame 4100 on.
- **Crash in `fn_p_stIsSoundPlaying`** (AI condition "is this sound playing?", function 0x38460, Intro_15): the
  sound event reference went through `uParam.lValue` and a prototype taking `ubiS32` (`ai_fn1.h`): the address was
  truncated to 32 bits, then dereferenced by `SND_fn_bIsSoundPlaying`. It now goes through `pValue` and an
  `R3_uintptr_t`; in native, `SND_fn_bIsSoundPlaying` finds the glue's event through `R3_SND_pstEventFromRef`
  (like the sound requests). PowerPC assembly unchanged.
- **Crash in `AGO3_vBurryDiedParts`** (Intro_15, faulting address 0x100000010): the method table of an AGO3
  object was overwritten by the smoke of the fists. The Inits of `AGO3_FistSmoke` and `AGO3_TurningFistSmoke` take
  the sprite index modulo 64 for 50 sprites per side (bug of the original, `cmplwi 64` at 0x2d6bc): sprites 50
  to 63 of side 1 fall outside the object, and the walk of Process, which returns to 0 at rank 50, goes beyond it. The booleans
  `a6_bBelow` (0 then 1) landed on the table of the neighboring block (0x100000000), read at DesInit. In native, the indices
  wrap modulo 50 everywhere (`AGO3_M_FistNext`/`AGO3_M_FistPrev`). Other native differences in the AGO2_MEM heap, observed
  by comparing the 64-bit and 32-bit layouts of the AGO3 views: `AGO3_HurricaneUpper` (0x5d0 bytes for 0x4b0 allocated)
  and `AGO3_LightExplosion` (+8) get the space of their native structure; the views of `AGO3_vAddPart` for
  LightExplosion, SnowEffect and LinkChainComputing ignored a pointer placed before their fields. PowerPC code
  unchanged. Tools (`port/glue/r3_agocheck.c`): `R3_AGO_CHECK=1` checks the table of AGO2_MEM blocks before and after
  each step of `AGO_vProcessAllParts` and reports the first inconsistency (engine frame, step, class of the previous block);
  under ASan, the heap is poisoned outside the block data; `R3_AGO_TEST=fist` reproduces the overflow. Remaining,
  as in the original: `AGO3_g_p_vTurningFistSmoke` (raw pointer, stale after `AGO2_MEM_Shrink`),
  `AGO3_SimpleSparks_vInit` (keeps `this` during `AGO2_MEM_Alloc`), and a read outside
  `AGO3_a10_stScoreDigitUV[10]` in `AGO3_DigitalScoreDisplay_vDisplayScore`.
- **Rayman's fists going through walls** (Intro_17, stained glass and ironwork of the tower, curved punch challenge):
  only the first fist thrown after loading hit the set. When an "always" is created,
  `fn_vCollSetCopyClone` (0x181fc0) copies the collision set of the model over 68 bytes, i.e.
  `offsetof(tdstCollSet, a_hColliderActors)` in 32-bit; in native, these 68 bytes stopped in the middle of the pointers:
  neither the privileged zones, nor the collision flags, nor the frequency were copied. On its return, the fist marks
  its ZDM zone 0 "privileged disabled" (procedure 357 of the return macro of `YAM_Poing`); the original erases it on the
  next throw by copying the model again, the native build kept it: empty ZDM object, no obstacle, neither rebound (function 298)
  nor return on a wall. The copy uses `offsetof`. Same defect fixed in `fn_vMSSoundCopyClone`,
  `fn_vStdGameCopyClone` and `fn_v3dDataCopyClone` (16, 100 and 436 hard-coded bytes → `sizeof`, assertions in 32-bit;
  PowerPC assembly unchanged). Measured on the gallery of Intro_17: the fists bounce off the stained glass instead
  of going up to 18 m beyond. Tool: `R3_TRACE_POS_DNM=1` (with `R3_TRACE_POS=?` for the "always" objects); to
  place yourself in Intro_17, `R3_DEBUG_TP=Rayman:x,y,z@trame` (where `R3_TELEPORT` often causes a "game over").
- **Cinematic voice silent at a distance**: the single microphone is that of the camera (`StdCamer`), which follows the cinematic
  camera; it is not the cause. Three differences of the SDL3 backend and the glue with usnd: (1)
  `CWavResObj::f_vSet2DParams` (0x26cd30, same test on PC) applies the 3D volume only to the sounds with flag 8 and the
  panning only to those with flag 0x10; the `VD_` lines in 0x16 or 0x6 (all those of Murfy in Intro_17) are
  never attenuated, the backend cut them beyond 64 m; (2) the attenuation specific to the object (callback 13,
  `fn_bObjectTypeAnimationRollOff`: saturation, background and floor `int2dB(ucRollOffFlag)` of the MSSound) was ignored;
  (3) the audibility by sector is tested on all the microphones with callback 12 (`mfn_bApplySectorActivation`,
  0x1e5b30). `R3_SOUND_TRACE=1` displays the 3D gains of each positioned sound and the refusals of the event semaphore
  (7 for the voices: a voice of Rayman in progress refuses a line, as in the original). Reported case not
  reproduced: to be confirmed by playing. **Confirmed by playing on 2026-12-13.**
- **Music stopped during the game (Intro_20)**: `Play_MIt_Con_01ExploInB` (programs 005b00c0 and 005b0187)
  contains a part of 10 samples (`005b0131`). The mixer finished the theme when a part ended before the
  game thread had prepared the next one; it now outputs silence for the duration of a frame as long as the theme is not
  finished (`OnEndPart` of the original always requests a part again). Of the 799 theme programs listed then (803
  counted again on 2026-12-12, `docs/en/son_banques.md` §4.3), these are the only two with such a short part. `R3_SOUND_STATS=1` reports a theme finished without a successor.
- **Crash in the morphing of Globox (Wood_11, waking of the hoodlums)** (`fn_vStaFree` ← `MOR_fn_vDeleteGeometricObject`
  ← `MOR_fn_xMorphing2`): a free morphed object kept an `hVisualSet` that pointed to the level data. A hardware
  watchpoint on this field pointed to `WPG_fn_lShortestPath` (shortest path of the hoodlums): `a_hClosed` and
  `a_hOpen` (pointers) were allocated at 4 bytes per node and overflowed onto the neighboring blocks of the heap; removing
  an open node moved only half of the bytes. Same defect in the path copy of
  `WPG_fn_hRecursiveBuildBestOrderedPathFromAtoB`. Sizes as `sizeof(WP_tdstGraphNode *)` (PowerPC assembly
  unchanged). Verified under ASan: no more invalid frees, 7,000 engine frames with morphing and hoodlums. In passing, the view
  `MOR_tdstGeometricObject_` (number of points at +0x24) is `GEO_tdstGeometricObject` in native: the compatibility
  checks of `MOR_fn_xMorphing` compared halves of pointers.
- **Crash when reloading a game from a level with fire** (Wood_10, in-game menu F3 → Load; signal 10
  in `FX_FxList_vDeleteAll` ← `fn_vDesInitLevelLoop`): the method table of C_FireFx (`FireFx_g_a_vVtbl`,
  data+0x10108) generated for native had only one null word; the destruction of the fires called the destructor
  (entry 2) outside the array. Tables of C_FireFx and C_BaseFx and their destructors (0xfc250, 0xfb8a0) written in native
  in `src/fx/fx.c`; PowerPC assembly unchanged. Reproduced with scripted input (loading of K, then reload).
- **Dancing teensies too fast (Menu_00)**: `Mic_mDancingTeen` rotates its channels (`fn_p_st3DProc` 240, 243 to 245)
  according to `sin(k·phase)` computed by the DJ (`Mic_mDJ`). The phase advances by 720° per period of 8 musical markers
  (slot 1 read by function 436, emptied by procedure 812). Without markers, the period stays at the provisional
  value of 450 ms instead of about 3.7 s (markers `MbackNNN` every 0.46 s in `MG_Skate_01Ska*`):
  1,634 °/s measured against about 195 °/s expected. Fixed on 2026-12-11: the SDL 3 backend returns the markers of the
  audible theme (`R3SND_MARKER_MUSIC`, label), the glue stores them in the slots like
  `CMusicMarkerNotifTarget::fv_vVarChanged` (see son_usnd.md, § "Markers"), and the loader copies the name of
  the slot as a string. Menu_00, 60 s: variable 3 of the DJ at 3,731 ms (median), i.e. about 193 °/s; the
  `MbackNNN` arrive in slot 1 ("MBack").
- **Diagnostic**: `R3_TRACE_EXIT=1` (call stack at the end of the program and on a fatal signal), `R3_TRACE_EVENTS=1`
  (SDL window events).
- **Transition data / full screen**: the port's `FullScreen` setting is 0 by default (window).
- **Full screen and window** (2026-12-11): `FullScreen=1` in `\Preferences\Rayman3Port.ini` opens the game in full
  screen; ⌘⌃F or ⌥↩︎ (Alt+Enter) toggles during a game (the key of the shortcut is hidden from the game until
  its release: Enter validates nothing), and the choice is saved (`PeekMessageA`,
  port/win32_window.c). Desktop full screen (no change of the display mode): the game always renders at its
  resolution (`Width`×`Height`), and the copy to the screen (`r3v_vPresent`) scales the image, proportions
  kept, black bars. The host layer holds a logical size (the resolution of the game): `R3HOST_WindowGetSize`
  returns it whatever the window (GetClientRect, GetPortBounds, current resolution), the mouse is converted
  to logical coordinates (and `MouseWarp` the other way round). In a window, a size larger than the usable screen
  (resolution in pixels of a Retina screen, such as 3024×1964) gives a reduced window, proportions kept, instead
  of a cropped window. The Vulkan swapchain is recreated as soon as the size in pixels of the window changes.
- **Optimization of the native build**: `tools/native/build.sh` compiles with `-O2` by default (`R3_OPT=-O0` for
  debugging), with safeguards for decompiled code: `-fno-strict-aliasing` (views and words reread under other
  types), `-fwrapv` (signed overflow as on PowerPC), `-fno-delete-null-pointer-checks`, `-ffp-contract=off`
  (no floating-point contraction: the FMAs of the original are explicit). Measured on the title screen: the work of the
  engine and the display goes from about 613 to 62 samples over 10 s (≈ 10 times less processor); scripted
  game up to Intro_15 without a crash (score screen at the end of Intro_10 displayed). The frame rate does not change: it
  is set by the game's limiters (`FrameRateLimit` of the main loop, and above all the adaptive
  synchronization `GLI_DRV_vFlipDeviceWithSyncro`, which busy-waits and settles on half the display
  rate + 20% (36 fps at 60 Hz) as soon as one of the last 59 frames was slow; the fake Direct3D always
  announces 60 Hz). The Vulkan rendering takes 0.4 to 0.7 ms per frame (≈ 400 draws).
- **Frames per second limit**: setting `MaxFPS` of `\Preferences\Rayman3Port.ini` (section `Rayman3`),
  overridden by the environment variable `R3_MAX_FPS`; 60 by default, 0: no limit. Applied at the end of
  each frame (`Present`, `port/glue/d3d8.c`) with the monotonic clock of `r3_sys`; the vertical synchronization of the
  Vulkan backend stays active (`R3_VK_NOVSYNC` to remove it). Measured: 30.0 frames/s with `R3_MAX_FPS=30`.

## Performance, high resolution and risks for the rest of the game (2026-12-11)

Machine: MacBook Air M3 (10-core GPU, MoltenVK), `-O2` version, off-screen rendering (`SDL_VIDEO_DRIVER=dummy`),
level loaded directly (`R3_LEVEL`), Rayman motionless at the starting point.

**Bench tools**:
- `R3_RENDER_STATS=1` also gives the GPU duration of a frame, measured by two Vulkan timestamps (start of the upload
  buffer, end of the draw buffer) read back after the frame's fence, and the number of render passes per frame;
- `R3_REFRESH_HZ=n`: display rate announced to the game (60 by default). The adaptive synchronization
  (`GLI_DRV_vFlipDeviceWithSyncro`) waits as long as the frame exceeds 60% of this rate: with a high value
  (100000), `R3_MAX_FPS=0`, `R3_VK_NOVSYNC=1` and `FrameRateLimit=0` in `Rayman3Port.ini`, the game runs as fast
  as it can (for measurement only: the logic is not made for these rates);
- resolution: `Width` and `Height` of `\Preferences\Rayman3Port.ini` (section `Rayman3`).

**Measurements** (frames/s without a limit; GPU in ms per frame):

| level | 1024×768 | 1920×1080 | 2560×1440 | 3840×2160 |
|---|---|---|---|---|
| Wood_10 | 790 (1.2) | 352 (2.8) | 208 (4.8) | 95 (10.5) |
| Swamp_60 | 616 (1.6) | 256 (3.9) | 149 (6.7) | 109 (9.2) |
| Sea_10 | 803 (1.2) | 339 (2.9) | 203 (4.9) | 94 (10.6) |
| Knaar_70 | 652 (1.5) | 281 (3.6) | 165 (6.1) | 72 (13.8); 45 (22.2) at the end of the series, machine hot |

Other levels in 1024×768: Intro_15 1,299 fps, Sk8_00 1,608, Mount_50 692, Tower_40 1,253, Fact_34 608, Lept_15 647,
Endgame 1,658. About 380 draws per frame, 30 to 60 pipelines, a single render pass per frame.

- **4K holds 60 frames/s** on an entry-level M3, only just on Knaar_70 with a hot machine. The cost is
  **entirely on the GPU** and follows the number of pixels; the processor (engine and Direct3D translation) stays under
  ~1.3 ms per frame on one core, whatever the resolution.
- **Main cause: the `discard` of the alpha test**, present in the single fragment shader for all the
  pipelines. On a tile-based GPU (Apple, and most mobile GPUs), a shader that may reject a pixel
  prevents hidden surface removal: every overlapping layer is computed in full. Trial (shader
  without `discard`, not kept: it breaks the alpha test) in 4K: Wood_10 10.5 → 3.6 ms, Knaar_70 13.8 → 8.9 ms,
  Swamp_60 9.2 → 6.4 ms.
- **Memory**: footprint of about 450 MB in Wood_10 at first; brought down to 245 MB (see "Memory" below).

**Optimization leads**, by expected gain:
1. **Done (2026-12-11)**: two variants of the fragment shader, compiled from the same source (`-DR3_NO_DISCARD`);
   the pipeline key (`bDiscard`) takes the one with `discard` only if the alpha test is active with a function
   other than ALWAYS. Image unchanged by construction: otherwise the shader receives function 8 or 0, for which
   `alphaPass` is always true (captures of Wood_10: differences between old and new rendering of the same order as between
   two runs of the old one, due to the clock; cut-out foliage intact). In 4K: Wood_10 10.5 → 5.3 ms
   (95 → 183 fps), Sea_10 10.6 → 7.6 ms, Knaar_70 13.8 → 10.5 ms (72 → 95 fps), Swamp_60 9.2 → 8.6 ms.
   **Done (2026-12-12)**: fragment shader specialized per pipeline. `r3_fixed.frag` reads its texture stages
   (operations, arguments, transform flags, bound texture, result argument), the specular and the
   fog from specialization constants (`SC_…`); `r3v_vFragSpec` (r3_render_vulkan.c) computes them
   the way `r3v_vFillUniforms` fills the constant block, and they are part of the pipeline key. The
   compiler keeps only the useful path instead of interpreting the four stages at each pixel. Same source,
   same computation: with `SC_SPEC` = 0 (`R3_VK_NOSPEC=1`), read from the block as before. Verified by a temporary
   test that decoded the constants as the shader does and compared them with the block at each draw (Wood_10,
   Swamp_60, Knaar_70, Sea_10, Mount_50, Fact_34, Endgame and the menu: no difference over hundreds of thousands
   of draws) and by captures. Preliminary trial: a shader reduced to texture × color (wrong) brought Wood_10
   in 4K from 13.9 to 1.0 ms, so interpreting the stages was most of the cost.
   Measured in 4K (GPU in ms per frame, machine loaded by another program: absolute values higher than the
   table above, comparison made by alternating): Wood_10 14 → 2.1, Swamp_60 7.2 → 2.2, Sea_10 21.8 → 3.2,
   Knaar_70 24.6 → 4.7. Pipelines: 44 → 65 (Wood_10), 66 → 102 (Sea_10), 42 → 76 (Knaar_70); total creation
   unchanged (Sea_10: 127 → 134 ms, the longest 56 → 41 ms): a specialized shader compiles faster.
2. For modest machines (mobile GPUs, Raspberry Pi 5, handheld consoles): internal rendering at reduced
   resolution and scaling at presentation (the back buffer is already separate from the swapchain image); rings
   sized to the real need (done, see "Memory"); textures in 16 bits (R5G6B5, A4R4G4B4,
   A1R5G5B5, original formats of the Mac data) or compressed (BC1-3, ASTC/ETC2 on mobile); free the main-memory
   copy of the textures that are no longer locked.
3. Pass attachments. **Done (2026-12-12)**: a clear of the whole target before any draw opens the
   pass with `loadOp` CLEAR (eight compatible variants of the pass: color, depth, stencil) instead of
   `vkCmdClearAttachments`, which MoltenVK translates into a full-screen draw; this is the case once per frame
   (1.0 pass per frame, cleared on load). Gain not measurable on a loaded machine (Wood_10 in 4K,
   alternating: 13.8 ms on both sides, before the specialization), image unchanged.
   Not done: `storeOp` DONT_CARE for the depth. When it opens, the pass does not know whether it will be the last
   of the frame on this target (a texture render target, a mirror may cut it and reopen it with
   `loadOp` LOAD); wrong in that case, for a gain of about 33 MB written per frame in 4K.
4. Processor: nothing urgent (≤ 1.3 ms per frame on M3). On a machine 5 to 10 times slower, it stays
   under 16 ms; the busy wait of `GLI_DRV_vFlipDeviceWithSyncro`, however, burned processor time. **Done
   (2026-12-11)**: `QueryPerformanceCounter` (port/win32_sync.c), which this loop rereads, recognizes a series of
   closely spaced reads (16 in a row less than 50 µs apart) and sleeps 250 µs before each of the following ones
   (`R3SYS_SleepUs`); the game code is unchanged, the wait overruns its deadline by at most ~0.3 ms, an isolated
   read is never delayed; `R3_BUSY_WAIT=1` brings back the busy wait. Measured in Wood_10 (13 s, machine
   otherwise loaded): 3.28 → 1.64 s of processor (25 → 13% of a core).

**Risks for the rest of the game** (inventory of 2026-12-11):
- Ten levels from the rest of the game loaded directly (Sk8_00, Swamp_60, Sea_10, Mount_50, Tower_40, Knaar_70,
  Fact_34, Lept_15, Endgame, Intro_15), 35 s each: no crash; only known messages (checksum,
  procedure 70), plus one ERM 73 warning ("not in the list of always active objects") in Knaar_70:
  it comes from the data, not from the port (observed on 2026-12-11): a script there disables the "always active" state of
  `XAP_GlobAccessoire_Bulles`, which is neither in the loaded list (15 persos, consistent: Rayman, camera, Globox,
  generators…) nor marked always active in its own flags (`ucMiscFlags` 0x0e, without 0x40);
  `fn_vChangeDynamicAlwaysActiveState` reports then clears the error, with no other effect, like the original.
  Rayman stays motionless: real play (enemies, mechanisms, cinematics) is not covered.
- The 149 function pointers left null in the native tables ("not in C") all have no effect:
  functions empty in the original (`fn_p_stDummy`, procedures 70 and 151 `DeletePersoFromGame`, `LogFile`,
  `mr r3,r4 ; blr`), functions that no level uses (Bézier and Bt3WP interpolation, ProtFunction, NamesFunc,
  GetCPUCounter, GetXBoxRegion), `SizeOf` field of the object blocks never called, or end of
  `AI_g_a_fnOperatorTable` declared too large (1,164 bytes "up to the next table") which overlaps jump
  tables and the field table, defined elsewhere (`ai_fn2/aides.c`).
- Remaining to do: ~~video playback~~ (done on 2026-12-11, section "Videos"), ~~the outro part of the
  sounds~~ (`GetOutroPart`, done on 2026-12-11, docs/en/son_banques.md). The untranslated texture operations
  (`PREMODULATE`, `BUMPENVMAP`, `BUMPENVMAPLUMINANCE`) are never requested: all the game code
  (`src/gli`, `src/wat`) sets only constants, `DISABLE`, `SELECTARG1/2`, `MODULATE`, `MODULATE2X`, `ADD` and
  `BLENDCURRENTALPHA`, all translated (r3_fixed.frag). `R3_D3D_STATS` listing in eleven levels (Wood_10,
  Swamp_60, Sea_10, Mount_50, Tower_40, Knaar_70, Fact_34, Lept_15, Endgame, Sk8_00, Intro_15): only
  operations 1 to 5 appear, no `BUMPENVMAT` state.

## Memory (2026-12-11)

Physical footprint (`footprint`) in Wood_10, 1024×768: **446 MB → 245 MB**. The Mac configurations recommended
128 MB (minimum) to 256 MB of main memory and 16 MB of video memory.

**Breakdown before** (`vmmap`, `malloc_history` with `MallocStackLogging=1`):
- rings of the Vulkan rendering: 176 MB, reserved in advance and entirely resident (memory shared with the GPU):
  vertices 32 MB, indices 8, constants 16, transit 32, for each of the two frames in flight. Highest measured over
  eleven levels: 3.2 MB of vertices, 0.2 of indices, 0.8 of constants, 7 MB of transit (loads);
- Metal argument buffers of MoltenVK (descriptor sets): about 45 MB;
- GPU images: 37.5 MB of textures (BGRA 8 bits, mipmaps) and the render targets;
- game side (malloc, ~95 MB): engine blocks at the sizes of the original (binary 18 MB, fix temporary 12 MB,
  level temporary 4.5 MB…, ~39 MB), zones of the native loader (fix and level data translated to
  64-bit, ~28 MB), copies of the texture surfaces of the fake Direct3D (~30 MB), vertex buffers (~4 MB);
  the sound weighs almost nothing (~3 MB, streamed).

**Done**:
- rings at 8 MB (vertices), 1 MB (indices), 2 MB (constants), 8 MB (transit) per frame in flight, **grown on
  demand** (`r3v_ulAllocGrow`: buffer doubled, the old one freed at the end of the frame; for the constants, a new
  descriptor set; message `[vulkan] … ring grown`). Previously, a full ring lost the draw
  silently. Verified starting from 64 KB: 26 growths in Wood_10, image complete;
- `MVK_CONFIG_USE_METAL_ARGUMENT_BUFFERS=0` set when the rendering starts on Apple (without overwriting a value from
  the user): −45 MB, and rendering slightly faster (Wood_10 1024×768: 1,272 → 1,614 fps; 4K: 3.6 → 3.4 ms
  of GPU);
- memory statistics in `R3_RENDER_STATS`: rings at their highest, GPU images (current and at their
  highest). Beware: the timestamp pool of the statistics itself costs ~40 MB under MoltenVK.

**Breakdown after** (Wood_10, without statistics): 89 MB of images and private GPU memory (textures 37.5 MB,
render targets, driver), 46 MB of memory shared with the GPU (rings 38 MB), 98 MB of malloc (game, loader,
texture copies), the rest in code and data of the libraries. Other levels: Knaar_70 224 MB, Intro_15
238 MB, Sea_10 273 MB. In 4K, the back buffer and the depth add ~70 MB.

**Measuring**: the macOS allocator returns freed pages to the system when it wants (from a few seconds to more
than a minute after a load; `malloc_zone_pressure_relief` changes nothing): `footprint` gives, depending on the moment,
245 or 320 MB in Wood_10. The game's share is read in the ALLOCATED column of `vmmap --summary` (live memory);
the GPU's share ("graphics") is stable.

**GPU share** (Wood_10, 1024×768, off-screen): 135 MB = 89 MB private (images 37.5 MB, of which ~31 textures and ~6
render targets; ~51 MB internal to the Metal driver and MoltenVK) + 46 MB shared (rings 38 MB, driver ~8).
By resolution: 640×480 131 MB, 800×600 133, 1024×768 135, 1920×1080 148. With a real window, the
swapchain adds ~3 images.

**Texture copies freed** (fake Direct3D, `port/glue/d3d8.c`): a texture level that the game finishes
writing (D3DXLoadSurfaceFromMemory, unlock) is sent at once to the rendering layer and its copy in
main memory is freed; a later access recreates one, empty (the game always rewrites a whole level;
a read back would be reported by `[d3d] texture … read back after its copy was freed`, never seen in Wood_10, Knaar_70,
Sea_10, Intro_15 and the menu). `R3_D3D_KEEPTEX=1` keeps the copies. Live memory of the game in Wood_10: 120 → 95 MB;
footprint peak 382 → 351 MB. The game's textures are in 24 and 32 bits (formats 20 and 21): the 16-bit texture
lead falls through.

**Peaks** (important for a machine without virtual memory): at each load, the private GPU memory rises
by ~45 MB for 1 to 2 s then comes back down (87 → 132 → 88 MB). It is neither our images (the image peak stays at
37.5 MB), nor the clearing of the textures at their creation, nor the batching of the uploads (trials without effect); the rise
coincides partly with the creation of the pipelines. Internal to the Metal driver: specific to macOS, to be looked at again on another
backend. On the game side, the peak comes from the temporary blocks of the load and from the loader's zones.

**Remaining leads**:
- engine blocks: the "binary" block (18 MB) is used by the original's loading; with the native loader, part of
  it might no longer be needed (to be measured before touching it: these are sizes of the original);
- the level data is larger in 64-bit (8-byte pointers): unavoidable (extra cost not measured).

## Games played (2026-12-13)

Confirmed by playing (Mac version, `build/jouer.sh`): end of Intro_10 (Murfy steered to the fork), missed lum
caught on the next lap, ledge grab, cinematic voices at a distance and black bars of the cinematics,
digital counter and end-of-level score screen (cages included); saving and loading; two of Rayman's
powers; introduction movie of a new game. Not yet tried in native: the gamepad, the bosses, the
mini-games and bonus levels, the photo album, the end-of-level movies in their real sequence, the worlds
after Wood_11.

## Adaptive synchronization (2026-12-13)

**Symptom** (reported while playing Intro_17): regular, passing drops of the frame rate. **Cause**: the
synchronization of the original game, `GLI_DRV_vFlipDeviceWithSyncro` (0x1008d0, `src/gli/gli_v8.c`). It keeps the rate
of the last 59 frames (measured before its wait); its floor rate is the lowest of them + 20%, and
if this floor falls between half the display rate and that rate (30 to 60 frames/s), it
sets it to 60% of the rate, 36 frames/s: it then waits until each frame lasts at least 27.8 ms. A single frame
slower than ~50 frames/s (20 ms) therefore holds the game at 36 frames/s for the next 59 frames (~1.6 s), then
it goes back to 60. Measured in Intro_17 at 3024×1964, machine loaded by another program (~3 cores): 59 frames
at 27.8 ms each time, triggered by frames of ~20 ms (engine or limiter delayed by the load), with no
pipeline creation and no texture upload.

**Setting `AdaptiveSync`** (Rayman3Port.ini, 0 by default; `--set AdaptiveSync=1`): at 0, the game's wait is
skipped (`#ifdef R3_NATIVE` around the loop condition; PowerPC assembly unchanged, `asmdiff`: 0 functions
modified) and the rate is held by the port's `MaxFPS` limit and the vertical synchronization; the measurement of the
rates and the rest of the function do not change. The announced display rate was not touched: it
also sets the duration of an engine frame of the game (`GAM_g_ulFrameLengthTicks`) and the pace of the animated textures. Measured (same
level, 45 s, alternating): original 542 frames ≥ 25 ms (phases at 36 frames/s), average 19.5 ms; default
3 frames ≥ 25 ms, average 17.9 ms.

**Remaining**: frames of 15 to 21 ms (average 17.9 ms instead of 16.7), counted in the game's time: probably
the game's own limiter (`FrameRateLimit`, `Sleep` in milliseconds at the end of the engine frame) and the load of the
machine. Not dealt with.

**Tool**: `R3_FRAME_SPIKES=ms` (25 if empty or 1; `port/glue/d3d8.c`) writes each frame longer than the
threshold, with its breakdown (game, presentation, limiter wait) and what happened during the frame
(pipelines created and their duration, textures uploaded): "[spike] frame 805: 23.4 ms (game 2.4, present 0.5,
attente 20.5) ; pipelines +0 (0.0 ms) ; textures +0 (0 Ko)" (attente = wait).

## Built-in profiler (2026-12-13)

`R3_PROF=FICHIER.csv` (`port/r3_prof.c`, `port/r3_prof.h`): one line per frame in the CSV (duration, time of each
zone, memory every 30 frames) and a summary in `FICHIER.csv.txt`, rewritten every 600 frames and on exit:
average, median, 95th and 99th percentiles and maximum of each zone, distribution of the frame durations, 20 slowest
frames with their breakdown, memory now and at the peak. Without `R3_PROF`, a measurement point costs one test.

- **Zones** (main thread only; a zone nested in itself counts once): `moteur` (fn_vEngine and
  AI orders; inside, `ia`, `mecanique`), `echange` (GLD_bFlipDeviceWithSynchro; inside, `sync_jeu`, the wait of
  the adaptive synchronization, `presentation`, R3REN_Present, and `limiteur`, MaxFPS), `affichage` (player
  viewports and overlaid objects; inside, `dessins`, Direct3D 8 translation and submission), `textures` (conversion and upload
  of the modified levels), `pipelines` (Vulkan creation, Metal compilation), `entrees`, `sommeil_jeu` (Sleep of the game:
  FrameRateLimit limiter of fn_vOneTrame), `attente_passive`, `fichiers` (fread of the game), `profileur`. The
  top-level zones share the frame; the rest is `autre`. The measurement points of `src/` (main.c, gli_v8.c,
  col_characters_v8.c) go through `R3_PROF_BEGIN`/`R3_PROF_END` of `src/platform/r3_port.h`, empty outside native:
  PowerPC assembly unchanged (`asmdiff`: 0 functions modified).
- **Memory**: physical footprint (`R3SYS_ProcessMemory`: `phys_footprint` on macOS, the figure of the Activity
  Monitor, GPU memory included; resident memory on Linux), heap of the C library, blocks of the game
  (GlobalAlloc, tracked by the profiler), GPU images and buffers (`R3REN_GetStats`), and the rest (code, drivers,
  MoltenVK, Metal pipelines).

**First reading** (Wood_10, 3024×1964 off-screen, AdaptiveSync=0, 3,000 frames, machine lightly loaded):
- frame: average 18.5 ms (54 frames/s), median 18.3, 95% 20.3; work of the game ≈ 2.6 ms (engine 0.6, of which AI 0.19
  and mechanics 0.10; swap 0.8, of which presentation 0.65; display 1.2, of which draws 0.67); **sleep of the game 15.5 ms**
  (median 15.6, up to 18.8): the FrameRateLimit limiter sleeps ~1.5 to 2 ms too long at each frame, hence 54 and not
  60 frames/s. The port's MaxFPS limiter almost never waits (median 0).
- slow frames: only during loading (textures 51 ms and files 18 ms in a frame of 300 ms).
- memory: footprint 302 MB (peak 354 during loading, frame 270); heap 97 MB, of which game blocks 36; GPU images
  37.5; GPU buffers 38; **rest 130 MB** (182 at the peak: the +50 MB of the load are outside everything that is
  counted, on the side of the graphics driver and MoltenVK).

**Frame rate fixed (same day)**: on macOS, a sleep of 14 ms lasts ~2 ms more (measured: 2.3 ms on average,
3.6 at most, over 200 trials; the "interactive" quality of service class changes almost nothing: 2.0 ms). The
game thread now takes the macOS "real time" policy (`THREAD_TIME_CONSTRAINT_POLICY`, period 1/60 s,
expected computation one third of a period, preemptible; `R3SYS_ThreadSetFramePacing`, called by `port/glue/r3_glue.c`;
`R3_NO_FRAME_PACING=1` to compare): overrun 0.02 ms on average, 0.06 at most. The MaxFPS limiter sleeps until
0.3 ms before the deadline (instead of 1.5) then busy-waits. Wood_10 at 3024×1964: median frame 16.65 ms, 95%
16.66 (60 frames/s; before, 18.3 and 20.3, 54 frames/s), 2,995 frames out of 3,000 under 17.5 ms (the others during
loading); processor time unchanged (17.5% of a core with, 16.9% without, all threads included).

## Memory, second pass (2026-12-13, with the profiler)

Wood_10 off-screen, repeated measurements (`R3_PROF`, `footprint`, `malloc_history` with `MallocStackLogging=lite`).
Beware: an earlier trial "at 3024×1964" was running at 1024×768 (the game had rewritten its ini); the figures
below are verified by the size of the GPU images.

**State before** (3024×1964): footprint 354 MB (peak 410 during loading). Heap of the C library 126 MB: engine
blocks 37.9 (`Mmg_fn_vInitSpecificBlock`, sizes of the original), main-memory copies of the image and the
depth of the Direct3D emulation 34.0 (`r3d_lCreateDevice`), level zones of the loader 30.2 (`zone_open`,
`zone_layout`, `r3l_load_fix`), the rest in small blocks. GPU: images 84 MB (textures 37.5; image and depth
at the size of the screen), buffers 38 MB (rings of 19 MB per frame in flight).

**Done**:
- GPU rings at start 4 MB of vertices, 0.5 of indices, 1 of constants, 4 of transit (instead of 8, 1, 2, 8);
  highest measured 2.3, 0.17, 0.8, 4 MB (the transit empties before growing): **GPU buffers 38 → 19 MB**;
- copies of the image and the depth created only at the first lock (`r3d_p_ucSurfBits`): the heap
  drops by 34 MB, but not the footprint, as these pages had never been written (calloc of a large block: zero pages
  on demand); the address space does drop.

**After**: footprint 331 to 335 MB (peak 385 to 390) at 3024×1964, 284 MB (peak 334) at 1024×768; frame 16.65 ms.
These 284 MB do not compare with the 245 MB of the first pass: `footprint` already gave 245 or 320 MB depending on the moment
("Measuring", above), and nothing shows an increase. The GPU buffers and the heap, measured separately, have dropped.

**What remains, and what was ruled out**:
- ~52 MB of private GPU memory outside our images ("Owned physical footprint (graphics)" 137 MB for 84 of images
  at 3024×1964, 89 for 37.5 at 1024×768): fixed cost of MoltenVK and the Metal driver, independent of the resolution;
  the specialization of the shaders has nothing to do with it (same footprint with `R3_VK_NOSPEC=1`). Only a direct Metal
  backend would avoid it.
- the loading peak (+50 MB) is mostly reclaimable graphics memory ("reclaimable", 44 MB at the peak).
- returning freed memory to the system after each load (`malloc_zone_pressure_relief`): no effect (the
  large blocks are live, not cached); trial removed.
- engine blocks (Mmg manager, HMU module; profiler summary, `R3GLUE_vMmgReport`): 36.4 MB reserved, 15.9
  used at the highest in Wood_10, 17.1 in Knaar_70 (binary 18 MB: 7.2 and 6.2; fix temporary 12: 6.8;
  level temporary 4.5: 1.5 and 3.6; level 1: 0). The blocks are not filled at creation (modes 12 and 13,
  without the fill bit): only the pages touched count in the footprint; reducing the reservations would
  gain only address space on macOS. Useful, however, for a machine where every reservation costs
  (Vita): sizes to be set from these readings, with a margin.
- no leak: over 2 minutes of Wood_10, the heap goes from 90.8 to 91.6 MB in steps then stays stable (caches).
- still to be looked at: the small blocks (45 MB of "Malloc Small" pages).

## Vita port: first steps (2026-12-13)

- **Compilation** (vitasdk, arm-vita-eabi-gcc 15.2, ARMv7 32-bit, newlib): the 279 files of `src/` compile
  with the `_Static_assert` active (the layouts of the original hold in 32-bit); so does the glue, since
  `R3_size_t` is the target's `size_t`; what remained was the POSIX system layer (`PATH_MAX`, `d_type`: Vita layer
  written since, see below), two debugging tools (`dlopen`) and libjpeg (installed since through `vdpm` with
  zlib and libpng).
- **Loader in 32-bit**: ARMv7 tables (`tools/loader/README.md`, "The PS Vita port"); `ldrtest` bench packaged as a `.vpk`
  and run in Vita3K (`tools/loader/vita3k_ldrtest.sh`): **62 Mac zones and 62 PC zones byte-for-byte
  identical** to the reference `translate.py --cible=armv7`; arm64 unchanged (62/62). The Vita3K times (on-the-fly
  translation) say nothing about the console.
- Found along the way: the bench chained the levels without freeing the files read (the loader copies them); on the
  Vita's 192 MB heap, the 15th zone exhausted the memory and the loader read a null pointer (`calloc` not
  checked in `bulk`): bench fixed, allocation checked.
- Vita3K: `~/Applications/Vita3K.app`, firmware 3.74 (Sony's update list), emulated storage
  `~/Library/Application Support/Vita3K/rayman3-fs` (path in Vita3K's global configuration).
- **Vita system layer** (`port/sys/vita/r3_sys_vita.c`, `R3_SYS=vita`): kernel threads (`sceKernelCreateThread`,
  destroyed on exit; what they receive is copied onto their stack, the structure can be freed at once), `LwMutex`
  locks (recursive if needed), `LwCond` conditions created at the first wait with the lock received (they are
  tied to their lock from creation; contract noted in the file, respected by `port/win32_sync.c`), time
  `sceKernelGetProcessTimeWide` and `SceRtc`, `sceIo` files with a 64 KB read buffer per file (newlib
  has only a 1 KB one, and each system call is costly on the console) and positioned reads (`sceIoPread`), which
  also serves the virtual files of the PC data. Folders: `ux0:data/rayman3` (data), `…/user`, `…/tmp`. Minimum
  thread stack 1 MB on Vita instead of 8 (`R3SYS_C_ulMinThreadStack`).
- **System layer bench** (`tools/native/systest.c`, the same for all backends): time, locks, 4 threads and
  conditions (wake-up, timeout), files (chunks of 1 byte to 70 KB, seeks, `r+b`, append, end of file,
  date), virtual files, directories, memory: 77 checks, **0 failures on macOS and under Vita3K**
  (`tools/native/build_systest_vita.sh`, `tools/native/vita3k_systest.sh`). Found by the bench: the POSIX backend
  claimed that `R3SYS_PathMakeDir` succeeded on a *file* of the same name (`EEXIST`); it now checks that it is a
  folder.
- With this backend, all of `port/` (except rendering, host, sound and movies, to be written for the Vita) and the glue compile for the
  Vita, except the two debugging tools that load the original executable (`dlopen`, macOS only).

## The game on Vita: host, build, first launches (2026-12-13)

- **Vita host** (`port/host/vita/r3_host_vita.c`): 960 × 544 screen (the display is done by the GXM rendering; the
  "window" is a non-null token, a null handle being a failure for the game); controls presented as a
  DirectInput gamepad in the order of the game's default settings, read with `R3_DUMP_CONTROLS=1`: △ 0 free look,
  ○ 1 grimace, ✕ 2 jump, □ 3 shoot, L 4 roll, R 5 strafe, SELECT 8 help, START 11 menu, sticks as X/Y and
  Z/Rz axes, D-pad as a hat; the D-pad also gives the keyboard arrows and ✕ the Enter key (menus). Processor at
  444 MHz, GPU at 222 MHz, no sleep. 192 MB heap, main thread stack 4 MB.
- **Log**: `ux0:data/rayman3/user/r3.log`. With vitasdk's C library, each thread has its own standard streams
  (`__getreent`) and they lead nowhere (stdout on descriptor 0, stderr closed); reopening or replacing
  `stdout` does not change what `printf` writes. The main thread receives the file as its standard stream, the writes
  of the other threads to descriptors 0 to 2 are intercepted (`--wrap=_write_r`). **Environment variables**:
  `CLÉ=VALEUR` lines of `ux0:data/rayman3/user/env.txt` (e.g. `R3_RENDER_STATS=1`, `R3_LOADER_VERBOSE=1`).
- **Default settings on Vita**: 960 × 544, 16-bit textures, full screen (`port/win32_config.c`).
- **Build**: `tools/native/build_vita.sh` → `build/vita/rayman3.vpk` (title R3PORT001, 1.6 MB): 314
  files in 26 s, size `_Static_assert` active (the 32-bit layouts hold), function aliases through
  `--defsym`. The two diagnostics of the AGO3 objects (`r3_ago3.c`, `r3_agocheck.c`) also compile (`r3_dladdr.h`:
  no symbol table, raw addresses). Data: `Data` folder of the Mac game in `ux0:data/rayman3`.
  `tools/native/vita3k_jeu.sh` launches the game in Vita3K (data as symbolic links, read-only).
- **Paths**: a path already translated for the host ("ux0:data/…") was taken for a Mac path (volume "ux0")
  and doubled (`ux0:data/rayman3/data/rayman3/Videos`): `R3_bHostPath` keeps as is a path that starts with the
  data folder or the user folder; `R3SYS_PathIsAbsolute` (system layer) replaces the `[0] == '/'` test.
- **Loader in 32-bit, two holes filled** (invisible to the bench of the 62 zones, whose reference had the same ones):
  a structure whose native layout is that of the file was never copied on ARMv7 (0 types to
  copy), and the game reads it in place in the zone buffer with its pointer words from the file: language
  table of `FON_g_stGeneral` at 0x520c (null texts, menus), family list walked with an absurd type
  (8.6 million null reads). From now on, on a 32-bit target, every structure that contains a pointer is
  copied and translated as in 64-bit (`translate.py`, `need`; 173 types), and each relocated word remaining in the
  buffer (outside a unit, or 4-byte unit) receives its native address there, like the relocation of the original
  (`bulk`, mirror `inplace_ptrs` in `translate.py`, list `r3l_debug_inplace_slots` for the bench). Verified:
  ARMv7 under Vita3K 62/62 Mac zones identical to the reference, arm64 unchanged (62/62).
- **Under Vita3K**: the game starts, loads the fix and the menu, displays at ~55–60 emulated frames/s (~400 draws per
  frame), 27 shaders compiled then taken from the cache, video memory 17 MB out of 64, main 21 out of 37. Remaining:
  after ~3,000 frames in the menu, the standard camera ("StdCamer") goes into `fn_vDynamInit` with a null dynamics
  (read and write at address 8, which Vita3K tolerates and the console would not). **Cause**: at the change
  of level, an actor of the fix is only de-initialized (`fn_bIsInFix`), the others are destroyed; the list of
  objects of the fix was declared `a_hObject[1]` in `src/ai_engine/engine_object.c`, and GCC (Vita), knowing the size
  of the global, looked only at the first object (disassembly: a single comparison): the camera (rank 1) was
  destroyed then reinitialized without dynamics. Clang (macOS) does not do it. **Fix**: real size (20) under
  `R3_NATIVE` (asmdiff: 0 modified), and `-fno-aggressive-loop-optimizations` for the whole Vita build (the decompiled
  code has other arrays of size 1). Verified: 9,600 frames in 200 s under Vita3K, no invalid access.
- **First launch on the console: `sceGxmInitialize` fails** (insufficient memory). The 192 MB newlib heap
  is reserved at startup in the application's main memory; without extended mode, there was not enough left to
  hold the GXM parameter buffer (16 MB) and the rendering's reserves. Vita3K does not bound the memory (166 MB
  still free after the heap). **Fix**: `ATTRIBUTE2=12` in `param.sfo` (extended main memory).
  The log now gives the free memory at the start (main, cdram, phycont), the error code of
  `sceGxmInitialize` and any refused block.
- **Sound: the Mac's SDL3 backend, as is.** The vitasdk provides only SDL2; `tools/native/build_sdl3_vita.sh`
  builds the official SDL3 (same version as the Mac, 3.4.18) for the Vita, static, reduced to sound (driver
  `sceAudioOut`; 44.1 kHz goes through the BGM port, SDL converts floats to 16 bits), in
  `build/vita-deps/sdl3`, outside the vitasdk; `build_vita.sh` builds it if it is missing (`R3_SOUND=null`: silence).
  Only change in the backend: its case-insensitive path resolver goes through the system layer (`R3SYS_PathStat`,
  `R3SYS_DirOpen`) instead of SDL's file system. Verified: under Vita3K, the menu music chains its
  parts in real time (the audio callback is pulled), no invalid access, ~56 frames/s as without sound; Mac
  unchanged (themes of Wood_10). Cost of the mixer on the console: to be measured.
- **2D in pieces (console and Vita3K)**: texts reduced to one letter in six and flickering, unrecognizable
  menus, title logo absent; life bar correct until the first power (timer), wrong afterwards.
  Yet the glue sent the same draws as on the Mac (`R3_TRACE_2D=N`: draws with transformed vertices of
  frame N, compared Mac / Vita). **Cause**: a texture transform set by the game stays active; the
  shader of the transformed vertices then reads `uTM0`, which `r3g_vVertexUniforms` did not write for them (early
  return): texture coordinates taken from the leftovers of another draw. **Fix**: texture matrices and
  fog written for 2D too (like the Vulkan backend). In passing: D3DTEXF_NONE on a texture with
  mipmaps binds a descriptor with a single level (`sceGxmTextureSetMipmapCount(0)` did not limit to level 0); failures
  of libgxm calls counted and logged; `R3_GXM_SRC=1` writes the source of the shaders next to the cache;
  `R3_GXM_TEX32=1` forces 32-bit textures (debugging). Verified by the user under Vita3K: display
  correct.
- **Movies: converted HD version, image decoded by the hardware.** The HD version (PS3/XBLA) has 11 of the 20 movies in
  Bink 1280×720 at 30 fps, five sound tracks in the PC order (correlation of the envelopes: 1.000 on the
  diagonal, kna60); it lacks the small movies (balloon, brkplier, bulb, crzplier, hammer, harry, james,
  satyr, toilet), taken from the PC (better than the Mac), and feral, zonic (specific to the Mac). `tools/video/convert_films.sh
  SORTIE HD [PC] [MAC]` produces `<nom>.mp4` (H.264 Main 3.1 without sound, 960×544 flagged 16:9 for the HD and feral, 640×480
  for the PC, 320×240 for zonic; sides multiples of 16) and the sound in Ogg Vorbis, `<nom>_<langue + 1>.ogg` or
  `<nom>.ogg`: 213 MB for the 22 movies. ffmpeg's Bink decoder reports an unknown block on the last frame
  of a few HD movies (discarded, no effect). Common player (`r3_movie.c`): movie folder (`FilmsDir` of
  Rayman3Port.ini, `R3_VIDEO_FILMS_DIR`, or "films" in the data) searched before the PC, `.mp4` (+ `.ogg` of the
  language) then `.bik` (the HD .bik files play there as is on the Mac). Backend `port/video/avplayer/` (Vita): SceAvPlayer
  for the image (NV12 converted to B8G8R8A8 on the processor, BT.601; `R3_AVP_VU=1` if U and V were swapped),
  stb_vorbis (`port/third_party/stb_vorbis.c`, public domain or MIT) for the sound; the SceAvPlayer handle is
  an address (above 0x80000000: only 0 is a failure). On the console: copy the folder produced into
  `ux0:data/rayman3/films`. Verified: Vita3K (which loads the real `libsceavplayer.suprx`) plays ubi (184 frames, Ogg
  sound), feral, zonic; Mac (ffmpeg) plays the same files and menu30 in language 1 during Wood_10.
- **Movies on the console.** (1) The decoder did not start (player inactive, 0 ms, no frame; Vita3K played
  everything): each frame block must be a CDRAM block aligned by the kernel (`SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT`,
  ≥ 256 KB) and declared to GXM, as in the port of The Nomad Soul; the blocks not returned by the player are
  freed on closing (the second movie ran out of CDRAM: ~25 MB free behind the rendering, ~16 MB per movie
  at 960×544). Movies re-encoded in H.264 Baseline (264 MB). The SceAvPlayer handle is an address: only 0 is a
  failure. (2) Stutters: the NV12 → B8G8R8A8 conversion read the CDRAM, outside the processor cache. From now on the decoder's
  image is read in place by the GPU: format `R3REN_FMT_NV12` and `R3REN_TextureSetExternal` in the rendering
  interface (GXM: `YUV420P2_CSC0` texture; Vulkan, null: refused, the player keeps the conversion),
  `R3VID_NextFrameNative` in the video interface, 4 output frames for the player (read up to three display
  frames later). `R3_AVP_CPU=1` brings back the conversion on the processor; player events in the log
  with `R3_TRACE_VIDEO`.
- **Right stick: camera.** The game data provides for the camera on the right stick: the AI reads at each frame
  `Action_Pad0_AxeZ` and `Action_Pad0_AxeV` (IPT axes 2 and 5; `R3_DUMP_IPT=1` lists the input actions and their
  keywords, frame 200), but `INO_fn_wRealReadJoystick` (Mac) stored only X and Y. Under `R3_NATIVE`, Z, Rx, Ry,
  Rz are stored too (asmdiff: 0 modified); the Vita host puts the right stick on Z and Rz. Camera settings
  (sensitivity, inversions): those of the game. On the Mac, the SDL3 host gives the raw axes of the gamepad: depending on the
  model, Rz may be a trigger (to be redone with SDL's gamepad mapping).
- **Freezes on the console: the log.** Profiler (`R3_PROF`) over 374 s of play: the freezes of 370 to 1,250 ms are
  all in the presentation, at frames that are multiples of 300, those of the `R3_RENDER_STATS` line. The log was
  written unbuffered to the memory card: up to a second per line. From now on the Vita host stores everything that goes
  to the log (descriptors 0 to 2 and that of the file) in memory (256 KB) and a thread writes it every 100 ms;
  the lines of several threads no longer interleave (cut lines from SceAvPlayer's thread). Outside the freezes, the game
  holds 20 ms per frame at the median (draws 7.7 ms, engine 3.3 ms), 31 ms at the 95th percentile.
- **Stop when quitting through the menu, with `R3_PROF`** (`psp2core` dump: gzip ELF, notes THREAD_INFO,
  THREAD_REG_INFO, MODULE_INFO; offset of the address in the code segment of rayman3.elf, then addr2line):
  data access in `__malloc_update_mallinfo`, on the profiler's peak thread, which was still calling
  mallinfo while exit() was tearing down the process. The thread is stopped before the exit (`atexit`).

## Level start theme played twice (2026-12-13)

At the start of intro_10, the opening of the theme (0x005b0000, part 0x167) was heard twice. The game requests
the same theme twice: `fn_vInitLevelLoop` starts the ambient theme of the level, then the level's AI requests it again
(`SND_fn_s32SendRequestSemaphoreSound`), 0.04 s later. The theme manager (source of `themeprog.hxb`,
`SetNewTheme`) has no "same theme" case: the new instance waits for the end of a fade (transition 0), then
starts again from the beginning. usnd creates a program instance at each playback (`CExtraEventActor::mfn_bPlay`);
`PostponedPlay` only limits the number of playbacks per frame. In the original, nothing therefore guarantees a
single opening; but to the ear it is a defect. Port (`port/glue/snd.c`, `r3snd_lPlay`): a theme requested again
on the same channel less than 2 s after its start keeps the instance that is playing (its handle is returned); later (after
a death…), it starts again as in the original. `R3_SOUND_TRACE=1` reports each case.

## GXM rendering for the Vita: first draft (2026-12-13)

- **16-bit textures kept**: the rendering interface lets through Direct3D's 16-bit formats (R5G6B5,
  X1R5G5B5, A1R5G5B5, A4R4G4B4: `R3REN_TEX_FMT_…`, `R3REN_TextureFormatSupported`). The Direct3D emulation
  (`port/glue/d3d8.c`) sends them as is when the backend accepts them, otherwise converts them to B8G8R8A8 as before
  (Vulkan, null: unchanged, macOS rendering verified). On Vita, the textures of the 16-bit mode take half as much
  space.
- **Backend** `port/render/gxm/`: `r3_render_gxm.c` (GPU memory in two pools carved up through free lists,
  frees deferred by three frames; vertex and index rings per frame in flight, waiting through notifications;
  three display buffers and libgxm's display queue; one scene per target, depth loaded and stored at each
  scene; linear textures with mipmaps; render targets with their depth; clears by
  quads; fixed state applied only when it changes) and `r3_gxm_shaders.c` (Cg shaders written according to
  the state, computations taken from `r3_fixed.vert` and `r3_fixed.frag`, but everything the state fixes is hard-coded;
  compiled by `libshacccg.suprx` loaded from `ur0:data`, kept in `R3SYS_UserDir()/shaders`).
- **Rendering bench** `tools/native/rentest.c`, the same for all backends: clears, transformed and untransformed vertices,
  four texture formats, modulation, alpha test, blending, second stage, lighting, fog, depth, face
  winding. macOS reference (off-screen Vulkan): `tools/native/build_rentest.sh` → `build/rentest/rentest.png`.
  Vita: `tools/native/build_rentest_vita.sh`, `tools/native/vita3k_rentest.sh`.
- **State**: compiles and links for the Vita without warnings; under Vita3K, libgxm startup, memory,
  display, read back and PNG work. No draw is verified yet: Vita3K does not have the shader
  compiler. `ur0:data/libshacccg.suprx` must be copied from the console into Vita3K's storage
  (`~/Library/Application Support/Vita3K/rayman3-fs/ur0/data/`); this Sony file never goes into the repository.
- **With the compiler** (copied from the console into Vita3K's storage, 2026-12-13): the 13 programs
  compile (libshacccg of SDK 3.0.0, 1.07 s the first time, 4 ms afterwards from the cache), 27 draws and 6
  clears go through without errors. The image cannot be read back under Vita3K: it renders on the host's GPU and does not
  copy the surfaces back into the emulated memory (tried with `disable-surface-sync: false`, and with
  `memory-mapping: disabled`: only zeros). The image is verified on the console, or by looking at
  the Vita3K window.
- **On the console** (PS Vita 2000, 2026-12-13): image matches the macOS reference. Color difference over
  the whole image: 1.1 levels on average; textures B8G8R8A8, R5G6B5, A4R4G4B4, blending and second stage at 8 levels
  at most. The pixels of the cells on the opaque/transparent border of the A1R5G5B5 texture tested on alpha (2.9% of
  the area) pass the test on the Vita and not on the Mac (alpha filtered at ~50%, on either side of the threshold 128), and
  the distant ground is ~10 levels lighter (choice of mipmaps at grazing incidence): hardware
  differences, no error. Linear mipmaps, face winding, half-pixel, 16-bit formats: right the first
  time (the switches `R3_GXM_NOMIPS` and `R3_GXM_CULL_SWAP` are not needed). The alpha of the back buffer keeps what
  the blending writes there (the Mac reads back 255): no effect on screen. Compilation of the 13 shaders on the console:
  3.9 s (~0.3 s each); the game will require hundreds of them, hence stutters in the first game while the cache
  fills up: to be planned, a warm-up during loading or a cache shipped with the port (generated shaders,
  compiled by the user's compiler).
- Points checked at the first draw (see above): layout of the mipmaps of linear textures (`R3_GXM_NOMIPS=1`
  to rule it out), face winding (`R3_GXM_CULL_SWAP=1`), Direct3D's half-pixel, colors of the 16-bit formats.

## Memory budget for the Vita (2026-12-13)

Measured on macOS (arm64), with the Vita's settings (`--set Width=960 --set Height=544 --set BitDepth=16`),
level chosen by `R3_LEVEL` (the "-level:" command line does nothing: a first series of readings made with it
measured the same screen seven times), profiler `R3_PROF`:

| level    | heap in game | heap at its highest (loading) | GPU textures | GPU buffers | game blocks (reserved / used)    |
|----------|-----------:|------------------------------:|-------------:|------------:|---------------------------------:|
| intro_15 | 86 MB      | 119 MB                        | 34 MB        | 19 MB       | 36.4 / 15.6 MB                   |
| swamp_50 | 89–91      | 115                           | 34           | 19          | 36.4 / 15.8                      |
| tower_30 | 84–85      | 113                           | 34           | 19          | 36.4 / 15.4                      |
| wood_10  | 87–91      | 122                           | 36           | 19          | 36.4 / 15.0                      |
| mount_50 | 92–93      | 119                           | 34           | 19          | 36.4 / 17.5                      |
| fact_40  | 87–88      | 124                           | 34           | 19          | 36.4 / 17.3                      |
| knaar_10 | 85–88      | 121                           | 35           | 19          | 36.4 / 15.0                      |

- **It fits**: at worst 124 MB of heap during a load and 55 MB on the GPU side, in 64-bit (8-byte pointers;
  less in 32-bit). The Vita has ~365 MB of main memory for an application and 128 MB of video memory: the
  planned 192 MB heap leaves ~70 MB of margin at the peak. The rest of the macOS footprint (~110–170 MB: code, MoltenVK,
  Metal, SDL) does not exist on the console. No need to trim the game blocks (36 MB reserved for 15–17.5 used,
  sizes of the original): kept as is, ~18 MB to take back if it is ever needed.
- **Contents of the heap** (macOS `heap` tool, Mount_50): game blocks through `GlobalAlloc` 39.7 MB; zone buffers of
  the loader 15.5 MB (copy of the file, whose bulk is still read in place by the game: textures, etc.) and 9 MB of
  translated data; copy of the fix 4 MB; copies of the vertex buffers 6 MB; sounds 2 MB.
- **Textures**: 34 MB even in 16 bits, because the rendering interface receives only 32 bits (the Direct3D emulation
  converts before `R3REN_TextureUpdate`). The GXM backend will be able to keep the 16-bit formats (U5U6U5, U4U4U4U4,
  U1U5U5U5): the interface will have to let them through; ~17 MB gained.
- **Loading times**: without the introduction movies (`R3_NO_VIDEO=1`), the loader translates the fix in 49 ms
  and Wood_10 in 111 ms (`R3_LOADER_VERBOSE=1`), level change frame 130–150 ms on the M3; even 20 times
  slower, the Vita would stay at a few seconds, plus the reading of the memory card.
- **Profiler**: a thread samples the footprint and the heap every 5 ms and the summary gives their maxima
  ("tas au plus haut", heap at its highest; "empreinte au plus haut", footprint at its highest): a load fits in a single frame and the sample
  every 30 frames missed it. The maximum that macOS should keep (`max_size_in_use`) is always 0 there.

## Widescreen: 3D widened, 2D kept in 4:3 (2026-12-13)

- **3D**: already correct. `GLI_xAdjustCameraToViewport2` (src/gli/gli_misc.c) compares the height/width ratio of
  the window to 4:3 (0.75); when wider, it keeps the vertical angle and widens the horizontal one accordingly ("Hor+"); pixel
  ratios at 1 (gld.c). Verified: the 960×720 image is exactly the center of the 1280×720 image.
- **2D and superimposed objects**: placed in proportion to the screen, so stretched by 33% in 16:9 (counter, logo, menus).
  Almost all the 2D is drawn during the superimposed objects pass (`fn_vDisplayFix`: superimposed 3D objects,
  gauges, bitmaps, in-game menu, cinema bars, fades): observed 165,000 2D draws in this pass against 159
  elsewhere in the menu, 52,000 against 1,500 in game. A first correction per 2D path (sprites in percentages, in
  pixels, rectangles) upset the menus, which are made of 2D and superimposed 3D objects laid out in the same stretched space:
  discarded.
- **Correction**: during this pass (`R3_FIX2D_BEGIN/END` around `fn_vDisplayFix`, src/main/main.c, empty outside
  the native build; PowerPC assembly unchanged), the Direct3D translation (`R3_vFix2DBegin`, `r3d_fXScaleOfDraw`,
  port/glue/d3d8.c) sets `R3REN_State.fScreenXScale` = (4/3) / (width / height), applied at the end of the vertex
  shader (`gl_Position.x *= target.z`, r3_fixed.vert): 2D and superimposed objects together keep their 4:3
  composition, centered; an untextured flat fill of the full width (fade, cinema bars) stays full width. The menus
  become 4:3 in the center with black bars; the 3D scenery of the title screen and the game stay full width.
  Setting `Stretch2D` (Rayman3Port.ini, 0 by default): 1 restores the original stretching.

## PC data (2026-12-12)

The native game runs on a PC installation: `R3_DATA_DIR` = its folder (the one that contains `Gamedatabin` and
`videos`). Nothing to copy or convert, no file from the Mac needed.

- **Texture archives**: the Mac game opens `tex16.cnt` or `tex32.cnt`; the PC has two per depth, one per
  CD (`tex*_1.cnt`, 984 files; `tex*_2.cnt`, 1,045), which overlap (630 duplicate files, identical;
  1,399 in total, all present on Mac). When `X.cnt` is missing for a read and `X_1.cnt` and `X_2.cnt` are
  there, `R3_fopen` (`port/win32_files.c`) returns a virtual file (`port/r3_cnt.c`): a merged table built in
  memory (paths combined case-insensitively and renumbered, since the order of the paths differs between the two
  archives; files of the first, then those of the second that are not in it; positions shifted), followed by the two
  archives read in place. The system layer provides these files made of parts (`R3SYS_FileOpenParts`,
  `port/sys/r3_sys.h`). Message: "[données PC] … : 984 + 1045 fichiers fusionnés en 1399 (21 chemins)" (PC data: 984 + 1045
  files merged into 1399, 21 paths).
- **Light map** (`lightmap\lm.gf`): it is in these archives (path `lightmap`); "introuvable" (not found) came
  from the missing archive.
- **Colors**: the GF files of the PC archives are read like those of the Mac (PowerPC words in the Direct3D emulation);
  the title screen has the same colors with both sets of data. `R3_TEX_NATIVE_WORDS` is not needed.
- **Movies**: the Mac code (`VIDSPE_fn_vPlayVideoNow`) looks for `Videos/<nom>_<langue>.smil`, `.mov`, `.mp4` and skips
  the movie if it finds none. For a missing Mac movie, `R3_CFile_FileExists` (`port/cpp_files.c`) answers "present"
  if a `.bik` of the same name exists (`R3MOV_bPcStandIn`, `port/video/common/r3_movie.c`: folder `PCVideosDir`, next to
  the movie, or `videos` of the PC installation); the player then plays this `.bik`, with the language track taken from the name of the
  `.smil` (`menu30_1.smil` → `menu30.bik`, track 1 of 5). Feral and Zonic exist only on Mac: skipped.
- **`drivers\themeprog.hxc`** missing: no effect, the theme manager of the SDL3 backend is in C and reads the
  programs from the level banks (music verified in the menu and Intro_15). **`Mac Strings`** is empty on Mac
  too.
- Verified: title screen, Intro_15, Wood_10, Knaar_70, Sea_10, Swamp_60 (40 s each, correct captures, no
  new message), 16-bit (merged `tex16`), Ubi and menu30 movies; Mac data unchanged (Mac movies and `.bik` files from
  `R3_VIDEO_PC_DIR` as before).

## Videos (2026-12-11)

**What the game asks for**: `VIDSPE_fn_vPlayVideoNow` (src/vid/vid_play_v14.c, Mac code) looks, for "Videos/<name>",
for a `<nom>_<langue + 1>.smil`, then `<nom>.mov`, then `<nom>.mp4`, and calls `CQuickTimeUtilities::PlayMovie`, which
returns at the end of the movie or on a press (mouse, keyboard). At startup: Ubi.bik (→ UBI.mp4), feral.mov,
zonic.mov; at the end of a level, the movie selected by `VID_fn_vNextVideoToPlay`.

**Data**:
| Source | Movies | Picture | Sound |
|---|---|---|---|
| Mac `.mov`/`.mp4` | intro, trailer, ubi, small movies (balloon, bulb…) | MPEG-4 part 2 320×240 (zonic: Sorenson 1), feral.mov 1024×576 | AAC or PCM in the file |
| Mac `.smil` | menu10/20/30, fact22, kna60, outro, swamp51 | `data/<nom>.mov` without sound | `data/<nom>_<langue + 1>.mp3` |
| PC `.bik` | the 20 movies (feral and zonic exist only on Mac) | Bink 320×400: 4:3 picture of 320×300 in the center, better than the Mac | Bink audio, **one track per language** |

Track k of a .bik = language k + 1 of the Mac .smil files (verified by correlating the envelopes on kna60: 0.997 on the
diagonal, ≤ 0.86 elsewhere). In the Mac copy in r3env, the mp3 files of menu10, menu20 and menu30 (all languages) have
their first 256 KB unreadable (no header: the decoder resynchronizes further on, the sound would be offset); the
other mp3 files and the .bik files are sound; intro.mov has one damaged macroblock (no visible consequence). To be checked on the
original disc.

**Port** (abstract layers, one implementation per platform):
- `port/video/r3_video.h`: decoder (`R3VID_Open` picture + optional separate sound + track, `R3VID_NextFrame` in
  timestamped B8G8R8A8, `R3VID_ReadAudio` in interleaved 16-bit) and player (`R3MOV_Play`);
- backends: `port/video/ffmpeg/` (libavformat, libavcodec, libswscale, libswresample) and `port/video/null/` (movies
  skipped); `tools/native/build.sh` uses ffmpeg if its headers are there (`R3_VIDEO`, `R3_FFMPEG_PREFIX`);
- `port/video/common/r3_movie.c`: common player. Reads the .smil, prefers a .bik of the same name (case ignored) found
  in the PC videos folder (`PCVideosDir` of `[Rayman3]` in Rayman3Port.ini, or `R3_VIDEO_PC_DIR`) or next to
  the movie; `VideoSource=mac` (or `R3_VIDEO_SOURCE=mac`) keeps the Mac movies. Displays in the center, in the shape of the movie
  (4:3 for the PC 320×400 ones, 16:9 for feral), black bars; clock = sound played (late frames skipped), otherwise
  the system clock; interruption by `p_fnStop` only after all the keys have been released; all the movies
  can be interrupted, as in the original: the boolean of `PlayMovie` (false for Ubi and feral, true for zonic) has
  no known role (ZonicLib, outside the executable) and is not read;
- sound: PCM streams added to the sound layer (`R3SND_StreamOpen/Push/Queued/SetVolume/Pause/Close`; SDL3: one
  `SDL_AudioStream` per movie, bound to a logical device dedicated to the videos, opened at the first stream even before
  `R3SND_Init` (startup movies) and closed with the last one: the one of the game mix, opened by
  `SDL_OpenAudioDeviceStream`, refuses any other stream; null: none, system clock);
- display: `R3D_vBeginExternalDisplay`/`R3D_vEndExternalDisplay` (port/glue/d3d8.c) give the whole back buffer
  then restore the game's render target and viewport;
- `CFile` emulation corrected: a path already translated for the host is no longer translated again; `SpecifyAsParent` keeps the
  final separator (the game appends the name of the .smil to it, like an HFS folder path).

Debugging: `R3_TRACE_VIDEO=1` (files, format, end), `R3_NO_VIDEO=1` (movies skipped),
`R3_VIDEO_OVERRIDE=<chemin>` (plays this movie in place of the first one requested), `R3_VIDEO_CAPTURE=<dossier>` (one image
every 125 frames of the movie), `R3_VIDEO_NOW=VideoN` (+ `R3_VIDEO_NOW_TRAME`, 600 by default; names from the
game's list, Video1 to Video22, displayed if the name is unknown): during play, selects the movie like the AI
procedure "VideoNextAfterLevel" and reloads the level; the movie plays when the level exits.

**In-game movies**: `VID_fn_vPlayVideoNow` (AI procedure "VideoPlayNow") is empty in this version; a movie
only plays on leaving a level (`VID_fn_vPlayVideoIfAskedAfterLevel`, fn_vDesInitLevelLoop). Verified on
2026-12-11 in Wood_10, with the game sound running (`R3_VIDEO_NOW=Video5`, menu30.bik): the game itself pauses its theme
then stops it before the movie, the movie's sound opens alongside the game mix (its own logical device),
the movie can be interrupted from the keyboard (597 frames in 24.4 s), the level reloads and its theme starts again.

Verified offscreen: the three startup movies (Mac and PC), intro.bik, menu10 in SMIL (language 2), return to the
menu afterwards. Movie volume: the game's "bruitages" (sound effects) setting (`VIDSPE_g_stPlayer.ulSoundVolume`, stored ×206 by
`VIDSPE_fn_vSetVideoSoundVolume`, not passed on by `PlayMovie`), read by `R3GLUE_xVideoVolumeDb` (port/glue/snd.c)
and converted by the game's sound table (`SND_g_a_xIntToDecibel`: 90/127 by default = -3 dB, already set before the
startup movies). Window in the background: movie paused, sound included (stream unbound), clocks shifted by the
duration of the pause; the click that gives the focus back does not skip the movie. License: Homebrew's FFmpeg is built under the GPL; for a
distribution, build FFmpeg under the LGPL with only the useful decoders (mpeg4, svq1, aac, mp3, pcm, bink, binkaudio).

## Smoothness on Vita, first pass (2026-12-13)

Profile from the console (`R3_PROF`, 8,321 game frames): 20.4 ms per frame at the median (≈ 49 frames/s), 63% of the frames
above 17.5 ms. CPU: display 15.2 ms (of which draws 7.7 ms: `r3d_vSendState` + `R3REN_Submit`, ≈ 20 µs
per draw for ~400 draws; the rest, ≈ 8 ms, is the game's display code), engine 3.3 ms. Corrections to the
GXM backend:
- **cache of the game's buffers**: 93% of the vertex bytes of a frame come from a buffer whose version has already been seen
  (measured on the Mac, Wood_10); each buffer (identity and version from `R3REN_Draw`) keeps a copy in GPU
  memory, widened, redone at each new version, released when needed (least recently used first). Vita3K, Wood_10:
  163 KB copied per frame instead of ≈ 2.2 MB (2,016 KB read from the cache), 4 MB more video memory;
- **program keys**: hashing by 32-bit words (instead of 64-bit FNV byte by byte) and last key of
  each table remembered;
- **derived matrices** (world × view, × projection, normals) recomputed only when world, view or projection
  change.
The `R3_RENDER_STATS` line gives the bytes copied and read from the cache per frame.

**Benchmark (2026-12-13).** Two free play sessions cannot be compared to within a few percent (test3 → test4:
median 17.7 → 18.0 ms without any notable change; reading the `getenv` calls of the debugging tools only once, a nuisance
on the Mac, changed nothing on the Vita, whose environment is small). `R3_BENCH=N`: the game quits after N frames, and
without `R3_PROF` the profiler writes `bench_<variante>.csv(.txt)` in the user's folder. With `R3_LEVEL` and
`R3_NO_VIDEO`, the same passage is replayed identically. `build_vita.sh` produces variants that can be installed side by
side (same data): `R3_TITLE` (identifier), `R3_TAG` (name of the variant), `R3_OPT`, `R3_ARCH_EXTRA`.

**Build variants (Wood_10 benchmark, console, 2,076 frames, median per frame)**: `-O2` Thumb 23.81 ms, `-O3`
Thumb 23.45 ms, `-O2` ARM (`-marm`) 24.63 ms. `-O3` becomes the default of `build_vita.sh`. On this benchmark, about 210
draws per frame cost 7.4 ms, that is about 35 µs per draw (Vita3K: about 5 µs). `R3_GXM_TIMING=1`
times the steps of `R3REN_Submit` (one draw in four, with `R3_RENDER_STATS`).

**Steps of a draw on the console** (`R3_GXM_TIMING`, Wood_10 benchmark, about 270 draws per frame, µs per draw):
programs 4.7, vertices 4.9, indices 0.8, state 1.4, vertex uniforms 3.6, fragment uniforms 1.3, textures 1.8,
`sceGxmDraw` 3.7 (about 22 µs; Vita3K about 5). Corrections: direct writing of the uniforms at the resource
index of the parameter, checked at first use against `sceGxmSetUniformDataF` (otherwise the library call
stays); a texture stage unchanged since the previous draw is not bound again (cache emptied at each scene); a
buffer whose version changes from frame to frame no longer enters the cache (only the drawn part is copied);
"programs" step split into keys, shaders and programs.

## Render thread (2026-12-13)

On the Wood_10 benchmark, the time of a draw is mostly in libgxm (`sceGxmDraw` ≈ 3 µs, reservation of the uniforms,
bindings; each reading of `sceKernelGetProcessTimeLow` itself costs ≈ 0.8 µs): the direct writing of the uniforms and
the avoided bindings changed nothing (23.2 ms per frame against 23.45). The game occupies only one core out of three:
`port/render/common/r3_render_mt.c` places a render thread in front of the backend (compiled under the names `R3RENB_…` through
`-include r3_render_backend.h`, without modification). Multithreaded mode (`R3_RENDER_MT=1`): the game records its calls in
a command buffer, handed to the render thread at `R3REN_Present` (one frame ahead at most); state, matrices,
layout, rectangles, texture pixels, vertices and indices that are transient or from buffers rewritten less than
2 frames ago are copied into it, stable buffers are read in place; texture handles are assigned by the layer and
translated at execution. `R3REN_Finish` (new, empty without a render thread) waits for the execution of everything that is
recorded: before freeing the memory of a vertex buffer (`port/glue/d3d8.c`), before reading the image back.
Direct mode by default for now. Benchmark with phases: `R3_BENCH_PHASES=direct,mt` (after `R3_BENCH_WARMUP` frames,
600 by default), `R3_BENCH` frames per phase, one summary per phase (`bench_<variante>_<phase>.csv.txt`). Vita3K: both
modes run without invalid accesses.

**Render thread on the console** (Wood_10 benchmark, phases direct then mt): 23.13 → 18.81 ms per frame at the median
(−19%); draws on the game thread 7.29 → 2.68 ms. (The profiler's "échange" (swap) zone straddles the frame boundary:
its values mean nothing, the frame duration is authoritative.) From now on: render thread active by default on the Vita
(`R3_RENDER_MT=0` for direct calls), game on core 0 and render thread on core 1
(`R3SYS_ThreadSetCore`, `R3SYS_ThreadSetCurrentCore`, no effect on the Mac), state identical to the last one sent not
sent again by the D3D layer. Freeze found under Vita3K: at the end of a movie, `R3VID_Close` freed the decoder's
frames while the render thread was still executing draws that read them (the game stayed frozen at the next
movie); the player calls `R3REN_Finish` first. Warning in the log if the render thread has not finished a frame in
2 s. "fm" variant (`R3_GLI_EXTRA`): the game's display code (src/gli) with relaxed floating-point math.

**Pinned cores: regression** (test9, same benchmark): direct 23.1 → 32.0 ms per frame (draws 7.3 → 14.9 ms), multithreaded
18.8 → 21.4 ms (engine 5.6 → 7.2 ms). Only changes since test8: pinned cores and identical state not sent again (a
comparison of ~150 bytes per draw, negligible). Pinning is therefore removed by default and becomes adjustable during
play: `R3_RENDER_PIN=1` (game on core 0, render thread on core 1, which pins its own core at the next buffer;
`R3SYS_ThreadSetCurrentCore(-1)`: all cores, and the log gives the old mask), `R3_STATE_SKIP=0` (state
always sent again). The benchmark phases combine these settings with "+": `direct`/`mt`, `pin`/`nopin`,
`skip`/`noskip` (e.g. `R3_BENCH_PHASES=direct+nopin,direct+pin,mt+nopin,mt+pin,mt+nopin+noskip`), a missing setting
keeping its value. "fm" variant on the same benchmark: −0.5 ms in direct as in multithreaded mode (31.5 against 32.0; 20.7
against 21.4), not adopted for now (small gain, the game's floating-point results modified).

**Real cause (test10)**: pinning has nothing to do with it (direct 30.5 ms pinned or not, multithreaded 19.9 against 20.1;
`noskip` without effect). The `R3_RENDER_STATS` log shows it: 1,940 KB of vertices and indices copied per frame and
227 KB read from the cache, against 176 and 1,935 KB in test8. The render thread, active from loading onwards, passed the backend
the transient copies (vertices of buffers rewritten less than 2 frames ago) with the identifier of the original
buffer: the gxm buffer cache kept under that identifier an address range of the command buffer; when then read
in place, the buffer fell outside that range, the widened copy exceeded the allowed size and each
draw went through a ring again, in direct mode as well as on the render thread. The copies now go out without an identifier
(transient for the backend). Vita3K, benchmark direct then mt: 174 KB copied, 2,022 KB from the cache; video memory 26.9 →
20.7 MB.

**Console after correction (test11)**: direct 22.6 ms, multithreaded 18.3 ms (1,628 frames out of 1,800 under 20 ms). Remaining,
on the game thread in multithreaded mode: engine 5.5 ms and world traversal 11.9 ms, of which 2.5 for recording the draws and
0.9 for textures, that is ≈ 8.5 ms of the game's display code. **Detailed zones** to locate it (`R3_PROF_DETAIL=1`
or `detail` phase of the benchmark; macros empty on PowerPC, assembly unchanged): static and dynamic (sectors,
sct_v12.c), lit objects, lights, elements, triangles to the driver (clip), shadows (gli_v7.c). The summary also gives
the **self time** of each zone (excluding zones opened during it). Mac, Wood_10: draws 0.98 ms self
out of 1.76 of traversal, characters (dynamic) 0.38 ms self; the rest is scattered.

**Console, detailed zones (test12, multithreaded)**: characters (dynamic zone) 5.2 ms of self time out of 13.2 ms of
traversal; elements 1.6, clip 1.1, objects 0.9, static world 0.5, lights 0.5. The measurements cost ≈ 1 ms per
frame (19.1 → 20.2 ms). Characters split in turn (hie.c, sct.c): whole character, simple shadow, false
instances, hierarchy, geometric work (deformations), modules. Under Vita3K, the geometric work dominates.
End of the benchmark through `exit`: SDL's audio thread was still mixing during the teardown of the process (data abort
in `R3SD_lRead`, called by `r3s3_bFetch`, dump from test12); the SDL3 backend closes its streams on exit
(`atexit`).

**test13** (clean end of benchmark): geometric work of the characters 2.85 ms of self time, elements 2.24,
draws 1.84, hierarchy 0.87, objects 0.86, characters 0.69, modules 0.61. Geometric work split
(anim_deform.c): skinning (bones placed and points moved), normals, morphing, copying into the vertex buffers.
Vita3K: skinning 1.06 ms, vertices 0.45 ms, normals not called on this scene.

**test14** (mt 18.9 ms median, mt+detail 20.9): self times, elements 2.35 ms, draws 1.76, skinning 1.67,
objects 1.03, clip 1.02, hierarchy 0.87, vertices 0.75, characters 0.71. Common cause: `R3_FMA` (`__builtin_fmaf`)
has no instruction on the Cortex-A9 (VFPv3, no fused FMA) and became a call to newlib's `fmaf`
(1,978 sites: conversions to double, product and sum in double, back to float), with the saves of
floating-point registers that the call imposes. `src/platform/r3_base.h` does the same computation inline on 32-bit ARM
(`R3_NATIVE`, without `__ARM_FEATURE_FMA`): results identical to the call, PowerPC assembly unchanged. Likewise
`sqrt` (compiled with `-fno-builtin`) goes through `__builtin_sqrt`: `vsqrt.f64` inline, the call remaining only for
a negative argument (errno).

**test15** (inline fmaf): mt 17.7 ms median (18.9 in test14), skinning 1.04 ms (1.67), elements 1.89 (2.35).
The engine keeps 3.2 ms of self time outside AI and mechanics: detail zones added in the engine loop (sound,
dynamic hierarchy, actors, animation player, cameras, AI orders). Under Vita3K they cover the whole
engine (remaining self time 0.01 ms), with the animation player in the lead.

**test16**: engine entirely covered (self time 0.03 ms). Sound 1.57 ms on average (median 1.09, 95% 3.8),
actors 0.61 ms of self time, animation player 1.24, AI 1.28, mechanics 1.20. The SDL3 backend mixes under its
lock (blocks of 512 sample frames, file reads included) and the game thread takes it at each voice setting:
zones son_acteurs, son_dorsal and son_verrou (wait for the lock by the game thread, measured after an attempt without
waiting), and benchmark setting `blocN` (or `R3_SOUND_MIXBLOCK`): sample frames mixed per lock acquisition.

**test17**: sound 1.59 ms, of which backend 1.03 of self time and lock wait 0.55; `bloc128` changes nothing
(1.66). Cause: `r3s3_vReleaseVoiceData` cleared at each frame the next part (`stNext`, 8 KB with the buffer
of the ADPCM decoder) of each finished voice, up to 1 MB per frame. Cleared only if it still holds
something (its other fields are read only when ready): backend 0.142 → 0.017 ms on the Mac.

**test18**: mt 16.4 ms median (17.8 in test17), 1,114 frames out of 1,200 under 17.5 ms; engine 5.7 → 4.2 ms and
display 12.1 → 11.2: clearing 1 MB per frame also evicted from the cache the data of the rest of the frame. Sound
0.37 ms (backend 0.14). Leading self times: draws 1.79, elements 1.46, mechanics 1.11, AI 1.10, animation 1.07,
clip 1.03.

## Replacement textures from packs (2026-12-14)

A pack (`tools/pack`, `docs/en/packs.md`) is a data folder (`R3_DATA_DIR`) that can contain
`remplacements/tex32/<dossier>/<nom>.gf`. When a texture is sent to the driver (`GLI_DRV_vDownLoadTextures…`,
`src/gli/gli_tex.c`, code under `R3_NATIVE`), if the pack's image exists, is larger and has the same proportions, it
replaces the Direct3D texture, with its mipmaps (none if the original has none). The engine keeps the original
sizes in its structures: texture coordinates, sprites and CPU reads do not change. Setting
`TexturePack` (default 1, active if the folder exists), `R3_TEXPACK=0` to turn it off, `R3_TEXPACK_TRACE=1` for one line
per texture; summary `[pack] N textures replaced` in the log.

Pitfall: the game has two GF readers that store the components in opposite orders (from the big texture
file: first plane in the last byte of the pixel; from a file: in the first). The pack's image is read
by the second then put back in the order of the first (otherwise red and blue swapped and alpha lost).

Measurements (Mac, 1280 × 720): wood_10 with the trial remaster pack, 235 textures replaced, 342 MB of uncompressed
images; intro_10 from the little-endian HD pack loaded and displayed. Vita: nothing changes without a replacements
folder; a Vita pack will have to cap the size and stay in DXT (memory).

## Effect passes and Xbox glow (2026-12-14)

`port/render/common/r3_fx.c`: passes written on the render layer alone, therefore valid for all backends.
Common building block: `R3FX_vFilter4`, a full-screen quad where each pixel is the average of 4 offset bilinear reads,
weighted, written or added; fixed pipeline (4 stages reading the same texture with 4 sets of coordinates, texture
factor 0.25, "multiply then add", weight in the vertex alpha and the blending). Optional capabilities:
`R3REN_Supports` (`R3REN_CAP_SHAREDEPTH`: target that shares the depth of the back buffer; Vulkan yes, GXM and
null no for now, the target then keeps its own depth). A backend that cannot do an optional thing
answers 0; the common code queries the capability, never the backend.

Glow (`XboxGlow=1` with `XboxDataDir`, docs/en/xbox_rendu.md §3): each draw on the back buffer whose texture
is in the list of the level's `.spc` (name remembered at loading, `R3D_vTagTexture`) is redrawn into a buffer of
the size of the image that shares its depth (additive, depth tested without writing, "nearer" widened to
equality); before presentation, the Xbox passes at scale (640 × 480 → size of the image): quarter of
the image, diagonal ±2.8 then cross ±4, addition of its own blur ±1.4 × g (in a second quarter: no reading and
writing of the same target), then cross ±2 × g added to the image; g flickers as on the Xbox (uniform draw
in [a − b, a + b] averaged with the previous value, frozen in pause). Nothing is created or drawn without a source in
the image. Debugging: `R3_XBOX_GLOW_TRACE=1` (level, list, counters), `R3_XBOX_GLOW_FORCE=texte` (textures whose
name contains this text), `R3_FX_DEBUG=1|2` (displays the source buffer or the blurred quarter). Effect subtle by
construction (weights 0.1 to 0.3), visible on the red lums and the flames. Remaining: compare with a capture from the Xbox.

Blurred reflections (`XboxMirrorBlur=1`, docs/en/xbox_rendu.md §5): hooks in `src/sct/sct_mirror.c` (under `R3_NATIVE`)
around the sector seen in a mirror; the glue has it drawn into a separate image (depth of the back buffer
shared, or its own and cleared), cleared to the color of the last clear of the image, then copied onto the image by
the "Mirrors" filter (the pixel and three pixels at 1.5 pixels at 120°, at scale), before the z clear and the scene.
Color correction constants of `Mirrors` not read out: neutral. Test: Intro_15,
`R3_TELEPORT=4100:228,66,0`, capture around frame 5000 (platforms above the water); `R3_XBOX_MIRROR_TRACE=1`
counts the reflections. The game's mirrors are rare at the start of levels (Intro_15: the water of the platforms).
Incidentally: the PC has water and heat effects (`src/wat`, `src/hea`) that the Mac turns off for lack of IndirectX
capabilities (`R3_CAPS_PC=1` restores them). They target the `watereffect` textures (waves simulated in textures by the
card) and `_heatfx`; no Mac level uses them (listing of the `.lvl` files: only `…_waterfx` and `…_reflect1/2`,
the same as on Xbox). The Xbox's `waterfx` water is not specific to the Xbox: the Mac engine does it too
(`src/fx`, `C_WaterFx`, hooked up by `GLI_DRV_bCreateVertexBuffersForElementsInObject` and drawn by
`WaterFx_vProcessAndDisplayElement`), with the grass (`grassfx`) and the fire (`firefx`): nothing to add.

Drops on the lens (`XboxLensDrops=1`, docs/en/xbox_rendu.md §4.2): 60 drops in screen coordinates, birth,
aging and rebirth like the Xbox (0x44640, 0x446c0), the number of raindrops drawn in the frame
(`GLI_v_StopDrawingRain`, hook under `R3_NATIVE`) setting how many are reborn. Drawing: the image is copied
(`R3REN_CopyBackbuffer`, capability `R3REN_CAP_COPYBACKBUFFER`: Vulkan yes; GXM, null and the render thread with no copy
possible: nothing), then each drop (16 × 24 pixels at the 640 × 480 scale) is a grid of 16 × 24 cells (one
vertex per texel) whose vertices read the copy offset by the Xbox's relief (16 × 16 table of signed integers
like its V8U8 texture: 127 cos(πx/16), 127 cos(πy/16) in a circle of radius 8, read bilinearly like the
hardware, ± 8 pixels; with 8 × 12 cells and a sharply computed edge, the outline of the drops was jagged), blended at ½ × the opacity: the Xbox's `texbem` emulated at the vertex, without a shader. A
single submission for all the drops. Test: Swamp_60 (rain of 100 drops per frame, ~55 drops on screen).
Known difference: the drops are drawn on the finished image, interface included (on Xbox, before the interface?).
`R3_XBOX_DROPS_TRACE=1` counts the rain and the drops.

Screen effects of the Xbox scripts (`XboxScreenFx=1`, docs/en/xbox_rendu.md §4.3): hook in
`AGO_vAddParticleContd` (under `R3_NATIVE`) on the types the Mac ignores; for now type 5013 (`Edge2`
outlines, when cages are freed). Rendering: copy of the image, then a full-screen pass whose stage 0 carries an
operation reserved for the port (`R3REN_TOP_XBOX_EDGE2`, and `GREY`, `BW`, `NEGATIVE` already written), capability
`R3REN_CAP_XBOXFILTERS` (Vulkan: branch of `r3_fixed.frag`; GXM, null: no). Filter turned off at the level
change. `R3_XBOX_SCREENFX_TRACE=1` logs the effects launched, `R3_XBOX_SCREENFX_FORCE=200…203` forces a filter.
On PC and Mac, freeing cages instead adds a full-screen additive blue overlay in 2D (`sfx\freeze_back.tga`), absent from the Xbox's `fix.lvl`: with `XboxScreenFx=1` it is not drawn (otherwise, original behavior). `R3_XBOX_SCREENFX_TRACE=1` also lists the 2D of the 30th frame of a filter ([2d]).
The screen effects (filter, drops, glow) now run before the 2D (`R3_vFix2DBegin`): the interface is
no longer affected, as on Xbox. Drops on the lens: a feature cut from the Xbox (§4.2), an option outside fidelity.
Vita build: `vita-elf-create` failed ("segment 1 overlaps") when the end of the code fell less than its
tables (~2.8 KB) away from the data page; `build_vita.sh` then links with padding in `.rodata`.

2D reframed on a wide screen (`Stretch2D=0`): the Vulkan backend clips the reframed draws (`fScreenXScale` < 1) to
the central 4:3 band, like the edge of the original screen (scrolling text of the pause menu that overflowed); an opaque
2D background of the full width (menus) turns the side bands black (instead of the clear color).
GXM: the clipping is done in the fragment shader (key `bClipX`, uniform `uClip`, discard outside the band), since
libgxm's hardware clipping only works in squares of 32 pixels.

Xbox effects on Vita (2026-12-16): the GXM backend now answers to all three capabilities. `R3REN_CAP_SHAREDEPTH`:
a target the size of the image takes the depth surface of the back buffer (loaded and stored at each
scene), so the glow sources are hidden by the scenery, with no extra memory. `R3REN_CAP_COPYBACKBUFFER`: a
separate scene draws the displayed image (read as an A8B8G8R8 texture, point-sampled) into the texture; a libgxm transfer
(`sceGxmTransferCopy`) gave a black image under Vita3K, which does not store the GPU rendering in the memory read
by a transfer (the `R3_RENDER_CAPTURE` captures are empty there for the same reason). `R3REN_CAP_XBOXFILTERS`: the
operations 200 to 203 of stage 0 give a separate fragment shader (same computation as `r3_fixed.frag`). The blue
overlay of the cages is removed only if the backend can filter (copy and filters), otherwise the original effect stays.
Vita3K, Swamp_60, all effects: about 56 frames/s; cages filter verified on screen.
Glow sources grouped (D3D layer, `r3d_vGlowRecord` / `r3d_vGlowFlush`): each source is recorded
(state, matrices, viewport, material, lights, vertices and indices copied) then all are drawn together before the
composition, instead of one target round trip per source; the depth tested is that of all the 3D. Wood_10
under Vita3K: 32 → 5 GXM scenes per frame, 60 frames/s; Mac: glow buffer identical to the pixel.

Textures with a transparency gradient in 16 bits (`TexturesAlpha32`, `R3_TEX_ALPHA32`; default 1 on Vita, 0 elsewhere):
`tex16.cnt` stores the transparent textures in A4R4G4B4 (16 alpha levels). The mist sprites
(`sfx\brum_spritegen`, turned towards the camera by the original engine, `GLI_vStartDrawWorldSpriteList`) lose their
soft fringe there (alpha 1 to 15 out of 255 in 32 bits): their edges are visible and sweep the screen when the camera turns. When
sending to the driver (`GLI_fn_vAlpha32`, src/gli/gli_tex.c, under `R3_NATIVE`), an A4R4G4B4 texture whose image in
`tex32.cnt` has at least 10% of semi-transparent pixels is taken from `tex32.cnt` (same size, same mipmaps).
Observed: 843 4444 textures in `tex16.cnt`, 370 with a gradient. Swamp_60: 62 textures (mist, smoke, shadows, font,
menu backgrounds), 7.8 MB of images; Vita3K: video memory 22 → 28.5 MB out of 64, frame rate unchanged.

## Windows x64: cross build, first tests (2026-12-23)

`./build.sh windows` compiles the game from macOS with mingw-w64 (GCC 16): system backend `port/sys/win32/`, SDL3 host and
sound, Vulkan rendering, movies skipped (`R3_VIDEO=null`). `tools/native/windows_deps.sh` prepares the libraries.

- **Layouts**: on Windows x64 the structures of `src/` have those of the loader's x86_64 tables (comparison of
  clang layouts); these tables, identical to the arm64 ones apart from the header, are reused as they are.
- **Win32 names**: `src/` and `port/` themselves define functions named like those of the system (92:
  `Sleep`, `CreateWindowExA`, `rand`…). The build renames them `r3w_*` in all the objects except the system backend.
- **32-bit `long`** (LLP64): pointer comparisons that went through `unsigned long` in `gli_dx8.c`, `gld.c` and
  `isi.c`, replaced by `R3_size_t`; arm64 objects identical to the byte.
- **Blocked steps, endless falls** (seen while playing): `PLA_fn_bTestIfEndOfAnim` returns a `ubiU8`, but `ai_fn1.h`
  declared it `ubiU32`. ARM and PowerPC extend the byte to the whole register; x86-64 leaves the high bits arbitrary, and
  AI condition 118 (end of animation) answered at random. Same defect for 54 other functions: declarations
  aligned with the definitions. `tools/native/check_signatures.py` searches for them (0 differences).
- Incidentally: `fn_s32ObjectTypeAnimationVX/VY/VZ` truncated the sound object, a pointer, to 32 bits (all 64-bit targets).

Verified under Wine (CrossOver, Apple M3): system layer (`tools/native/systest.c`, 77 checks); Wood_10 with the
PC data, 50 to 60 frames/s without display. With a fixed-step clock (working copy), walking, jumps, double jump,
shooting and rolling in Wood_10 give identical Rayman and camera traces on macOS and Windows (13,433 lines).

Not verified: a real PC running Windows, sound and gamepad, movies, the other levels played.

## Intel Mac: x86_64 build (2026-12-23)

`./build.sh macos-intel` builds `build/macos-intel/r3` from an Apple Silicon or Intel Mac, with no change in
`src/` or `port/`: `tools/native/build.sh` with `R3_ARCH=x86_64`, the loader's x86_64 tables (the same as for Windows)
and the libraries from `tools/native/macos_intel_deps.sh`. MoltenVK is linked directly in place of the Vulkan loader;
SDL3 and MoltenVK are looked for next to the game (`@executable_path`), nothing depends on Homebrew. Movies skipped by default.
MoltenVK 1.4.2 requires macOS 12. The executable does not use the FMA instructions (`fmaf` from the system library,
same rounding): all Intel processors are suitable.

Verified under Rosetta (Apple M3), without display or sound, PC data: with a fixed-step clock (working copy) and the
same sequence of keys, the Rayman and camera traces are identical to those of the arm64 version in Wood_10
(13,433 lines) and Intro_15 (13,262 lines).

Not verified: a real Intel Mac (graphics driver, speed), sound, gamepad, movies, the other levels.

## Language of the messages (2026-12-23)

- **For the player, in French and in English**: `--help`, comments of `Rayman3Port.ini`, malformed options, missing data
  file, `tools/pack/r3pack.py`. The two texts are side by side in the code: `R3_TR("français", "English")`
  (`port/r3_lang.h`), `tr()` in Python (`tools/pack/langue.py`). French if the system language is French, English otherwise
  (`R3HOST_SystemLanguage`: SDL, or `sceAppUtil` on Vita); `R3_LANG=fr` or `R3_LANG=en` forces the choice.
- **Logs and traces, in English only**: the same problem gives the same text everywhere. The older sections of this
  document sometimes quote the old French text. Labels changed: `[chargeur]` → `[loader]`, `[son]` → `[sound]`, `[vidéo]` →
  `[video]`, `[réglages]` → `[settings]`, `[saccade]` → `[spike]`, `[commandes]` → `[controls]`, `[fin]` → `[exit]`.
- **Unchanged**: the messages of the original game, the profiler's zone names (`echange`, `sommeil_jeu`…) and the columns of
  its CSV, which serve as identifiers in the documentation.
- An existing `Rayman3Port.ini` keeps the language in which it was created.
