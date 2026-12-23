# Bugs and oddities of the original Rayman 3 code (Mac 1.0.2)

*[Version française](../bugs_originaux.md)*

The reference code in `src/` reproduces the game **to the bit**, errors included: a fix would change the behavior and
the differential bench would report it as a difference. This document lists what, in the **original** code, is an
error, an undefined behavior or an inconsistency, so that a port can decide, in full knowledge, to keep them
(fidelity) or to fix them (behind an option, for example).

In the code, these places carry a `sic` comment or an explanation. Addresses are offsets in the code section of the
Mac fragment (`/* 0x… */` before each function).

Not to be confused with the errors **of the recompilation** (inverted conditions, shifted fields…): those are fixed in
`src/` and listed in "Status" of `decompilation.md`.

## 1. Logic errors (real effect or missed intention)

| Function | Address | File | What the original does | What was doubtless intended |
|---|---|---|---|---|
| `fn_vReinitAnimsStackSizes` | 0x18df60 | `src/ai_engine/anim.c` | writes 0 only into stack sizes that are **already zero** (`bf eq` after `cmplwi 0`): resetting banks 1 to 99 has no effect | reset the non-zero sizes |
| `AGO2_MEM_Alloc` | 0x22080 | `src/ago/ago2.c` | search for the "best" free block: keeps a zone **smaller** than the request whose difference (negative, hence huge as unsigned) is less than the remainder; in practice the first zone that is large enough is almost always kept | keep the large-enough zone with the smallest remainder |
| `FIL_fn_lReadFileInConcatFile` | 0xa0e30 | `src/fil/fil.c` | when the read overflows the buffer, the current position advances by **what is left to read**, not by what was read | advance by the number of bytes read |
| `INO_fn_wRealReadJoystick` | 0x134c30 | `src/ino/ino_dev.c` | stores only the X and Y axes of the gamepad; yet the camera AI reads `Action_Pad0_AxeZ` and `Action_Pad0_AxeV` at every frame (IPT axes 2 and 5, settings forced to 2 and 5: right stick of a PC gamepad), always zero: the right stick does not turn the camera on Mac | also store Z, Rx, Ry, Rz (done under `R3_NATIVE`) |
| `IPT_fn_vActualizeHistoric` | 0x13a400 | `src/ipt/ipt_read.c` | the button loop (codes 12 to 74) reads the mask of index code − 12: 63 masks read from a table that has only **32** (beyond: 0 then foreign values, 0x65e8…); the code table, for its part, has 76 entries (codes 0 to 75), its read stays within bounds | stop at the 32nd mask (code 43) |
| `IPT_fn_vInitDevices` | 0x1400a0 | `src/ipt/ipt_read.c` | also clears the byte of a 20th slot, which is in fact the first key counter | 19 slots |
| `fn_vStaFree` | 0x15cb20 | `src/ai_engine/memory.c` | on a zone that is already free or a list that loops, gives up **without leaving the critical section** (possible blocking of the other threads) | leave the critical section before exiting |
| `fn_p_vDynRealloc` | 0x15d120 | `src/ai_engine/memory.c` | when the zone shrinks, requests `(taille - 1) * 4` bytes | request the new size |
| `GLI_fn_vGetSurfacePixelFormat` | 0xeea10 | `src/gli/gli_dx8.c` | green mask of the R5G6B5 format: `0xF7E0` | `0x07E0` (red spills into the green mask) |
| `GLI_DX8_fn_lGetPrecalculatedTextureSize` | 0xebfc0 | `src/gli/gli.c` | at each mip-map level, divides the height by 2 according to a test on the **width** | test the height |
| `CAM_memcpy` | 0x8c730 | `src/cam/cam.c` | copies the words, then the remaining bytes while advancing by **4** bytes each time | advance by one byte |
| `CAM_fn_p_stChangeSecondTgtPerso` | 0x80a40 | `src/cam/cam.c` | mode -1: takes the target of the initialization structure (`hInit->hSuperObjectTargeted`), not the second target | probably the second target |
| `CAM_fnx_ComputePosPound` | 0x8e1b0 | `src/cam/cam.c` | brings the candidate's θ back into (-π, π] without bringing the wanted θ back in the same way (angle difference badly wrapped in some cases) | wrap both angles alike |
| `CAM_fn_vSendParametersToParsing` | 0x8aa10 | `src/cam/cam.c` | if the **angular** acceleration (+0x48) is zero, puts the minimum in the **linear** acceleration (+0x3c); then, on the same test of the angular acceleration, puts the minimum in the **target's** acceleration (+0x54) | fix the angular acceleration, then test the target's acceleration |
| `CAM_fn_xComputeVerticalAngle` (helper `CAM_fn_xElevationV5`) | 0x14a240 | `src/cam/cam.c` | "vector orthogonal to the axis": dot product < 0.001 for A, exactly zero for B | the same test for both |
| `MAT_fn_vInitTransformation` | 0x58c0 | `src/mat/mat.c` | the Ws of the first three columns are 1, and the W of the translation is written twice | W = 0 for the rotation columns |
| `VIG_fn_vSetPointToMemoryBuffer` | 0x172e60 | `src/vig/vig.c` | color blending: reads bytes 0 to 2 of the pixel and writes bytes 3 to 1 (shifted components) | read and write the same bytes |
| `fn_p_SetMechanicSpeedReal` (procedures 227 to 231) | 0x5fa10 | `src/ai_fn2/proc_mecanique.c` | speed procedures 227 to 231 (flags 0x10000 and 0x800000…) write into the **imposed** speed (vector +0x24) instead of the added speed (+0x188), where their neighbor 221 writes | added speed |
| `fn_p_stPrepareMorphMT` | 0x6ce30 | `src/ai_fn2/proc_morph.c` | the arrays of targets and rates are read with the "mind" of the **second** character | the character that executes the procedure (assumed) |
| `CreateType60AGO` | 0x13d70 | `src/ago/ago.c` | the first size of the shards is the height of the starting point | a fixed size or the size passed in |
| `CreateType1204AGO` | 0x11d20 | `src/ago/ago.c` | the particle's Z is **replaced** by a value drawn between 0 and 0.3 (absolute Z, not an offset above the position; X and Y are those of the position) | (intention unknown) |
| `LNK_fn_p_FollowLinkDirection` | 0x922f0 | `src/lnk/lnk.c` | computes the perso designated by the ultra-operator, then looks for the actor of `hSO` itself (the computed perso is never used) | use the ultra-operator's perso |
| `fn_ucSetFieldValue` | 0x744d0 | `src/ai_interp/dsgvar.c` | no check of the field identifier (table of 20 entries, 0xf280): identifiers 20 to 24 read the table of field types (0xf370), the following ones that of the designer variable types (0xf3ac); the write function read is then called with (perso, parameter) without being written for it, and the "type" read (6, 8, 0x15, 0x22…) indexes the table of field types (5 entries) out of bounds | refuse an identifier outside the table |
| `CAM_fn_vComputeSpeed` | 0x7b470 | `src/cam/cam.c` | DNM flag 0x04: the computed linear speed is also used as angular speed (reset done in the other branch only); one test is on `ucPerIAFlags & 0x1000`, a bit outside a byte, always false | zero angular speed; a bit of the byte |
| `fn_p_InitCamShooter` | 0x8a5a0 | `src/ai_interp/cam_shooter.c` | without dynamics for the followed perso, writes three zeros through the old pointer `p_stTargetSpeed` | make the field point to a zero vector |
| `WPG_fn_lShortestPath` | 0x6e9e0 | `src/wp/wpg.c` | when removing a node from the open list, moves one element too many: reads past the end of the list (and of the block if it is full) | move (n − i − 1) elements |
| `fn_p_stCreditsManagementFunctions` (case 377) | 0x3eef0 | `src/ai_fn1/credits.c` | header values \1, \2… stored through an unbounded pointer (a fifth would overwrite `AI_g_d_szCreditsLines`) | bound to the table |
| `fn_p_stCode4TextAffiche` | 0x49770 | `src/ai_fn2/texte_affiche.c` | text actor not created: final state written into slot 0; actor not found: number 30 indexes outside the table | write nothing |
| `fn_vComputeFinalFrameMatrix`, `…ForInterAnim`, `fn_vUpdateFrameMatrix`, `…ForSubAnim`, `…ForInterAnim` | 0x18ad90, 0x18abf0, 0x18d260, 0x18b750, 0x18c780 | `src/ai_engine/interpol.c` | flag passed to `fn_v_MergePositions`: `(ubiU8)(drapeaux & 0x800)`, always 0; the rotated base translation is therefore always removed | `(drapeaux & 0x800) != 0` |
| `fn_p_stCreateIntermediateAnimation` | 0x18c340 | `src/ai_engine/interpol.c` | 38-byte morphing tasks partly not filled in (stack copied into the heap); transition table full: returns NULL without freeing the animation (leak) | initialize; free |
| `fn_v_InterpolBetweenKeys` | 0x18d970 | `src/ai_engine/interpol.c` | the branch t == 0 / 0x40 / 0x2000 tests bit 0x40 again, already true: the "scale frame of the key" case is dead code | test another bit |
| `fn_p_vStaRealloc` | 0x15c0c0 | `src/ai_engine/memory.c` | free zone lower down: copies the NEW size (read past the zone when it grows); zone grown while the list of free zones is **empty** (null neighbor below): reads a size at address 0 | copy the old size |
| `fn_vSetLevelName` | 0x197c60 | `src/ai_engine/game_loop.c` | check of the digits after "$" (`< '0' && > '9'`) impossible; first number read only if `lSubMapNumber` was already non-zero | `||`; unconditional read |
| `fn_v_EngMain_GlobalInitBeforeCreateFrame` | 0x17a990 | `src/main/init.c` | without ":" in the path, `strncpy` of length -1 and write to `szDirectory[-1]` | handle the absence of ":" |
| `fn_bTestSamePosition` | 0x18bf00 | `src/ai_engine/interpol.c` | dereferences the null entries of channels without a number (page 0) | ignore these channels |
| `FIL_fn_bValidatePath` | 0xa6120 | `src/fil/fil.c` | path starting with "\": the loop stops after `chdir("\\")`, the following levels are neither created nor visited | advance to the next level |
| `FIL_fn_vSaveGFInFile` | 0xa2970 | `src/fil/fil.c` | a run that reaches the end of the component is written with one byte less | |
| `GLI_vSetFog2` | 0x125650 | `src/gli/gli_fog.c` | display distance less than the end of the fog: `xFarDistance` receives the 4th parameter instead of the end | bound to the end |
| `GLI_xRefreshAnimatedTexture` | 0x1776b0 | `src/gli/gli_misc.c` | world sprite: the 0.75 factor does not apply to the first texture | all textures |
| `GLD_bCreateDevice` | 0x12d960 | `src/gld/gld.c` | no room left: the device is stored in `GLD_g_a_p_stDevices[-1]` | refuse |
| `INO_fn_vReleaseAllDevices` | 0x132d20 | `src/ino/ino_dev.c` | `Release` before `Unacquire` | the reverse order |
| `INO_fn_hCreateDevice` | 0x133e50 | `src/ino/ino_dev.c` | memory leak for an unknown type, and of the history when the association fails | free |
| `GrassFx_vCreateEffectFromEIT`, `SAV2_fn_vSetAValueAtIndex` | 0xfcd40, 0x1a1470 | `src/fx/fx.c`, `src/sav2/sav2.c` | write into a NULL block if the allocation fails | test the allocation |
| `TFMT_pszReadNextChar` | 0x1b9f40 | `src/tfmt/tfmt.c` | after an "/L" command (end of line), a command that immediately follows it is read with "/" as its letter, and its value is skipped without being processed (the other command sequences are read normally) | read the next command |
| `SAV2_fn_bReadAllFromDisk`, `SAV2_fn_bReadHeaderFromDisk` | 0x19ea80, 0x19f7d0 | `src/sav2/sav2.c` | the 1,024-byte decoding buffer is never grown when reading (it is when writing): content of more than 1,024 bytes overflows (the game's are ~510) | grow as when writing |
| `SAV2_fn_bReadAllFromDisk`, `SAV2_fn_bSaveAllOnDisk` (arrays of vectors) | 0x19f4fc, 0x1a086c | `src/sav2/sav2.c` | for each vector, N × 12 bytes copied instead of 12 (overflow; symmetrical, the game does not use any) | 12 bytes per vector |
| copy of the values (reading and writing) | — | `src/sav2/sav2.c` | strings of 2 or 4 bytes are byte-swapped, vectors never: on Mac, names of 1 or 3 characters reversed and big-endian vectors, files incompatible with the PC | same conversion as the PC |
| `SAV2_fn_bSaveAllOnDisk` | 0x19fae0 | `src/sav2/sav2.c` | buffer lost (leak) if the name is 10 characters or more or if `fopen` fails; `Reserve` grows only once by 1,024 bytes; time from `GetLocalTime` read but unused; in-memory header left byte-swapped after writing | free; grow as much as necessary; restore the header |
| `fn_InsertCutPoint` | 0x91bb0 | `src/cam/lnk_cutpoint.c` | counter of the shift loop on 8 bits: with a rank of 0, the loop does not end (the callers always pass ≥ 1) | integer counter |
| `fn_p_stReadAnalogJoystickMario` | 0x5d0e0 | `src/cam/cam_joystick.c` | both cheat codes call `fnRandomPad` ([3]); `fnInvertPad` ([2]) is never called | call [2] for the second |
| `MAT_fn_vInitTransformationAndType` | 0x5520 | `src/mat/mat.c` | default bases J = (0,0,1), K = (0,1,0): left-handed frame | J = (0,1,0), K = (0,0,1) |
| `JR_GetABCForInterpolation` | 0x124520 | `src/mth/mth.c` | "norm" = √(x² + y² + 2z) | √(x² + y² + z²) |
| `fn_xIntersectSegmentWithRepositioningSuperObject` | 0x1d1390 | `src/int/int_pick_v7.c` | `!bits & 0x200` always false: the actor is never ruled out | `!(bits & 0x200)` |
| `fn_hGetClosestPersoInSector` (criteria 158 to 165) | 0x48820 | `src/ai_fn1/closest_v7.c` | the normalized direction overwrites the position, the distance is taken between the direction and the position | distance between the two persos |
| `MEC_fn_vClimbObstacleManagement` | 0x150330 | `src/mec/mec_obstacles_v7.c` | test "single-face climbing wall" and branch "obstacle without wall" unreachable; useless `sqrt` | — |
| `SAI_fn_bRestoreAnElementFromList` | 0x164d30 | `src/sai/sai.c` | boolean: `*p &= ~v; *p \|= v` with the saved value: a bit saved as 0 is never set back to 0 | clear the mask then set the value |
| `SAI_fn_bInsertAnElementInList` | 0x164f10 | `src/sai/sai.c` | `memset` of the element even if the allocation failed | exit on failure |
| `fn_vInitAllEvents` | 0x195c10 | `src/pla/pla_events.c` | without a current state, exits without restoring the memory mode forced to "fix" | restore |
| `GAM_fn_vAskToChangeLevel` | 0x1973c0 | `src/gam/gam_level.c` | check of the submap number `c < '0' && c > '9'` never true: error 24 is never reported | OR |
| `fn_vSendOneModuleToViewPort` | 0x1d0260 | `src/hie/send_module_v7.c` | the two early exits do not restore the global alpha | restore |
| `GAM_fn_bLoadBitmapForAGO` | 0x196160 | `src/gam/gam_ago.c` | even-width copy never freed when everything succeeds (leak) | free |
| `FIL_fn_vLoadTGAFromFileWithoutInvertPicture` | 0xa67d0 | `src/fil/fil.c` | format refused: file not closed; types 2, 3, 10: palette skipped in entries and not in bytes; image in memory: error message with a name that is never written | close; skip in bytes |
| `fn_vFirstInitEngine` | 0x1a33f0 | `src/gam/gam_firstinit.c` | 64-character recording date without a terminating zero passed to `DrawTextA` (length −1) | terminate the string |
| `GLI_DX8_bPrepareDuplicateVertexBufferForIndexedTriangleElement` | 0x11c9b0 | `src/gli/gli_v7.c` | the wait on the "busy" bit reads the register again and not the memory: endless loop if the bit is set (same pattern in `GLI_DX8_bCreateVertexBufferForIndexedTriangleElement`, 0x11ce80) | read the memory again |
| `GLI_DX8_bCreateVertexBuffersForRealTimeComputedEIT` | 0x11c140 | `src/gli/gli_v7.c` | allocation failed: index buffer not freed; index buffer creation failed: vertex buffer not freed | free both |
| `GLI_ulLoadTextureTGA` | 0x12af30 | `src/gli/gli_tex.c` | `strcpy(strrchr(nom, '.'), ".gf")` without testing for a name without a dot | test |
| `GLI_DX8_vApplyChangesToVerticesOfObject` | 0x11af80 | `src/gli/gli_v7.c` | "do while" loops: one vertex written even for an element without vertices | test before |
| `TFMT_pszReadNextChar2` | 0x1b8f30 | `src/tfmt/tfmt.c` | tests `'/' + 1 == 'E'` instead of the next character: the E command is never recognized | `szText[index + 1]` |
| `TXT_vDrawString` | 0x16a2a0 | `src/txt/txt_draw.c` | line copied without a bound into `TXT_g_szLineBuffer[300]`: a longer line overwrites the following globals | bound |
| `WAT_vSetVertexBuffer` | 0x121610 | `src/wat/wat.c` | independent format tests: the formats with blend weights advance too far (XYZB1 by 8 bytes instead of 4, XYZB3 by 20 instead of 12) | exclusive tests |
| `WAT_bInit` | 0x121b20 | `src/wat/wat.c` | failure of the first texture: returns 0 without `WAT_vClose`, palettes not freed | free |
| `fn_vDemoReadCompressedTransform` | 0x19b8a0 | `src/demo/demo.c` | float too large: the fallback mantissa 1023 is shifted by 13 bits and equals 0 | mantissa 1023 |
| `CINE_CheckEndCineActor`, `fn_vStopEngineCinematics` | 0x1a9e60 | `src/cine/cine.c`, `src/ai_engine/cine_v7.c` | at the end of a cinematic, tests the **begin** reflex (+0x138, `p_stReflexBegin`) instead of the end reflex (+0x148) | end reflex |
| `fn_vTreatDynamicHierarchyOfPlatForms` | 0x1ad660 | `src/hie/hie_dyn_v7.c` | `ulCustomBits == 0x00100000` (strict equality) instead of the bit alone, as in its sister function | `& 0x100000` |
| `fn_vTreatDynamicHierarchy` | 0x1ad800 | `src/hie/hie_dyn_v7.c` | platform loop: the camera tested is `hSO` and not the child | the child |
| `fn_vSetDataPathsInBinaryMode` | 0x1a3c20 | `src/ai_engine/paths_v7.c` | compares the address of the array `DPT_g_a_cDataPaths` with NULL: the "GameData" path is never set | test the first character |
| `fn_vPartiallyDestroyHierarchy` | 0x1b4800 | `src/ai_engine/objects.c` | repeats the "in the fix" test after freeing: reads a freed object again, and de-initializes an actor of the fix a second time | test before freeing |
| `GLI_fn_vBlitSurfaceForBlitInBackBuffer` | 0xee5c0 | `src/gli/gli_2d.c` | `DrawPrimitiveUP` receives a zero vertex stride; no effect under IndirectX (which replaces it with the size of the format), but a real Direct3D would repeat the first vertex | pass the vertex size |
| `fn_vLaunchEngineCinematics` | 0x1a9750 | `src/cine/cine.c` | `bKeepCustomBit16/15` = low byte of `ulCustomBits & 0x10000 / 0x8000`: always 0 | test the bit (`!= 0`) |
| `PLA_fn_vDoFrame` | 0x193620 | `src/pla/pla_anim.c` | the frame taken from a secondary animation is never put back: it stays for the following elements of the same channel | put it back for each element (assumed) |
| `fn_BackMode` (curve gamepad) | 0x867a0 | `src/cam/cam_shooter_modes.c` | top left corner of the sight from the unsmoothed position, bottom right corner from the smoothed position (the other branch starts from the same position) | same position for both corners |
| `fn_vDrawKeyRedefinitionPage` | 0x1c8dc0 | `src/m2d/m2d_pages.c` | command of a type outside 1 to 3: line buffer not rewritten, displays the previous line (or the stack for the first) | empty line |
| `fn_vInitLoadPage` | 0x1c3c60 | `src/m2d/m2d_init.c` | unreadable save: header and date taken from the previous one (buffers never initialized, read return value ignored) | empty or ignored entry |
| `fn_vDrawSavePage` | 0x1c7890 | `src/m2d/m2d_pages.c` | a keyboard row once started is drawn to the end, past the terminating zero of the character string | stop at the zero |
| `GLI_DRV_vDoMultiTextureSelection1`, opaque and transparent selections | 0xf1a20, 0xf5600, 0xf6d70, 0xf8e00 | `src/gli/gli_v7.c`, `src/gli/gli_v8.c` | "fog changed" test always true for non-zero parameters: `GLI_vSetFogParams` called again every time (redundant calls, no other effect) | send again only if they have changed |
| `GLI_DRV_vSendBackgroundOpaqueSpriteWithUV` | 0x1077d0 | `src/gli/gli_v8.c` | depth reset to 0 with the counter already advanced by 4: touches the 4 following vertices; at 1000, writes vertices 1000 to 1003 (beyond the logical capacity of 1000, but within the allocated buffer of 4000) | reset the vertices of the sprite drawn |
| `GLI_DRV_vFlipDeviceWithSyncro` | 0x1008d0 | `src/gli/gli_v8.c` | table of 60 frequencies: initialization and minimum over 59 slots; the last is written but never read | 60 slots |
| `AGO_vAddParticle`, type 23 | 0xf398 | `src/ago/ago.c` | the position shifted along the vector is computed then overwritten: the particle is born around the origin | keep the shift |
| `AGO_vAddParticle`, types 30 and 55 | 0xfc60, 0x1065c | `src/ago/ago.c` | `n != 0` loop on a count derived from a real: with a negative size (30) or y < −1 (55), about 2³² iterations | `n > 0` |
| `PLD_fn_vLoadLevel` | 0x161f1c, 0x162060 | `src/pld/pld_load.c` | a perso of the fix that is not a perso gives a null engine object, whose `h_3dData` is read at address 0 (never the case with the game's data) | test the type |
| `PLD_fn_vLoadLevel` / unloading | 0x1622f0, 0x160ac8 | `src/pld/pld_load.c`, `src/pld/pld.c` | an actor's sound bank is loaded according to bit 0x01 of `ucOptional` and unloaded according to bit 0x02: bank never unloaded, or unloading of a bank never loaded, depending on the data | the same bit |
| `SCT_fn_vSendSectorWhereIAmToViewportWithMirror` | 0x1680e4 | `src/sct/sct_mirror.c` | only one mirror rendered per reflection, but all mirrors displayed with the IPO and the "render to a texture" choice of the first (visible with several mirrors) | the values of each mirror |
| `GLI_xSendListToViewport` (reflections) | 0x117834 | `src/gli/gli_v8.c` | the Direct3D data is read at word +0x2c of the node (in its matrix copy) instead of the element; for reflection stage k, coordinates and texture taken from stage 0 | +0x2c of the element; stage k |
| `GLI_DX8_bCreateVertexBufferForIndexedTriangleElement` | 0x11cc70 | `src/gli/gli_v7.c` | wait on the "busy" bit without reading it again (endless loop); buffers and block not freed on several failures | read again; free |
| `GLI_fn_vPrepareInitArrayOfGeometrics` | 0x11f350 | `src/gli/gli_v7.c` | "creation in progress" bit left set after a success (no effect); only two vertex counters: beyond that, write into the shader's tokens | clear; bound |
| `fn_vComputeGeometricJobs` | 0x18e930 | `src/ai_engine/anim_deform.c` | if `MOR_fn_hGetMorphedObject` returns NULL, the geometric object is read through the null pointer | move on to the next channel |
| `fn_vComputeDeformation` | 0x18eeb0 | `src/ai_engine/anim_deform.c` | array of 5,000 bytes on the stack, `memset` over the number of points without a bound | bound |
| `fn_vComputeNewVerticesForNode` | 0x128250 | `src/gli/gli_shadowvol_v9.c` | array of 505 reals on the stack, loop over the number of points without a bound | bound |

Doubtful cases, not marked "sic": `CAM_fn_vComputeSpeed` (a difference from the minimum distance > 1 divides the
angular speed, < −1 multiplies it); `COL_fn_vCollideStaticSphereWithStaticAlignedBox` (0x97650: the contact point goes
to the world frame by translation only); `fn_vAddSubdivisionToAll` (0x1d06e0: flag 0x400, chosen according to the
number of points, is then set unconditionally); `GLI_xSendObjectElement` (0x1194e0: row 1 of the sprite matrix set to
0 with a scale, no effect because never used); `GAM_fn_bInitSoundTypes` (0x1aff60: the menu type takes the callbacks
of the third type); `WAT_vSpreadImpulse` (0x120b20: row stride fixed at 512 whatever the texture size);
`fn_vDisplayInGameMenu2D` (0x1c3ea0: exit confirmation texts hard-coded in English, not localized);
`fn_p_stCode4FormateTexte` (0x5acb0, case 535: the same value split into days, year = v/372, and into milliseconds,
hours without modulo 24; `sprintf` buffer of 8 bytes).

Wave 11 (functions written after the native skeleton):

| Function | Address | File | What the original does | What was doubtless intended |
|---|---|---|---|---|
| `AGO3_Transition::DisplayLoadingMessage` | 0x25120 | `src/ago/ago3_v11.c` | `sprintf` of the message **before** the `szText == NULL` test | test first |
| `WaterFx_vAddObjectEIT` | 0x1224c0 | `src/fx/fx.c` | writes +0x70 to +0x78 without testing the result of `new` | do nothing if the allocation fails |
| `FireFx_vAddObject` | 0xfb790 | `src/fx/fx.c` | adds a null object to the list if `new` fails | same |
| `AGO2_DisplayAuraStorm` | 0x18e40 | `src/ago/ago2_v11.c` | fractional part: signed truncation read back as unsigned (a negative value gives ≈ 2³²) | `x − (float)(int)x` |
| `AGO3_DigitalScoreDisplay::DisplayScore` | 0x273c0 | `src/ago/ago3_v11.c` | icon index not bounded; rolling digit ≥ 10 read outside the table | bound |
| `GLI_DRV_xSendElementTIToClip_TRIANGLES` | 0x116db0 | `src/gli/gli_v11.c` | alpha loops as `do…while`: 2³² iterations with 0 vertices; color written at word 6 even without a normal (stride of 4 words) | `while`; word according to the format |
| `GLI_DX8_vUseCurrentLightSet` | 0x115b80 | `src/gli/gli_v11.c` | reads the type before testing the rank: one slot past the table when nothing fits | test the rank first |
| `GLI_vSendObjectToLights` | 0x101bf0 | `src/gli/gli_v11.c` | local array of 50 flags not bounded by `lNbLights` | bound |
| `fn_vDisplayAll` | 0x19d880 | `src/ai_engine/display_v11.c` | one exit path (same player on all windows, window ≠ 0, no debug camera) does not release the drawing semaphore (probable) | release it before exiting |
| `AGO_vDisplayPart` | 0x15790 | `src/ago/ago.c` | without a material, exits without removing the oscillation offset (types 7, 8, 11); "side" vector (−dy, dz, 0) for nibbles 4 and 5 (sic?); `rand()` ignored (type 32) | remove the offset; (−dy, dx, 0) |
| `AGO_vAddParticleContd` | 0xb6a0 | `src/ago/ago.c` | type 71: zero size amplitude (0.3·x − 0.3·x); type 163: end point written into the particle of index `AGO_g_ulNbParts` (outside the array when it is full); `rand()` ignored (2023, 2028); the caller's vectors rewritten (2023, 2028, 3031, 3252, 3102) | — |
| `CreateType3AGO` | 0x119a0 | `src/ago/ago.c` | draw in [−UV1[2], 0]: amplitude not doubled (sic?) | [−UV1[2], UV1[2]] |
| `fn_ulDetermineUsefulDT` | 0x1aa9e0 | `src/ai_engine/engine_v11.c` | average over `ulCount + 1` slots (including the next one to fill) as long as there are fewer than 5 durations; result of `ceil` unused | `ulCount` slots |
| `fn_lLoadSnappedPictureFileNames` | 0x1a5400 | `src/ai_engine/menu_v11.c` | goes back to the start when `GAM_g_lCurrentSnapShot` is 100 instead of testing the number of photos: beyond 100 photos, writes outside the array; search never closed | bound; close |
| `fn_uiGetSomeBytes` | 0x1cd590 | `src/ai_engine/engine_v11.c` | with `ulSize` = 0, returns `p_ulBuffer[-1]` | return 0 |
| `FIL_fn_vSaveBMPInFile` | 0xa0b90 | `src/fil/fil.c` | swaps red and blue in the caller's image, which stays inverted | work on a copy |
| `fn_vOneTrame` | 0x15e950 | `src/main/main.c` | `FrameRateLimit` zero: `divwu` by zero (guard to 0 in the C, for hosts where the division raises an exception) | guard |
| `PLD_fn_vLoadFix` | 0x1629a0 | `src/pld/pld_fix.c` | the alignment before the languages always adds 4 − (address & 3), i.e. 4 bytes when the address is already aligned; a 30-character name read then ignored | `(4 − (a & 3)) & 3` |

Wave 12:

| Function | Address | File | What the original does | What was doubtless intended |
|---|---|---|---|---|
| `DrawToby` | 0xec5c0 | `src/gli/toby_v12.c` | direction B − A divided by the **square** of its length: the width of the ribbon depends on the length of the segment; the buffer is restarted from zero (DISCARD) as soon as 4 vertices are present (condition reproduced, not marked) | `1/sqrt(len²)` |
| `GLI_vSendEITToSpriteGenerator` | 0x112450 | `src/gli/gli_v12.c` | 4th component of the local face's vertices never written, then interpolated (stack leftover; set to 0 in the C) | write it |
| `GLI_fn_vCreateSpecialValueForElementOfObject` | 0x11d860 | `src/gli/gli_v12.c` | error paths: free over `NbUVSets` instead of `NbStages`, without a null test; leak if locking the indices fails; object read before being tested; write through uninitialized pointers if the material has more stages than `NbStages` (not reproduced) | — |
| `GLI_vDisplayLifeBars` | 0x1065b0 | `src/gli/lifebars_v12.c` | the vertex count always advances by 16 (8 to 16 drawn); extension reduced by a length X × scale Y (less certain); dial written at the address read before the second `Lock`; locking failure: fog not restored (also in the boss bars) | add the number drawn |
| `GLI_vDisplayBigBossLifeBars` | — | `src/gli/lifebars_v12.c` | counter at 0: the 4th quad (digit 1) is written but not drawn | — |
| `fn_vInitMenuPages` | 0x1c1540 | `src/m2d/m2d_v12.c` | `ulNbLines` of the message page reset to 0 twice, that of the recap never | `pages[Recap].ulNbLines = 0` |
| `fn_bEnumDeviceCallback` | 0x1332e0 | `src/ino/ino_ffb.c` | a device of another type is created then never released | `Release` |
| `FIL_fn_vLoadJPGFromFileWithoutInvertPicture` | 0xa2fd0 | `src/fil/fil.c` | after a libjpeg error (longjmp), no `jpeg_destroy_decompress` (leak) | destroy it |
| `C_WaterFx::Init` | 0x1235a0 | `src/fx/fx_v12.c` | box: X and Y over all the points, Z of the first only; index buffer larger than the strip written (reported, perhaps intended) | — |

Wave 13:

| Function | Address | File | What the original does | What was doubtless intended |
|---|---|---|---|---|
| `AGO3_FistSmoke::Init`, `AGO3_TurningFistSmoke::Init` | 0x2d090, 0x2deb0 | `src/ago/ago3_init_b_v13.c` | the sprite index goes back to 0 after 64, but each side has only 50 sprites: sprites 50 to 63 of side 0 overwrite those of side 1, those of side 1 go past the object | go back after 50; **fixed in native** (indices modulo 50: overflow that overwrote the method table of the neighboring object) |
| `AGO3_DigitalScoreDisplay::Init` | 0x27fd0 | `src/ago/ago3_init_b_v13.c` | +0x48 (`ulNbDigits`) receives the Z coordinate then is immediately overwritten by a 0/1 flag: the background (≥ 3 digits) is never drawn after Init | two distinct fields |
| `AGO3_CustomRipple::Init` | 0x25e80 | `src/ago/ago3_init_a_v13.c` | three `bt eq` on the same `X == 0` test: an axis (0, y, z) kills the effect | test for the zero vector (X, Y, Z) |
| `AGO3_Smoke::Init` | 0x2fe20 | `src/ago/ago3_init_a_v13.c` | `rand()` drawn then replaced by the constant 40 | — |

Waves 14 to 16:

| Function | Address | File | What the original does | What was doubtless intended |
|---|---|---|---|---|
| `GLI_DRV_bGetBackBufferInStretched24BppFormat` | 0xff480 | `src/gli/gli_v14.c` | centering bars computed on H − H × (height / width of the display): H instead of the requested width (identical for a square loading screen (vignette)); right column not covered; image buffer obtained by `GetBackBuffer` never given back (`Release`, leak of one reference at each capture) | the width; `Release` |
| `GLI_fn_hInitialize3DEnvironment` | 0x1013a0 | `src/gli/gli_v14.c` | a failure of `GetBackBuffer` returns 0 ("succeeded") without reading the frequency or the capabilities | return 1 |
| `Mmg_fn_vInitSpecificBlock` | 0x15d580 | `src/mmg/mmg.c` | "fill" mode: 2 words removed from the size, but the fill starts at the 5th word: it overflows by 2 words past the end of the block | start at the 3rd word (or remove 4 words) |
| `fn_b_WinMain_CreateMainWindow` | 0x17bb00 | `src/main/main_v16.c` | `if (MAIN_g_hRestoringDataBitmap == NULL) MAIN_g_hRestoringDataBitmap = NULL;`: no effect | free the image if it exists, then set it back to NULL |
| `WinMain` | 0x17bce0 | `src/main/main_v16.c` | "English" copied into a variable then compared with French, Spanish, Italian, German: only the English branch of the fallback texts can execute (Spanish translation of "Pause": "Rotura") | the chosen language |
| `fn_p_stListSelect` | 0x77130 | `src/ai_interp/lists.c` | the result list is copied over n × 4 + 8 bytes read from the stack past the working list (reproduced) | copy the size of the list |
| `AGO3_SwirlingBubbles_vProcess` | 0x2a640 | `src/ago/ago3_meth_c_v22.c` | queue head `(tête + 1) & 0x200` instead of `& 0x1ff` (falls back to 0 or equals 512; Display then reads past the end of the object); bitwise `and.` instead of `&&` (the position advances only one substep out of two); suspect: 4 places reserved per substep for 2 bubbles | `& 0x1ff`; `&&` |
| `AGO3_LightExplosion_vProcess` (suspect) | 0x291b0 | `src/ago/ago3_meth_c_v22.c` | alpha of the first series negative between 0.75 s and 1 s, rays still drawn | bound the alpha |
| `AGO3_GrowingUVAnimatedFireBall` Display / mobile Process | 0x30450 / 0x30630 | `src/ago/ago3_meth_b_v22.c` | Display does not use the image of the 4×4 sheet computed by Process (animation never visible); rise of the mobile version (0.15 × age per tick) probably dependent on the frame rate | use the computed image; multiply by dt |
| `AGO3_FistSmoke` / `AGO3_TurningFistSmoke` | 0x2c990, 0x2d7c0, 0x2da30 | `src/ago/ago3_meth_d_v22.c` | size and transparency read from the oldest sprite only; TurningFistSmoke reads FistSmoke's ring layout (never filled by its Init), its intermediate points (+0x200) are never drawn; indices modulo 64 or 50 depending on the function (overflow of the object on side 1); "below" indicator written per ring, read per point; magnification 0x3f999999 instead of 1.2f | — |
| Fist waves (`AGO3_WaveEnvelopedFist`, `…Fist2`) | 0x2c990–0x2f9b0 | `src/ago/ago3_meth_d_v22.c` | intermediate points of an extinguished entry drawn; WaveEnvelopedFist does not bound the index of the size profile (Fist2 bounds it to 50) | bound |
| `AGO3_HurricaneUpper_vProcess` | 0x2b460 | `src/ago/ago3_meth_e_v22.c` | reads `radii[25]`, past the table of 25 radii (last level huge); first level `(premier + 24) & 0x18` instead of `% 25`; `== 25` test impossible | `% 25`, bound 24 |
| `AGO3_LinkChainComputing_vDisplay` | 0x24520 | `src/ago/ago3_meth_e_v22.c` | loop up to and including `ulNbPoints2`: one point read past the path | `<` |
| `AGO3_CanRipple` Display / Process | 0x2ad50 | `src/ago/ago3_meth_e_v22.c` | base taken on the axis `ulAxis` but height always written into Z; assumed: new ring at absolute instead of relative height | write on `ulAxis` |
| `AGO3_Snowboard_SnowEffect_vDisplay` | 0x26570 | `src/ago/ago3_meth_e_v22.c` | draws only if an icon material is imposed (+0x2c) but draws with the base material (+0x14); traversal from +0x95c without going back to the start (no effect: always 0) | — |
| `AGO3_ScrollMatUV_vProcess` | 0x2c000 | `src/ago/ago3_meth_e_v22.c` | curve outside 0 to 3: uninitialized UV value | default value |
| `AGO3_Transition_vProcess` | 0x25340 | `src/ago/ago3_meth_a_v22.c` | vector passed to particle 262: only X initialized (Y and Z not read for this type) | — |
| `GLI_vDrawWorldQuadWithUVsAndFade`, `…AndAlpha`, `GLI_vDrawWorldQuadWithUVs` | 0x10b6f0, 0x10bd80 | `src/gli/gli_quads_v22.c` | the old draw mask is put back into the material's `xMaterialType` and not into the mask: `ulDrawMask` stays at 0xFFFFFBFF; the decorated name of 0x10bd80 announces 9 reals, the function reads 8 of them | put the mask back |
| `fn_vManageMenu2D` (loading page, in-game menu) | 0x1bf420 | `src/m2d/m2d_manage.c` | Enter asks for confirmation even when the list of saves is empty; after "yes", reads entry 0 (empty or stale name), ignores the read failure and loads `stFixed.szLevelName`, empty if no save has been written or read in the session | ignore Enter on an empty list (the "Continue" line of the start menu, on the other hand, is grayed out) |
| `MNC_fn_hOpenAreaFile` (static, called by `MNC_fn_pcLoadAreaWithAllocator` 0x15dbb0) | — | `src/mnc/mnc.c` | level file absent from the folder and from the root of the CD: endless loop on `fn_TestTheCDLabel` (which only reads Ubi.ini again); only the `.ptr` files display "Please insert the CD" | message, then give up |

## 2. Reads of uninitialized memory (undefined behavior)

The original reads a local variable that is never written, or copies stack that is never filled in. On the real
machine, the value is what the stack contained. The reference code sets these variables to **zero** (with a comment)
when that changes nothing in the defined behavior; otherwise the bench classes them as differences specific to the
bench.

- **Arc added by `WPG_fn_hBuildOrderedPathFromAtoB`** (0x6e380, `src/wp/wparclst.c`): the weight and the capabilities
  of the copied arc (r1+72, r1+76) are never written; for a path of a single node (direct arc A → B), the arc A → A
  added at the end receives stack leftovers. Set to zero in `src/` (wave 10, graft on Wood_19).

- **Parameter `stArg` of the AI functions** (`fn_p_stCode4Lit…ZDx`, text, mechanics, orientation and collision
  procedures, operators): `fn_p_stEvalTree` reads its initial content. Set to zero in `src/`.
- **Perso of the ultra-operator** (`hPerso`, see `AI_fn_hGetProcedurePerso`): uninitialized when the ultra-operator
  designates nothing. Set to `NULL` in `src/`.
- **`GLI_fn_vSetAdapterIdentifierByName`** (0xffee0): if `sscanf` fails (empty or malformed string), the adapter's GUID
  is filled with variables that are never written.
- **`GAM_fn_vReadUbiIniFileForGame`** (0x196840): same case, `sscanf` on an empty string.
- **Sound microphones** (`SND_fn_lCreateMicroSound`, `SND_fn_vSetRetMicroSound`, `SND_fn_s32AddVolumeLineSound`,
  `fn_vAddMicro`, `fn_vMicroInit`) and **`fn_v_EngMain_GlobalInitAfterCreateFrame`**: copy into an object stack bytes
  that are never filled in (in the code of the system library called).
- **`GAM_MultiVP_…`** (`src/gam/gam_viewport.c`): two local cameras uninitialized on some paths.
- **`MAT_fn_vCompose`** (0x6f90): when the destination is also a source, computes in a stack buffer that it fills
  completely only for valid types; for an invalid type (0 or ≥ 9), copies the 84 bytes all the same. No effect in
  game; cause of the unstable bench failures of `MEC_fn_vDynamicComputeAbsoluteMatrix` and
  `MEC_vTurnAroundZAxis` (the bench draws the type at random).
- **`fn_vBinary_LoadLevelFileAndSetEngineFields`** (0x1a3050): reads back the saved value of window 4, written only if
  there are more than 4 players. Set to zero in `src/`.
- **`usnd::CVar::CVar(const char *)`** (0x244c40, sound library): stores in the object (+21) a stack byte that is never
  written; seen when replaying `GAM_fn_bInitSoundTypes` (the value depends on the previous calls).
- **`ComputePixelWidthAndHeightOfString`** (0x16a760): parameter buffer of 8 bytes; a parameter of `\w`, `\h` or `\z`
  of 8 characters or more overwrites a temporary (the game's texts have 1 to 3).
- **`GLI_DRV_vFlipDeviceWithSyncro`** (0x1008d0, first flip): `GetDisplayMode` of the D3D8 device (the game's DirectX
  layer, outside the main fragment) boils down to `return D3DERR_INVALIDCALL` (0x8876086c) without writing anything;
  the refresh rate is therefore read from the field `ulRefreshRate` of a stack structure that is never filled in
  (72(r1)), almost never zero: `GLI_g_xRefreshRate` and the 60 measured frequencies receive an arbitrary integer (in
  game, a code address left on the stack: 0x1114d94, i.e. 1.79e7 Hz) instead of 60. Consequence: a measurement is kept
  only if it exceeds 10% of that frequency (never), the table keeps the arbitrary value and the active wait
  (1/duration > minimum + 20%) never triggers: no frame rate limiting in practice. Difference specific to the bench
  (stack content) in capture snap_v9 0110ed90_0; `src/` also reads the unfilled structure.
- **`fn_b_WinMain_CreateEngineView`** (0x17b960): the device attributes (`GLD_tdstDeviceAttributes`, 96 bytes on the
  stack at 80(r1)) are written only at fields +0x1c to +0x34; `GLD_bCreateDevice` writes +0x00 to +0x14 then copies the
  96 bytes into the allocated device: +0x38 to +0x5f (including `lWindowLeft`/`lWindowTop`) receive stack leftovers
  there (0x6f3968, 0x6bd6e0…). Set to zero in `src/` (`memset`); difference specific to the bench in capture snap_v9
  01189e20_0 (byte +0x39 of the device).

## 3. Returned values that do not match the name

Functions whose name promises a result that the original does not compute (the returned value is what is left in r3 or
f1), or that return a value despite a "v" prefix. The reference code notes it function by function.

- Result prefix but nothing returned: several HIE functions (`src/hie/hie.c`), `GEO_xReinitZFarTransparencyLevel`
  (0xe6e90, `src/geo/geo_zfar.c`) and two functions of `src/geo/geo.c`, two SND functions that return their argument
  (`src/snd/snd.c`, 0x1e65b0, 0x1e65f0), `GLI_xSetMaterialTextureScrollingOnOff` (f1 undefined),
  `GLI_lSendVisualSetToViewport…` (r3 without meaning).
- "v" prefix but a value returned: `fn_vNomALaCon`, `fn_vNomALaCon3` (`src/ai_engine/divers.c`).
- `GAM_g_szRootDirectory` (0x24beb8): also read as a single byte by an AI function (`functions6.c`).

## Game data

- **Checksum of the fix in the Mac levels**: `PLD_tdstLevelHeader.ulFixChecksum` has a different value in each Mac
  level (menumap 0x0a0008cf, intro_15 0x0a286957, wood_11 0x09f8b113…) and never the sum of fix.lvl (0x0a0eae15): the
  levels rebuilt for the Mac were not updated. The game only displays
  "level checksum doesn't match with fix checksum !!!" (`PLD_fn_vLoadLevel`) and continues.
- **tower_30, PC version**: the collision element `COL_tdstElementIndexedTriangles` at 0x1070a8 of the level zone has
  7,340 faces, but its list `d_xListOfFacesEdges` has only 12,574 entries (instead of 3 × 7,340) and overflows onto
  `d_stListOfEdges` (4,191 edges): the PC game reads reals as edge indices (up to ±32,760) in
  `COL_fn_vCollideStaticSphereWithFaceEdge` (`src/col/col.c`). The Mac data, redone, is correct (11,271 edges for the
  same element). No other case in all the Mac and PC zones (wave 19). The port does not bound these indices and
  therefore reads, like the PC game, unrelated reals (10,525 indices, 3,638 faces). Computed on the file (2026-12-23):
  all these reads stay within the level zone (7.4 MB), so no crash is expected; the effect on the collisions of this
  mesh has not been tried in game.

## Sound (usnd, Ubisoft ADPCM)

Observed by the study of the sound banks (`docs/en/son_banques.md` §7), code of the Mac fragment:
- `my_g721_dec`: the lower bound of coefficient a1 compares a2 with a2 − 960 and therefore never acts.
- `unpack_input_mac`: for a final subframe of 4k + 1 or 4k + 2 bytes, the last word is read past the subframe (buffer
  leftover): at most the last 2 to 4 codes of a sound. The port's decoders put 0 there.
- `GetDataSample`: the 1st sample of each channel is replaced by word +8 of the 1st frame header (0 in
  practice).
- `TAdpcm::Decoder` (Mac) stores two int16 by `a | b << 16`: on a big-endian processor, the order of each pair of
  samples is reversed in memory, unless there is downstream processing that was not followed (the PC is in natural
  order).

## 4. Leftovers from other versions (no effect in this one)

AI procedures that evaluate their arguments without doing anything in Mac version 1.0.2: language (PS2 version), cheat
679, AGO 694 to 696, shadow mode 407 to 409, memory card, segment display 708… (see `src/ai_fn1/procedures3.c`,
`src/ai_fn2/proc_interface.c`, `src/ai_fn2/proc_manette.c`, `src/ai_fn2/proc_perso.c`), and `LNK` 0x8ffd0 (empty
procedure). The display drivers without effect on Mac always return "succeeded"
(`src/gli/gli.c`).

## 5. Dependencies on the Mac's Direct3D wrapper (IndirectX)

The reference code calls Direct3D 8 as the Mac's wrapper translated it to OpenGL; a real Direct3D 8 (and the port's
emulation, `port/glue/d3d8.c`) must reproduce these differences:

- `GLI_fn_vBlitSurfaceForBlitInBackBuffer` (0xee5c0, `src/gli/gli_2d.c`): `DrawPrimitiveUP` with a **stride of 0**;
  IndirectX takes the size of the current vertex format, Direct3D would repeat the first vertex (invisible quad).
- `GLI_DX8_bCopyBitmapToSurface` (0xfdd50, `src/gli/gli_dx8.c`): 8888 (and 16-bit) images from the Mac's GF files
  passed to `D3DXLoadSurfaceFromMemory` as **PowerPC words** (bytes A, R, G, B), whereas Direct3D expects
  little-endian words (B, G, R, A); the 888 images too, as R, G, B (read by IndirectX as a big-endian word), where
  Direct3D expects B, G, R (fixed on 2026-12-10, commit ef02353: they had first been believed to be B, G, R, which
  swapped red and blue; `docs/en/portage_natif.md`, "Red lums blue, bluish forest").

## Withdrawn entries

- `MEC_fn_vGiObstacleManagement` (0x1515d0): the block "ceiling touched at a single point" had been declared
  unreachable. It was an inverted condition in the C (test of ceiling type 7/8); it is reached when all the ceilings
  are of type 7/8 (wave 10).

## For a port

The reference code stays faithful. A port that wants to fix these errors should do so **outside** the reference code,
or behind an option, and check the effect in game: some errors are compensated for elsewhere. The entries of section 1
have not all been observed in game: those verified only at the random bench remain to be confirmed on captures.
