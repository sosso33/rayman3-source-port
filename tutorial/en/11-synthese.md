# Lesson 11 — Synthesis exercise

*[Version française](../11-synthese.md)*

## Goal

Answer, without a guide, a question about the game with everything the course has shown: **what does the game's AI do when
you leave the title screen?** From the key pressed (lesson 8) to the procedures called (lesson 5), named in the table,
read in their source (lesson 2), with the proof that the instrument does not touch the bench's code (lessons 2 and 5), and
a verified rollback (lesson 10).

The lesson gives the approach and the results obtained while writing it. Do it first without looking at the "Verify"
part.

## Read

* Your own notes from lessons 5 and 8; `$T/procnames.py` and `$T/l05.log` (the listing of 40 s of title screen without
  input), if you kept them.
* `src/ai_fn1/procedures2.c` and `src/ai_fn1/procedures4.c`: only the address comment of the functions that your listing
  will bring up.

## Run

The plan, in five steps:

1. **A control.** The `[proc]` listing of lesson 5: the title screen, 40 s, no key (`$T/l05.log`). If you no longer have
   it, redo it.
2. **The instrument.** Put the trace of lesson 5 back into `fn_p_stEvalProcedure` (under `#ifdef R3_NATIVE`, with the
   declaration of `printf`), and prove with `asmdiff` that it changes nothing for the bench:

   ```
   python3 -c "
   import sys; sys.path.insert(0, 'tools/native'); import asmdiff
   asmdiff.OUT = '$T/asmsnap'; asmdiff.snap('l11'); sys.exit(asmdiff.diff('avant', 'l11'))"
   ```

3. **The experiment.** Rebuild, and run the script of lesson 8 that opens the options (`$T/options.txt`: Escape at 15 s,
   Down, Return, `quit` at 40 s):

   ```
   tools/native/build.sh $T/build
   R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 50 $T/l11.log \
       R3_NO_VIDEO=1 R3_INPUT_SCRIPT=$T/options.txt
   ```

4. **The difference.** The procedures seen in the experiment and not in the control, and the reverse:

   ```
   comm -13 <(grep '^\[proc\]' $T/l05.log | sort) <(grep '^\[proc\]' $T/l11.log | sort) > $T/nouvelles.txt
   comm -23 <(grep '^\[proc\]' $T/l05.log | sort) <(grep '^\[proc\]' $T/l11.log | sort) > $T/absentes.txt
   python3 $T/procnames.py $T/nouvelles.txt
   python3 $T/procnames.py $T/absentes.txt
   ```

5. **The source.** For each new procedure, the address comment of its function, and the case that corresponds to its
   identifier.

## Change

The only change to the repository is the instrument of step 2: ten lines in `src/ai/ai.c`, native only. Everything else
(script, logs, lists) lives in `$T`.

## Verify

Step 2:

```
3695 fonctions, 0 fichier(s) en erreur
0 modifiée(s), 0 disparue(s), 0 nouvelle(s)
```

Step 3, the excerpt of the log around the Escape key:

```
[proc] 661
[proc] 174
[script] 15.01 s, frame 843: down 0x01
[proc] 718
[proc] 719
[proc] 871
[script] 15.10 s, frame 849: up 0x01
[script] 20.01 s, frame 1143: down 0xD0
[script] 20.11 s, frame 1149: up 0xD0
[script] 22.01 s, frame 1263: down 0x1C
[script] 22.11 s, frame 1269: up 0x1C
[script] 40.00 s, frame 2343: quit 0x00
```

(timestamps of the `[script]` lines removed). Three procedures appear **during** the press on Escape, no new one after
Down nor after Return: the options page reuses procedures already seen.

Step 4, the new ones:

```
718 fn_p_stSAV2SaveProcedure
719 fn_p_stSAV2SaveProcedure
871 fn_p_st2DMenuProcedure
```

and the absent ones (seen in the control, not in the experiment):

```
118 fn_p_stChangeActivationChannelProcedure
149 fn_p_stKillPersoAndClearVariableProcedure
200 fn_p_SetMechanicSpeedVector
398 fn_p_stTemporalChangeSighting
467 fn_p_stSetSPOCoordinates
494 fn_p_stSPORotate
504 fn_p_stSPORotate
505 fn_p_stSPORotate
514 fn_p_stSPORotateToIdentity
536 fn_p_stChangePersoHorizSighting
78 fn_p_stChangeActionProcedure
81 fn_p_stChangeActionProcedure
```

Step 5, the source:

* `fn_p_st2DMenuProcedure` (`src/ai_fn1/procedures2.c`): `/* 0x4d7e0 — menus 2D en jeu : principal (870),
  départ (871), photo (872), bonus (873, 874) */` (2D menus in game: main, start, photo, bonus). Identifier 871 opens the
  **start menu**: it is the main menu that lesson 8 captured;
* `fn_p_stSAV2SaveProcedure` (`src/ai_fn1/procedures4.c`, `0x4eee0`, identifiers 714 to 732): at the top of the file,
  `AI_C_eProcSAV2SetSingleValue` is 718 and `AI_C_eProcSAV2SetValueAtIndex` 719. The script writes **save fields** (a
  value, then a value in an array) at the moment it opens the menu.

What this says about the game: the title screen is not a separate screen, it is the level `menumap`, whose AI, on the
press of Escape, fills in the save state in memory and opens the 2D start menu. Nothing is written to disk:

```
ls -A $T/user
```

shows only `Preferences` (the settings of the first launch), no save. The absent procedures, for their part, are those of
the title screen's scenery (rotations of `SPO` objects, camera sightings, action changes of the characters) that did not
have time to start: the experiment left the title screen at 15 s, the control stayed there for 40 s. A difference between
listings is a cause only if the two launches differ by it alone; here they also differ by the time spent on the title
screen, and the absent ones are explained by that, not by the key.

To go further, your choice:

* run `R3_SOUND_TRACE=1` in the same experiment and name (lesson 7) the sounds requested when the menu opens;
* redo the experiment with a save in a **copied** user folder (never a reference save itself) and see whether the SAV2
  identifiers change when Continue becomes active.

## Undo

```
git checkout -- src/ai/ai.c
git status --short
tools/native/build.sh $T/build
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 20 $T/final.log R3_NO_VIDEO=1
grep -c '^\[proc\]' $T/final.log
```

```
0
```

Then, with the course finished, delete your working folder, which contains images, sounds and an executable taken from the
game:

```
rm -rf /tmp/r3tuto
```

`git status --short` must now show only what was there before you.
