# .dbg files of Rayman 3 HD (PS3) and names carried over to the Mac data

*[Version française](../format_dbg_hd.md)*

Study of 2026-12-10. Data read, never written:
`Rayman 3 HD (Trial)/NPUB30714_dec/USRDIR/GamedataBIN` (fix.dbg/.lvl/.ptr and, for each of the 61 levels,
`NIVEAU.dbg/.lvl/.ptr` and `transit.dbg/.lvl/.ptr`, i.e. 115 .dbg). The demo does contain all the levels.

Tools: `tools/hd/dbg.py` (reading the .dbg) and `tools/hd/noms.py` (HD names carried over to the Mac offsets).
Output: `build/hd/` (16 MB).

## In brief

- **The .dbg contains no object name.** Its only strings are the 242 type names `eST_*`. It is a
  **typed map of the allocations** of the HD .lvl: for each block, its offset in the zone, its type and its number
  of elements. There are 443,975 entries for the fix and 15 million for all the files together.
- **The clear-text names are in the HD .lvl.** This is "debug" data: the same structures as
  on Mac, plus name buffers in five types (states, behaviors, animations, sectors, cinematics).
  This is what you see in a hex editor. The .dbg is used to find these instances.
- **The HD ↔ Mac correspondence is established** for the AI models, behaviors, families, states,
  animations, sectors and cinematics. It relies on the order of the instances and on their signature,
  and it is verified (see below). Over all the zones:

  | Type | Named on the Mac side | Remarks |
  |---|---|---|
  | AI models | 1,705 / 1,729 | 1,422 have identical trees |
  | Behaviors (.rul rules and .rfx reflexes) | 10,719 | 10,053 have identical trees |
  | Families | 824 / 825 | |
  | States | 13,507 | all with identical signature |
  | Animations (.a3d path) | 8,002 | |
  | Sectors | 804 / 804 | 787 have an equal or close bounding box |
  | Cinematics | 91 / 91 | full name; the Mac truncates it to 31 characters |

- **Nothing is named** for the design variables (dsgvar), the macros, the waypoints and the
  graphs, nor for the sounds. The names of persos, models and families (`tdstObjectTypeElement.szName`) and
  those of textures are already in the Mac data.

## 1. Format of the .dbg

The .dbg is **little-endian**, whereas the HD .lvl and .ptr are **big-endian** (PowerPC Cell, 32-bit
pointers, like the Mac).

| Offset | Content |
|---|---|
| 0x00 | u32 `nb_types` = 242 |
| 0x04 | u32 `off_types` = 0x18 |
| 0x08 | u32 `off_index` = 0xb70 (= 0x18 + 12 × 242) |
| 0x0c | u32 `off_donnees` = 0x1300 (= 0xb70 + 8 × 242) |
| 0x10 | u32 `off_chaines`: start of the table of type names |
| 0x14 | u32 `fin_chaines` |
| `off_types` | `nb_types` × { u32 size, u32 alignment, u32 offset of the name in the string table } |
| `off_index` | `nb_types` × { u32 start (in bytes, relative to `off_donnees`), u32 number of entries } |
| `off_donnees` | 8-byte entries { u32 offset in the zone, u32 number of elements } |
| `off_chaines` | names `eST_Level`, `eST_Animations`, `eST_SuperObject`… separated by 0, then 4 bytes (checksum?) |

Remarks:
- **The offsets are relative to the zone**, that is, to the .lvl without its first word, as for MNC and walk.py.
- The sum of the entries occupies exactly `off_chaines − off_donnees`, which is verified on the 115 files.
- The header is identical in all the files. It is recognized by `f2000000 18000000 700b0000 00130000`. The
  bytes "8E6", "SV6" at the start of fix.dbg are the two string offsets (0x364538 and 0x365653), not
  markers.
- The last name (`eST_Menu2DDataEnt…`) has no final 0. The bytes that follow it vary from one file to
  another.
- The number of elements is sometimes 0 (`eST_Couple`, `eST_Edge`, `eST_DeformationLink`). A few entries have
  offset 0: these are blocks of the level header (the string "Rayman3.bmp" is found there).
- **Granularity**: one entry per allocation. An array of N elements gives a single entry × N. By contrast,
  the AI nodes (`eST_NodeInterpret`) give one entry per node.
- `eST_*` is the enumeration of the engine's structure types, the one used for memory checking and binary
  writing. It does not exist in `src/`.

Type sizes compared with the C structures (`dbg.py --tailles`, i386 32-bit layouts from
`build/loader_layouts.json`):
- 87 types have a corresponding C structure name and the same size. Examples:
  - `HIE_tdstSuperObject` 128, `tdstEngineObject` 44, `tdst3dData` 436, `GLI_tdstMaterial_` 392;
  - `CINE_tdstCineActor_` 400, `tdstFamilyList` 80, `AI_tdstAIModel` 20, `tdstDsgVar` 16, `tdstMacro` 8;
  - `WP_tdstWayPoint` 20, `GLI_tdstLight` 272, `DNM_tdstMecBaseIdCard` 60…
- 145 types have no C structure of the same name (anchors, basic arrays, dynamic blocks…). The sizes in the
  .dbg then serve as a reference for the Mac data, except for the types modified in HD (see section 2).
  Example: `eST_IPTInput` is **6,876**, i.e. the size read in the file, whereas the C header gives 5,848
  (difference already reported in `docs/en/portage_natif.md`).
- The other types have a different size:
  - some because the HD version adds a name to them (section 2);
  - `eST_Texture` 336 versus 204 (`GLI_tdstTexture_`), for a cause not studied;
  - `eST_ZdxList` 16 versus `tdstZdxList` 12, and `eST_Edge` 28 versus `GLI_tdstEdge_` 4: probably different
    types under a similar name;
  - `eST_TxtFont` 4,836 in HD versus 4,786 on Mac.

## 2. The HD .lvl and the Mac .lvl

It is the same engine and the same binarization chain. The HD .lvl are also big-endian zones relocated
by a .ptr in the same format (u32 N, N × {u32 target zone, u32 offset}, then the externals). The HD .lvl is
larger (intro_10: 7.66 MB versus 6.84 MB) for three reasons:

1. **Debug name buffers**:

   | HD type (size) | Mac (size) | HD name | Example |
   |---|---|---|---|
   | `eST_State` (132) | `tdstState` (52) | `char[80]` at +0; Mac fields at +80 | `Mano - Wait`, `Murfy - NIN_St_Mur_Fly_c1` |
   | `eST_Comport` (268) | `tdstComport` (12) | `char[256]` at +0; Mac fields at +256 | `rayman\YLT_RaymanModel\YLT_RaymanModel.rul^CreateIntelligence^CreateComport:YAM_C_Init` |
   | `eST_Anim3d` (96) | `tdstAnim3d` (16) | `char[80]` at +0 | `Gamedata\World\Graphics\Anims\CagouSnipe\Cs_jump_f.a3d` |
   | `eST_Sector` (416) | `SECT_tdstSector` (164) | `char[255]` at +133, in place of `aAlign85[3]` | `Gamedata\World\Levels\Intro_10\Intro_10.sct^Sector:sct_cascade` |
   | `eST_Cine` (288) | `CINE_tdstCine_` (64) | `char[256]` at +32 (Mac: `szName[32]`) | `cine_intro15_03c` |

   The HD pointers designate the start of the structure, name included. Example: `hFirstState` points to the name, and
   `hNextBrother` is at +80.
2. **AI scripts touched up** in about 17% of the models. The node trees differ, for example 8,660
   nodes versus 8,619 for Rayman's rules, and `YAM_GenGratificator` has 8 rules in HD versus 9 on Mac.
3. **Different allocation order and geometry.** The offsets cannot be deduced by simple translation: on
   intro_10, only 781 blocks of more than 48 bytes are found identical on Mac, with scattered
   offsets. By contrast, the animations are identical down to the count. For example, intro_10 has
   18,253 `tdxVector3`, 33,013 quaternions, 2,486 `Hierarchy`, 7,575 `OnlyFrame`, 786 `NTTO` and 180 `A3dGeneral`,
   like the Mac arrays recorded by walk.py.

To note for the Mac: **`CINE_tdstCineActor_.aUnknown00c[256]` is the name of the actor**, for example
`Murfy\IN15_01_01_Murf`. It is also present in the Mac data.

## 3. HD → Mac correspondence (`tools/hd/noms.py`)

On the HD side, the instances come from the .dbg (`eST_AIModel`, `eST_Family`, `eST_Sector`, `eST_Cine`). On the Mac
side, they are the typed targets of the zone's relocated pointers, according to `build/loader_claims_<zone>.json` (walk.py).

- **Observation**: in both versions, the models, families, sectors and cinematics appear **in the same
  offset order**.
- **AI models**: the two sequences are aligned (difflib) on the key (number of rules, number of reflexes).
  The complete signature is then checked: for the scheduler and each rule of each behavior, the sequence
  (depth, type) of the nodes. The behaviors are paired by index in `d_stComport` (rules through
  `p_stScriptAIIntell`, reflexes through `p_stScriptAIReflex`). The name of the model comes from the path of the .rul.
- **Families**: alignment on the number of states, check on the sequence (number of transitions, number of frames
  and channels of the animation) of each state. The states are paired in list order. The animation of a
  state is named only if its frames and channels agree.
- **Sectors**: paired in order when the counts are equal (which is the case everywhere), with a flag
  `boite_proche` (`stMinPoint`/`stMaxPoint` within 1%).
- **Cinematics**: paired by the first 31 characters of the name, then check of the number of actors.

**Evidence for the correspondence**:
- the instance counts are equal over the 115 zones;
- 1,422 models and 10,053 behaviors have strictly identical trees;
- the 13,507 paired states all have an identical signature;
- the 10,110 behaviors of the rule list all come from a `.rul`, and the 609 reflexes all from a `.rfx`;
- the sector names, sorted alphabetically, fall in the order of the Mac offsets;
- the numbers of actors in the cinematics agree.

**Limits**:
- 24 models are not paired, in 11 zones: swamp_60 (13), wood_10 (2), and just one each for fix, fact_22,
  intro_17, knaar_45, knaar_60, lept_15, mount_4x, swamp_51 and tower_40. Their number of rules differs between the
  two versions.
- For paired models whose tree differs, the **name is reliable** (same position, same model), but the HD
  code is not the Mac's. The `arbre_identique` flag signals this.
- One family is not paired (swamp_60).

## 4. Output

- `build/hd/noms_<zone>.json` (for example `noms_intro_10_intro_10.json`, `noms_fix.json`): keys = **Mac**
  offsets in the zone (hexadecimal), in the same frame of reference as walk.py, translate.py and the C loader.
  - `modeles`: { nom, hd, regles, reflexes, arbres_identiques };
  - `comportements`: { nom, modele, liste (regles|reflexes), indice, genre (rul|rfx), arbre_identique };
  - `familles`, `etats` { nom, famille, indice, identique }, `animations` (offset of `tdstAnim3d` → path of the
    .a3d), `secteurs` { nom, complet, boite_proche }, `cines`;
  - `stats`.
- `build/hd/noms_resume.json`: statistics per zone.
- `build/hd/dbg_resume.json`: for each .dbg, {type: [entries, elements]}, plus `_types` (size,
  alignment).

Commands:

```
python3 tools/hd/dbg.py "<HD>/intro_10/intro_10.dbg"            # summary by type
python3 tools/hd/dbg.py "<HD>/intro_10/intro_10.dbg" --liste    # sorted entries: offset, type, elements, bytes
python3 tools/hd/dbg.py "<HD>/fix.dbg" --json /chemin/fix.json  # full map (≈ 10 MB for the fix)
python3 tools/hd/dbg.py --tailles                               # eST_* sizes and C structures
python3 tools/hd/noms.py intro_10/intro_10                      # one zone
python3 tools/hd/noms.py --tout                                 # all zones (≈ 1 min)
```

`noms.py` needs `build/loader_claims_<zone>.json`. walk.py must be rerun if the schema changes.

## 5. Examples useful for stabilization

- **Intro_10, Murfy** (model `NIN_m_MurfyIntro10`, Mac 0x4a2ad4): behaviors `NIN_C_MurfyInit` (0x4a2af8),
  `NIN_C_MurfyWaitForCineEnd`, `NIN_C_MurfyEnd`, `NIN_C_Murfy_WaitForDebug`.
- **The level's flight** is carried by another model, `NIN_m_GenFlyIntro_10` (Mac 0x482c30). Its behaviors
  are `NIN_C_FlyInit` (0x482c54), `NIN_C_FlyMvt`, `NIN_C_IsInCine`, `NIN_C_LaunchingRay` and `NIN_C_Vide`.
- **Macro 4733576 (0x483a88)** cited in `docs/en/portage_natif.md` is **macro no. 9 (of 12) of the model
  `NIN_m_GenFlyIntro_10`**. It is called from rule 0 of the behavior **`NIN_C_FlyInit`** (node
  0x482d3c). Macros have no name in the HD version: only its caller is named.
- **Intro_10 lums**: model `NIN_m_Lums_Int10` (`NIN_C_RedLums_Init`, `NIN_C_RedLums_Waiting`), family
  `lum`. Their dsgvar have **no** name in the HD version.
- **Intro_10 sectors**:
  - `sct_avant_tr` (0x640c), `sct_cascade`, `sct_cine` (0x130474), `sct_descente_01` to `sct_descente_03`;
  - `sct_mirror`, `sct_retour`, `sct_salle1`, `sct_spovegetal`;
  - `sctv_background`, `sctv_backg_desc02`, `sctv_clowd`, `sctv_sky`, `sctv_sky_02`, `sctv_star`;
  - `Univers`.
- **Intro_15, cinematics**:
  - `cine_intro15_01a` to `01d`, `02`, `03a` to `03d`;
  - actors `Murfy\IN15_01_01_Murf`, `Ray_Cine\IN15_02_Raym`, `CagouBaffe\IN15_03_02_Cbaf1`,
    `Dirigible\IN15_03_02_Diri`…;
  - models `NIN_m_RayCine_Intro15`, `NIN_m_MurfyIntro15` (19 rules and 1 reflex), `ODA_MultiCineTextLcher`.
- **Camera**: `StdCam` (fix) has 26 rules and 4 reflexes. Examples: `ODA_Mario`, `ODA_MarioHelico`,
  `ODA_RailBezier`, `ODA_ModeSnipe`, `ODA_InitForFPS`, `ODA_Debug_Libre`… Useful for knowing which mode the
  camera is in when a native behavior departs from the original.
- **States and animations**: 13,507 states of the form "Family - state" (for example
  `Murfy - NIN_St_Mur_Ray_Fly_c`), and the .a3d path of 8,002 animations. A perso whose current state is known in
  native can thus be named directly.

## 6. Use and scope for the port

- **Debugging**: loading `build/hd/noms_<zone>.json` into the native or bench traces makes it possible to display
  the name of the current behavior (`tdstIntelligence.p_stCurrentComport`), that of the state (`h_CurrentState`), of the
  sector and of the cinematic, instead of an offset. Since the keys are Mac offsets in the zone, the
  loader's translation table is all that is needed.
- **Typing and array lengths**: the .dbg is an oracle for the type and number of elements of each
  allocation, but of the HD zone.
  - For types of the same size, the totals agree with walk.py's schema. On intro_10:
    `ObjectsTableElement` gives 8 arrays for 1,788 elements, equal; `ActionTableEntry` 61/183, equal; the
    nodes 4,884 on both sides.
  - **Divergences to examine** on intro_10: `DsgVarInfo` 14 arrays for 122 elements versus 13 for 121 on
    Mac (an array not reached, or a model touched up); `UnsignedShort` 6,532 versus 6,523.
  - To use it per instance, the pairing would have to be extended to the children of the paired instances (same
    walk from a model, a family, a sector…). This is not done.
- **Partial views and unknown fields**:
  - the .dbg gives the real size of 242 types, including blocks without a C header (`eST_BaseDynamics` 332,
    `eST_AdvancedDynamics` 468, `eST_ComplexDynamics` 808, `eST_Report` 364, `eST_SaiListEntry` 24, aligned on 8…);
  - the `aUnknown00c` field of `CINE_tdstCineActor_` is in fact the name of the actor.
- **What the .dbg does not provide**: neither function symbols nor field names. No names either for the
  dsgvar, the macros, the waypoints or the sounds. The internal layout of the structures is given only
  by their size.
