# tools/loader — study of the native loader (2026-12-09)

*[Version française](README.md)*

Measurement scripts of the native loader study (`docs/en/portage_natif.md`). They read the rppc snapshots
(`$R3ENV/snap*`; for `$R3ENV`, see the environment section of `docs/en/decompilation.md`) and the .lvl/.ptr files of the
Mac game.

- `snapmem.py`: memory of a snapshot; `zones.py`: loaded zones; `relog.py`: relocation of a .lvl by its .ptr;
- `refs.py`, `refs_globals.py`: references to the zones (heap, globals); `fixdir.py`: directory read by cursor;
- `mesures.py`: shares in place / rebuilt / bulk;
- `layouts.py` (produces `layouts.json`, i386 layouts from clang) and `walk.py` (typed walk from the roots,
  options `--strict`, `--ovr`, `--diag`).
- PC data: `walk.py --pc ZONE` and `translate.py --pc ZONE` read `$R3ENV/pc/Gamedatabin` (case-insensitive names);
  the byte order is detected on each .lvl (walk.E / walk.BO), the layout variant (`VARIANTES` in walk.py: path of the
  level header, 1024 / 260) follows from it and is checked on the zone; outputs `build/loader_claims_pc_*.json`,
  `build/loader_translate_pc_*.json`.

Some input and output paths still point to the scratchpad of the study session: adapt them before use.

## Native C loader (wave 19)

- `gen_loader.py`: generates `port/loader/r3_loader_tables.h` and `r3_loader_tables_<target>.c` from the schema (walk.py,
  schema/) and the layouts (`loader_layouts.json`, `loader_layouts_<target>.json`); the Python functions of the schema
  are rewritten manually in `port/loader/r3_loader_rules.c` and recognized by fingerprint
  (`gen_loader_empreintes.json`; `--empreintes` after reviewing the C rule);
- `build_ldrtest.sh` builds `build/ldrtest` (test bench, AddressSanitizer; `ASAN=0` without) from `ldrtest.c`;
- `translate.py ZONE --dump FILE` writes the reference image in the format of `ldrtest -o`; `--sans-dsg` without
  rearranging the design variable buffers (and `R3L_SANS_DSG=1` for the C);
- `ldrcompare.py [--pc] [-j N] [levels…]` compares the two images byte by byte (all zones by default).

## Vita (ARMv7, 32-bit; 2026-12-13)

- `native_layouts.py --target=armv7a-none-eabi` (newlib headers from vitasdk) → `build/loader_layouts_armv7.json`;
  `gen_loader.py --cible=armv7` → `port/loader/r3_loader_tables_armv7.c` (4-byte pointers, `__arm__` guard);
- `translate.py --cible=armv7`: reference for 4 bytes per pointer (sizes of the design variables, `long`,
  simulated addresses `(z + 1) << 27`); default arm64, unchanged;
- `build_ldrtest_vita.sh` → `build/ldrtest_vita/ldrtest.vpk` (title R3LD00001; on the Vita, the invocations are
  read from `ux0:data/r3/ldrtest.txt` and the output goes to `ux0:data/r3/ldrtest.log`);
- `vita3k_ldrtest.sh [--pc] fix LEVEL…`: installs the package in Vita3K (`~/Applications/Vita3K.app`, emulated
  storage `~/Library/Application Support/Vita3K/rayman3-fs`, data linked by symbolic link in
  `ux0:data/r3/mac` and `pc`), runs it, then `ldrcompare.py --cible=armv7 --images=…` compares each image with the
  reference. The storage path is in the GLOBAL configuration of Vita3K (`pref-path`), set again at each launch.
