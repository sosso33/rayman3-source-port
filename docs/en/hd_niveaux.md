# Rayman 3 HD levels versus Mac: what they change in the game (measurements of 14 December 2026)

*[Version française](../hd_niveaux.md)*

Goal: decide whether the HD level set (`r3pack.py --jeu=hd`, `packs.md`) is worth its cost. Three measurements, on the
Xbox 360 (intact) and Mac 1.0.2 data.

## 1. AI (`tools/hd/ia_diff.py` → `build/hd/ia_diff.json`)

Behaviors paired by `tools/hd/noms.py` (models in order, HD names of the behaviors), then compared node
by node, values included (identifiers mapped back to the Mac numbering, constants; references compared by
kind).

| | Behaviors |
|---|---|
| paired | 10,871 |
| identical | 10,015 (92%) |
| identical once the achievement calls are removed | 64 |
| other differences | 792, of which 614 in 4 models |

**Achievements and trophies.** 12 Xbox achievements (`ArcadeInfo.xml`: identifiers 1–6, 8–12, 15), 12 PS3 trophies
(`TROPHY.TRP`, names and descriptions in English and French). Two HD procedures serve them:
- **877 (achievement number)**: 877(10) on picking up a superpower (`YAM_mPowerz`, 62 calls) = "Superpouvoirs
  en force" (superpowers in force); 877(12) in the director's photo menu = "Journaliste junior" (junior journalist); 877(9) in the
  Murfy cinematic of intro_15 = "La main sur le prix" (hand on the prize). The numbers are those of the Xbox achievements;
- **878 (counter, then two variables of the perso)**: 878(4) chameleons detected (`NIK_mChameleon`) = Matuvus
  ("Lutte contre les nuisibles", pest control); 878(5) Tribelle's gift ("Pouvoir des fleurs", flower power); 878(6) objects picked up
  (`NIK_mPickupItem`, 88 calls: jewels, teensies); 878(2) menu teleporters (arcade games, "La monnaie de
  sa pièce", a taste of one's own medicine).
- procedure 97 (1 call, raz_map) and function 451: specific to the HD version, role not established.

**The 792 other differences**, by nature:
- **achievement tracking** (the bulk): `NIK_mPickupItem` (225) and `NIK_mPickup` (215): custom bits 40/41 and
  counters added around the pickup; `NIK_mChameleon`, `NIK_mTribelle`; design variables added
  (indices shifted by 1 or 2 in the Rayman model, menumap, gunner);
- **console and interface**: gamepad buttons and conditions added (`GlobalActorModel`, `ZHT_BonusInterface`,
  Rayman's run), vibration (`PAD2`) removed from some scenes, positions of the health bar, settings of the
  `ODA_Look` camera (distances 34→37, 64→60), menus and teleporters, credits (`Mic_mCreditDisplayer`);
- **spawns**: `ODA_GenArrival` (78) and `ODA_mDarkLum` (96) rewritten (initialization, flight of the black lums);
- **isolated gameplay touch-ups**: cage delays (115→120, −15→−20), Rayman's grimace (19.5→8), end of Rayman's
  death (cinematic replaced), a few level constants (crush, ten_map).
No obvious bug fix was spotted; the HD version mostly makes changes for the achievements, the gamepad and
the console interface.

## 2. Collision (`tools/hd/collision_diff.py` → `build/hd/collision_diff.json`)

Collision objects paired by bounding sphere, then compared point by point. **Correction of an earlier
statement**: the collision is not "redone everywhere"; it is the octree (acceleration structure) that is
recomputed. The collision geometry is identical in most levels; it changes markedly in:

| Level | Faces Mac → HD | Nature |
|---|---|---|
| fact_22 | 3,745 → 13,662 | objects redone (up to 4,800 faces instead of 0–32) |
| snipe_00 | 19,363 → 36,318 | terrain subdivided: each object exactly × 3 |
| intro_15 | 6,126 → 10,017 | 3 objects added (740 to 1,690 faces) |
| intro_10 | 5,155 → 7,821 | objects added (1,940 and 760 faces), one large object touched up |
| menumap | 22,027 → 32,310 | 3 objects added (≈ 2,550 faces each) |
| mount_4x | 5,134 → 5,168 | 18 small quadrilaterals from 2 → 4 faces |
| mount_50, sentinel, sea_10, knaar_60… | a few touch-ups | |

## 3. Geometry on screen (captures, `build/hd_tous`)

Mac and HD captures paired by resemblance (starting points), then Rayman teleported (`R3_TELEPORT`) to the most
modified places of intro_10, intro_15 and snipe_00: **almost identical images**. The HD additions are
finer meshes or extra collision objects, without a clear visible change at the places tried.

## Summary

The HD level set brings little to the player of the port:
- most of the AI touch-ups serve the achievements and the console gamepad, which would require code of our own;
- collision and geometry change clearly in only 5 levels (small touch-ups elsewhere, §2), without a clear visible difference at the places tried;
- unreadable texts, missing shadows and lost regression tests remain to be paid for.

Recommendation: keep `--jeu=hd` as an experimental option, without investing in it for now. The HD achievements can
on the other hand inspire **achievements of the port on the Mac levels**: the triggers are known (superpowers,
Matuvus, Tribelles, jewels, teensies, photo, arcade, Rayman's hands, true ending, disco trip).
