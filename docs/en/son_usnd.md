# Sound: the usnd layer as seen by the game (catalog, 2026-12-09)

*[Version française](../son_usnd.md)*

**User's decision.** usnd, Ubisoft's sound engine, is in C++ in the Mac port. It is **not
decompiled**: its interface is kept, and a modern audio library will come behind it. Before that, two things
were inventoried:
- the calls from the game to usnd;
- the behaviors that the player sees in game.

This document is the catalog of them. The addresses are those of the Mac 1.0.2 fragment. The original code can be read with
`tools/disas.py NOM`.

## Architecture

```
src/ (game, including src/snd/snd.c: the part of the SND interface already written in C)
  │  53 functions not written: SND_fn_…, C++ methods (mangled names), volume modifiers
  ▼
port/glue/snd.c        game side (headers of src/, R3_NATIVE): actor types, actors, channels, handles,
  │                    semaphores, volume lines, jingles, theme, mics; well-formed objects where snd.c reads
  ▼
port/sound/r3_sound.h  abstract sound layer: banks, events, buses in dB, voices, 3D, listeners, markers
  ▼
port/sound/<R3_SOUND>/ backend: sdl3 (mixer, 3D, themes; since 2026-12-10) or null (silence, state kept)
```

- The build chooses the backend with `R3_SOUND`: `sdl3` by default in all the build scripts,
  `R3_SOUND=null` for silence.
- Outside a backend, no code calls an audio API.

## The usnd model as the game sees it

| usnd object | Role | What the game reads in it itself (src/snd/snd.c) |
|---|---|---|
| `CLinkTypeActorCont` | Singleton. `usnd::stree` tree, from the identifier to the actor type. | Header of the tree (`pHeader`), in-order traversal with the sentinel `SND_g_stTreeNilNode`, type at +0x14 of the node. |
| `CLinkTypeActor` | Type of sound object: sound effects, voice, music, ambience, menu. Carries a volume line and 15 callbacks. | `pFirstActor` (+0x74) |
| `CLinkActor` | One actor per sound object (the superobject, or -1 for "no object"). | `pFirstExtraEvent` (+0x0c), `pNext` (+0x74) |
| `CExtraEventActor` | Channel of an actor, key (object of the channel, event type). Carries playing sounds, each with its handle. | `pNext` (+0), and the word at +0x24 (`lPaused` in snd.h, see below) |
| `CEventResData` | Event. The game designates it by `SND_tduRefEvt`, in reality a pointer returned by `SND_fn_pstGetBlockEventFromId`. | `xSemaphore` (+0x1c), `lType` (+0x28), `stResData` (+0x2c) → object → resource (+0x0c) |
| `CSoundSemaphore` | At most N simultaneous sounds. | Nothing: it is opaque to the game. |
| Volume modifiers | Named "volume line modifier = N", one per line. Volume 0 to 127, converted to dB by `SND_g_a_xIntToDecibel`. | Nothing |
| `Jingle` | While a jingle plays, its line is reduced by half. | Nothing |
| Mics (`CLinkMicroCont`) | Listeners, with 17 callbacks of the game. | Nothing |

**Correction of `src/snd/snd.h`.** The word at +0x24 of `CExtraEventActor`, named `lPaused` and marked "supposé" (assumed), is
in fact the **event type** of the channel.
- `CLinkActor::mfn_poGetExtraEventActorInstance` (0x1e7770) compares it with the `lType` (+0x28) of the event.
- `SND_fn_s32GetSoundHandleState` therefore only looks at the channels of events of type 0.
- The glue stores the type at this place, which preserves this behavior.

**Handles.**
- They come from a global counter that starts at 2 (TOC 0x45dc).
- A request returns:
  - the handle (≥ 2) of a started sound;
  - 1 for a stop event that was executed;
  - -2 if nothing was done.
- The value is kept in `SND_g_lCurrentSoundHandle`, which the AI function 0x387c0 reads.

**States of a handle** (`SND_fn_s32GetSoundHandleState`):
- 0: playing;
- 2: stopped;
- 3: unknown type or actor;
- -1: handle -2.

**Event types** (`lType`, read by `SND_fn_s32SendRequestSound`):
- 0, 2, 3, 4, 6: play;
- 1: stop the resource on the channel of the object;
- 5: stop everything (`SND_fn_vKillAllObjectTypeSound(-2)`);
- 7 and above: no effect.

## Catalog of the 53 functions

Abbreviations used in the tables:
- "Ref": referenced in (file of `src/`);
- "Result": what the game does with the returned value.

The declarations are those of the files cited, or those of `src/snd/snd.h`.

### Requests and state of the sounds

| Function (address) | Signature | Callers | Result, objects read | To preserve |
|---|---|---|---|---|
| `SND_fn_s32SendRequestSound` (0x1e3000) | `ubiS32 (lObject, lVoice, lType, SND_tduRefEvt hEvent, lPriority, void (*)(long))` | Cutscenes (`cine.c`, 4 channels), sector entry sounds (`gam_dynhie.c`), sector ambience and music (`gam_level.c`), menus (`menu.c`), reinitialization (`reinit_v7.c`), theme given back (`procedures2.c` 753) | `cine.c` returns the handle; the others ignore it. The handle is kept in `SND_g_lCurrentSoundHandle`. | The lock is tried without waiting: if it is busy, the request returns -2 and keeps nothing. With the ambience type, the theme is kept. Then comes the dispatch on the event type. The semaphore of the event (`xSemaphore` ≠ 0) is created if needed, its maximum forced to 1; if it is full, the request is refused. The actor and the channel are created if needed. The end function is kept (all the callers pass NULL). |
| `SND_fn_s32SendRequestSemaphoreSound` (0x1e3380) | `ubiS32 (lSemaphore, lObject, lVoice, lType, hEvent, lPriority, fin)` | Animation events (`events.c`: sound synchronized with a frame of the animation, channel = object of the animation channel), AI sound procedures (`sons.c`), event slot (`procedures.c` 811) | Ignored | The semaphore `lSemaphore` (-3: none) is already full: the request is refused. Otherwise, the request is registered with the semaphore with (object, type, handle). |
| `SND_fn_s32SendRequestJingle` (0x1e3270) | `… , ubiS32 lLine` | `sons.c` (jingle procedure, music line) | Ignored | If the sound starts, `Jingle::fs_vAddJingle(objet, type, poignée, ligne)` is called: the line goes to half the requested volume until the end of the last jingle of the line. |
| `SND_fn_vChangeVolumeSound` (0x1e2d50) | `void (lObject, lEvent, lType, lVolume)` | `sons.c` (volume procedures 768 to 770) | — | **Empty** in the Mac port (`blr`): reproduced as is. |
| `mfn_bSoundPlaying__14CLinkTypeActorFv` (0x1eaa00) | `ubiU8 (SND_tdstLinkTypeActor *)` | `SND_fn_bIsTypePlayingSound`, on the AI condition of `conditions.c` | Value returned to the AI | True if a sound of the type is playing, pause included. snd.c may pass NULL when the type is unknown. |
| `fn_bIsSoundPlaying__16CExtraEventActorFl` (0x1e5130) | `ubiU8 (extra, lHandle)` | `SND_fn_s32GetSoundHandleState`: AI function 425 to 429, jingles, semaphores | 0 or 2 for the AI | The sound of this handle is playing on the channel. The original also counts the deferred requests (`PostponedPlay`). |
| `fn_bIsSoundPlaying__16CExtraEventActorFPQ24usnd8CResData` (0x1e5260) | `ubiU8 (extra, CResData *)` | `SND_fn_bIsSoundPlaying`: AI function 0x38460, "is the event playing?" | Value for the AI | The resource is playing on the channel. |
| `fs_vEmpty__13PostponedPlayFv` (0x1f3440) | `void (void)` | `SND_fn_vKillAllObjectSound` | — | Empties the queue of deferred plays. Not applicable here: the voices start as soon as the request is made. |

### Container of the types, actors and channels (methods of the fragment, called by snd.c)

| Function | Role | To preserve |
|---|---|---|
| `mfn_roGetInstance__18CLinkTypeActorContFv` (0x1eb0f0) | Singleton. | Returns a well-formed tree that snd.c traverses on its own (`SND_fn_bIsSoundPlaying`), even if it is empty (header). |
| `mfn_s32AddActorType__18…FlPC22_tdstAllRetObjectSound` (0x1ecf90) | `GAM_fn_bInitSoundTypes` passes the **line** and the 15 callbacks. | The modifier "volume line modifier = <line>" must exist, otherwise the function returns -1. The identifier comes from a common counter that starts from 0 and advances even on failure. The type receives the actor -1 ("no object") right away. The original replaces incomplete callbacks with those of a ghost object (0x1291c). |
| `mfn_poGetActorTypeFromId__18…Fl` (0x1ed8c0) | Lookup of a type. | Returns NULL if the type is unknown. snd.c uses it to return state 3. |
| `mfn_bExecuteActorType__18…Fll` (0x1ecb70) | Command 1 (stop), 2 (pause) or 3 (resume), for one type or for all (-2). | Counted, nested pauses (`SND_fn_vPauseSound` / `SND_fn_vResumeSound`, in snd.c). General stop (`SND_fn_vKillAllObjectSound`): pause, stop, 10 synchronizations, semaphores destroyed, scan of the actors, theme forgotten. |
| `mfn_vSetDefaultRolloff__18…FPC13_RollOffParam` (0x1ec8d0) | Default rolloff. | Written to `SND_g_stDefaultRollOff`, which `SND_fn_vGetDefaultRollOff` reads back. The two distances are **16.16 integers** (8 and 64 by default), and not floats as snd.h assumes. |
| `mfn_poGetActorFromIdInTypeActorInstance__14CLinkTypeActorFl` (0x1eadd0) | Actor of an object. | Linear search. Returns NULL if the actor is unknown, which gives state 3. |
| `mfn_bExecuteActorInTypeActorInstance__14CLinkTypeActorFll` (0x1eab10) | Command on the sounds of an actor. | `SND_fn_vKillObjectSound2`: stop of the sounds of an object (death, deactivation). |
| `SND_fn_vScanActor` (0x1e43d0) | Scan of each channel of each actor (internal command 1101 of usnd). | Called after the general stop. Here, it frees the empty channels. |

### Semaphores

| Function | Role | To preserve |
|---|---|---|
| `mfn_roGetInstance__19CSoundSemaphoreContFv` (0x1f3080) | Singleton. | — |
| `mfn_poAddSoundSemaphore__19…Fll` (0x1f0b00) | AI procedure 779 (`SND_fn_s32AddSemaphoreSound`). Returns the identifier, or -3. | The identifiers -3, -2 and -1 return NULL. An existing semaphore receives the new maximum. |
| `mfn_bRemoveSoundSemaphore__19…Fl` (0x1f07e0) | AI procedure 780. | — |
| `mfn_vDelete__19…Fv` (0x1f18d0) | General stop. | All the semaphores are destroyed. |

**Release of a place.** At each frame, a request is removed from its semaphore when the state of its handle
is no longer "playing". This limits the number of simultaneous sound effects of the same kind: footsteps, impacts…

### Volume lines and jingles

| Function | Callers | To preserve |
|---|---|---|
| `fn_bCreateVolumeModifier` (0x1f4110) | `SND_fn_s32AddVolumeLineSound` | Creates the modifier at 0 dB. |
| `fn_bSetVolumeModifier` (0x1f3f60) | `SND_fn_vSetVolumeLineSound`, called by the options and the menus (14 calls) | Volume clamped to 0..127, then dB = `SND_g_a_xIntToDecibel[v]`. Returns false if the modifier does not exist. |
| `fn_s32GetVolumeModifier` (0x1f4020) | `SND_fn_s32GetVolumeLineSound`, called by the AI function 430 to 434 | Returns the first k such that dB < table[k+1]; 127 beyond. -1 if the modifier does not exist. |
| `fs_uGetOldVolume__6JingleFll` (0x1e6db0) | Reading of a line | If a jingle reduces the line, returns the **requested** volume; otherwise, that of the modifier. |
| `fs_uGetVolume__6JingleFll` (0x1e6e20) | Setting of a line | If a jingle reduces the line, keeps the requested volume and applies `(u8)(v × 0,5)`. |
| `fn_vInitDefaultValuesForSoundVolumes` (0x19dd00, **function of the game**) | `gam_firstinit.c` | Options and lines: music 90 and voice 127, or 0 and 0 if the music is off (CMacGame, virtual method 13, code "nomu"); sound effects, ambience and menu at 90; volume of the videos = sound effects. Here, the switch-off is the "NoMusic" setting. |

**End of a jingle.** `Jingle::fs_vSynchronise` (0x1e6ec0) runs at each frame. It removes a finished jingle (state
other than 0 or 1), only one per line and per frame. A line that has no jingle left gets its requested volume back.

**Crossed lines.** The pairs (line, type) of `GAM_fn_bInitSoundTypes` are crossed, as `gam_sound.c`
notes. This order must be kept: line 0 → type 0, and so on.

### Musical theme

| Function | To preserve |
|---|---|
| `SND_fn_vSaveLastTheme` (0x1e3810), AI procedure 752 | `SND_g_hSavedTheme` is reset to 0. If the current theme (`SND_g_hCurrentTheme`, kept by `SND_fn_vStoreCurrentTheme`, 0x1e3950) is still playing on the channel (-1, type 0) of the actor -1 of the ambience type, it is set aside. Otherwise, it is forgotten. Procedure 753 restarts it with `SND_fn_bGetLastTheme`, for example on return from a mini-game. |

**What a theme is.** It is a "play" event whose resource carries the property "OnIsTheme"
(SNDHARMONX: interactive music). The backend indicates it in `R3SND_EventInfo.bIsTheme`.

### Mics

| Function | To preserve |
|---|---|
| `mfn_roGetInstance__14CLinkMicroContFv` (0x1e82d0) | — |
| `mfn_bSetMicroInterface__14…FPC21_tdstAllRetMicroSound` (0x1e9ac0) | Copies 16 of the 17 functions: entry 12 (`RetMicroSonoreFILTRE`) is **not** copied. Returns false if it is passed NULL. |
| `mfn_s32AddMicroInstance__14CLinkMicroContFv` (0x1ea150) | `ms.c`, creation of a mic. The identifier comes from a counter that starts from 1: the first mic receives 2. The mic callbacks receive this identifier. |
| `mfn_bRemoveMicroInstance__14CLinkMicroContFl` (0x1e9bb0) | — |
| `fs_roGetInst__Q24usnd13CMicroManagerFv` (0x231c60) | — |
| `fs_vSetPanOn__Q24usnd13CMicroManagerFb` (0x1e29b0) | `SND_fn_vSetPan` (cutscenes). Panning active at the start (data+0x1b804). |

### Events, data and banks

| Function | Callers | To preserve |
|---|---|---|
| `fs_roGetInst__Q24usnd12CIdObjPtrMgrFv` (0x227480), `f_poGetIdObj__…FRCQ24usnd5CUUID` (0x227040) | `SND_fn_pstGetBlockEventFromId`, called when the fix and the level are loaded (identifiers of the slots replaced with addresses) and by the menu sounds | Returns NULL if the identifier is unknown; in that case, `GAM_g_bAmbianceSoundActive` is false. A given identifier always gives the same address, which the game keeps from one level to the next. |
| `SND_fn_iInitSound` (0x1db640) | `gam_firstinit.c` | Runs only once. Output 44.1 kHz, stereo, 16 bits. Default rolloff 8 and 64, which the original reads back from `dll\SND_CPA.INI` (`[Options]`, `SXD_DIST_SATUR`, `SXD_DIST_BACK`). Sets `SND_g_bSoundInitialized` to 1 and returns 3. |
| `fs_vDesInit__Q24usnd12CL2PCCoreMgrFv` | `SND_fn_iDesInitSound` | Engine shutdown. |
| `fs_vUpdate__Q24usnd12CL2PCCoreMgrFv` | Pause and resume | Applies the changes right away. |
| `SND_fn_vSynchroSound` (0x1e2a80) | Start of `fn_vEngine` (once per frame, pause included), demo, general stop | Lock tried without waiting: if it is busy, the frame is skipped. Order: deferred plays, mics, actors, semaphores, jingles, then the engine. |
| `SND_fn_vSetSoftDirectory` (0x1e1380) | Initialization | **Empty** in the original. |
| `SND_fn_bAddDataDirectory` (0x1e1760) | `fn_vInitSoundDirectories`: path option or current folder, then `<données>BIN\World\Sound\` | — |
| `SND_fn_vPurgeDataDirectory` (0x1e13c0) | Change of the data path by a script | Empties the list, then puts "." back. |
| `SND_fn_bInitDataLoadSnd` (0x1dfee0) | Loads ("Rayman3") | — |
| `SND_fn_bLoadBank` (0x1de750) | Load of the family, of the actor, of the transition, of the level; AI procedure 781 | The result is ignored everywhere. |
| `SND_fn_vFinishLoad` (0x1db930) | End of the banks: "fixe", transition, "GAME" | — |
| `SND_fn_bUnloadBank` (0x1de650) | Unloads; AI procedure 782 | Empties the caches and **forgets the theme** (`SND_fn_vClearLastTheme`). |
| `fv_FlushCache…CIdObjLoader` (0x21e950), `f_vClearIndex…` (0x21c020) | `SND_fn_bDesInitDataLoadSnd` | — |

### Miscellaneous

| Function | To preserve |
|---|---|
| `SND_fn_vSetDopplerFactorSound`, `SND_fn_vSetStereoSound`, `SND_fn_vSetMusicFadeOut` | **Empty** in the Mac port. The stereo setting of the menu (`menu2d.c`) and the AI functions 243 to 263 therefore have no effect on the sound, as in the original. |
| `usnd_vLockSTL` / `usnd_vUnlockSTL` (0x1e2530 / 0x1e24d0) | Reentrant lock, created at the first call. The transition thread takes it around the suspension of the main thread (`engine_v11.c`). |

## The other direction: callbacks that usnd calls in the game

### Sound objects

`_tdstAllRetObjectSound`, 15 pointers, `GAM_g_a_stObjectSoundCallbacks`: 4 sets, functions of `src/ai_engine/soundobj.c`
and `game.c`. The identifier `lObject` is the superobject stored in a `ubiS32`.

| # | Callback (set 0) | Role |
|---|---|---|
| 0 to 2 | `fn_s32ObjectTypeAnimationX`, `Y`, `Z` | Position of the object, in 16.16 |
| 3 to 5 | `…VX`, `VY`, `VZ` | Velocity, in 16.16 |
| 6 | `fn_u8RetObjectReverbNull` (not in C) | Reverberation |
| 7 | `fn_s32ObjectTypeAnimationExtraCoef(lObject, uRefEvt, *vitesse, *b, *c)` | Speed of the perso (16.16, >> 7); returns 1.0 |
| 8 | `fn_s32ObjectTypeAnimationSwitch(lObject, lSwitch)` | **Sound material** of the ground, wall or ceiling touched, for switch 1: choice of the footstep sound according to the surface |
| 9 | `fn_bObjectTypeAnimationLink(lObject, lMicro)` | Audible from the mic: main perso, same sector, or sector in sound interaction with a non-zero volume |
| 10 | `fn_bObjectTypeAnimationPosition(lObject, lAutre, *v)` | Position. That of the object of the channel if there is one |
| 11 | `fn_bObjectTypeAnimationVelocity` | Velocity |
| 12 | `fn_bObjectTypeAnimationLinkBis(lObject, lAutre, lMicro)` | Calls callback 9; this is the one usnd uses to test audibility (0x1e5b30) |
| 13 | `fn_bObjectTypeAnimationRollOff` | Rolloff specific to the object |
| 14 | `fn_bObjectType…Info(lObject, lParam, sz, taille)` | Debug text |

Remarks on these four sets:
- sets 2 and 3 (music, ambience) have no position: `fn_bObjectPositionNull`;
- in native, the "not in C" entries are null (generated globals); the glue never calls a null callback;
- the original replaces an incomplete set with the ghost object, which amounts to the same for the music and the ambience.

### Mics

`_tdstAllRetMicroSound`, 17 pointers, `fn_vInitMicrosFunction` in `src/ai_engine/ms.c`:

| # | Callback | Role |
|---|---|---|
| 0 to 11 | `fn_rGetMicroCoordinateX`… | Position, velocity, normal and tangent, in 16.16 |
| 12 | `RetMicroSonoreFILTRE` | Filter; not copied by the original |
| 13 to 16 | `fn_bGetMicroPosition`, `Velocity`, `Normal`, `Tangent` (lMicro, *v) | The same values, as vectors |

### `mfn_bSoundPlaying` (0x1eaa00): established semantics

Each channel has a usnd object (`CActorResObj`, +0x0c) whose context (`CActorProgramContext`, +172) holds the running
objects. Method 9: `fv_bAreThereRunningObjs` (the most recent running object is not resident). Method 5:
`fv_uiGetAllRunningObjs(NULL, 0)`. The traversal goes from the first actor up to the actor −1, excluded, and returns true at the
first channel that has a playing sound; otherwise, it only looks at the first channel of the actor −1: at least 2 running
objects (the object of a channel without an object is the Themeactor, with the resident theme manager). The actors are
inserted at the head: the actor −1, created with the type, is the last. Same code on PC (methods 7 and 3, `setnbe`).
Differences: the original creates an internal actor type 0 (`mfn_bInitActorResData`) and numbers the types of the game from
1 (Voice=1, Sound=2, Amb=3), against 0 in the glue (no effect as long as everything goes through the globals); an object
actor without sound is destroyed at synchronization (`mfn_bSynchroniseActorInstance`), the glue keeps it.

### Markers (usnd to game direction)

- Marker slot: 40 bytes in the data, that is a name of 32 bytes, a pointer to a buffer and a
  size. `CMusicMarkerNotifTarget::fv_vVarChanged` (0x1e6ab0), called when `sMarker` of the Themeactor changes: for
  the slots 0 to n−2, if the name of the slot is a prefix of the marker (`strnicmp` of the MSL, case
  insensitive, over the length of the name; empty name: always), its buffer is emptied then receives the marker (`strncpy`,
  size − 1); the last slot always receives the last marker. Called at each assignment of `sMarker`,
  including with the same value (`CStringVar` does not compare).
- In native (2026-12-11): `AI_tdstMusicMarkerSlot` = `szName[0x20]`, `szMarker` (+0x20), `lSize` (+0x24); 48
  bytes in native. The loader copies `szName` as a string (tables regenerated). The SDL 3 backend returns each
  marker of an audible theme part as `R3SND_MARKER_MUSIC` with its label (`szLabel`); outside a theme, the
  letters are `R3SND_MARKER_PHONEME` and the rest `R3SND_MARKER_OTHER`. `r3snd_vPollMarkers`
  (`port/glue/snd.c`) passes them to `r3snd_vMusicMarkerChanged`, a rewrite of 0x1e6ab0. Intended differences: no
  slot (n ≤ 0) or null buffer: nothing is written (the original would write outside the array). Trace:
  `R3_TRACE_MARKERS=1`. Example Menu_00: slots "MBack", "MFore" and a last one without a name; the `MbackNNN`
  fill 1 and 3.

- `SND_g_cLastMarker`: last phoneme of the current voice. `fn_vPlayNewLipsSynchro` (`lips_v7.c`) reads it to
  **synchronize the lips**. The "lips" sound procedure resets it to 42 (none) before each line of dialogue.
- Musical marker slots (`SND_fn_p_stSetMusicMarkerSlots`, buffer `szMarker` at +0x20): the AI
  function 0x38460 reads them, procedure 812 empties a buffer.
- The backend supplies them through `R3SND_PollMarker`. The glue stores them at synchronization.

### End of a sound

- The last parameter of the requests, `PFl_v`, receives the handle when the sound ends or is stopped.
- All the current callers pass NULL. The glue handles it all the same.

## Behaviors to preserve (the most visible)

1. **End of sounds awaited by the logic.** The AI (functions 425 to 429 and 0x38460, condition "type playing"),
   the semaphores and the jingles wait for the end of the sounds.
   - The states follow the usnd values: 0 playing, 2 stopped, 3 unknown.
   - Only the channels of events of type 0 count.
   - A pause does not end the sound.
2. **Sounds synchronized with the animations.**
   - `events.c` goes through the semaphores.
   - The channel is the object of the animation channel: one sound per (object of the channel, event type), several sounds at
     once possible on a channel.
   - Switch 1 chooses the ground material.
3. **Volume lines.**
   - 0 to 127, converted to dB by the game's table; read back as requested.
   - Music reduced by half during a jingle.
   - Default values taken from the options.
4. **Nested pauses** (menu, loss of focus) and **general stop** on level change. The sounds of an
   object stop with it (`SND_fn_vKillObjectSound2`).
5. **Musical theme** set aside then restarted (procedures 752 and 753). It is forgotten when a bank is unloaded.
6. **3D.**
   - Position and velocity of the objects and mics through the callbacks.
   - Object inaudible outside the sectors in sound interaction.
   - Rolloff 8 → 64 by default.
   - Panning cut and restored by the cutscenes.
7. **Lips** through the phonemes. **Menus**: sounds without an object on the menu type.
8. **Empty behaviors of the Mac port**, kept empty: Doppler, stereo, music fade-out, volume of an
   event.

## Null backend: choices

**Rule.** A voice is "playing" until the next update of the backend, `R3SND_Update`. It is therefore finished
at the start of the next frame, since `SND_fn_vSynchroSound` calls it at the start of `fn_vEngine`.

**Why "playing until stopped" does not work.** The AI, the cutscenes and the jingles wait for the end
of a sound. With that rule, they would stay stuck: a line of dialogue never finished, music reduced forever,
a full semaphore that refuses every following sound effect.

**Why not "zero duration" either** (finished as soon as requested). A test done in the same frame as the request
(current handle, then state) would see the sound already finished. With usnd, on the contrary, the playback is deferred to the
next synchronization and it is "playing" as soon as requested.

**Consequences of the chosen rule:**
- a test done just after the request succeeds;
- on the next frame, the sound is finished;
- a loop restarted by the AI "if the sound is no longer playing" is restarted once per frame, which has no
  audible effect;
- a paused voice does not advance.

**Environment variables of the backend:**
- `R3_SOUND_NULL_MS=n` gives each voice n ms of played time, to exercise the waits;
- `R3_SOUND_STATS=1` prints the counts at shutdown.

**What the null backend declares:**
- all the events are "play", without a semaphore, and their resource is their identifier. The game receives
  well-formed events and all the machinery of the glue is used;
- no need for 3D or markers. The glue therefore does not call the object callbacks, which matters in 64-bit
  (see below). The lips do not move.

## 64-bit port: open points (outside port/)

- **`SND_tduRefEvt` is 32 bits wide** (`ubiU32`), but it is a pointer. The data stores it in
  4-byte slots:
  - union `ulId` / `p_stBlockEvent` of `PLD_tduSoundEventSlot`, written by `pld_load.c` and `pld_fix.c`: an
    8-byte pointer overflows it;
  - AI values (`lValue`) and `SND_g_hCurrentTheme`.

  The glue accepts a reference reduced to its low 32 bits (`r3snd_p_stEventFromRef`). However,
  `SND_fn_bIsSoundPlaying` (`src/snd/snd.c`) converted the reference to a pointer and dereferenced it: crash in
  native. **Fixed on 2026-12-11** (commit c1bf221): under `R3_NATIVE`, snd.c finds the event through
  `R3_SND_pstEventFromRef(uintptr_t)` of the glue, and the condition "is this sound playing?" receives the reference as a
  pointer; PowerPC assembly unchanged.
- **Signatures that disagree between files.** `uEvent` is declared `ubiS32` in `cine.h` and `gam_dynhie.c`, but
  `void *` elsewhere; `lObject` is `HIE_tdstSuperObject *` in `events.c`. Under the arm64 ABI, the high 32 bits
  of an `int` passed in place of a pointer are undefined: the glue only relies on the low 32 bits of both.
- **Sound objects**: they now go through pointer-sized integers (`R3_intptr_t`) in all
  the callers and callbacks of the game. The 3D of the SDL3 backend is active by default and was checked in Intro_10.

## Differences and uncertainties

- **Use of the glue:**
  - immediate playback, not deferred (`PostponedPlay`);
  - a channel can carry several sounds. The original allows it too: list of handles at +80 of the channel. But it
    is not known whether a new sound cuts the previous one on the same channel (`mfn_bPlay`, 0x1e4aa0, not read in full).
- **Stop event (type 1)**: the glue returns 1 if the channel exists. The original returns the result of
  `CExtraEventActor::mfn_bExecute`.
- **Priority of the requests**: passed to the backend, always 0 in the game. The voice management (voice stealing) remains
  to be taken from usnd if a real backend needs it.
- **Semaphores**: the exact release condition in `CSoundSemaphore::f_vSynchro` (0x1ee180) was not
  read. "State of the handle ≠ playing" was used.
- **End function**: the glue also calls it on stop. It is not known whether the original does, and no caller
  uses it.
- **`fn_vInitDefaultValuesForSoundVolumes`**: the "nomu" question of CMacGame is replaced with the
  "NoMusic" setting.
- **`SND_fn_vScanActor`**: the glue keeps the actors and frees the empty channels. A stopped handle therefore stays in
  state 2 after a general stop.
- **Choice of the nearest mic** (`SND_g_iNearestMicro`): the glue takes the first mic as the listener of the
  audibility link. The backend receives all the mics.

### Mics (native port, 2026-12-11)

A single mic in practice, that of the camera. Audibility: callback 12 (`LinkBis`) true from one of the mics, or no
mic (0x1e5b30). Rolloff: callback 13, that of the MSSound of the perso, otherwise 8, 64 and `int2dB(0)`; usnd makes it a
`CRolloffParam(saturation, fond, int2dB(drapeau))`, and `f_fGetVolumeFromDistance` (0x235160) interpolates in the scale
0..127 of `SND_g_a_xIntToDecibel`. Several mics: maximum volume, weighted panning (0x231a30).
