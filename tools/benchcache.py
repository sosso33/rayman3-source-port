#!/usr/bin/env python3
"""
benchcache.py — cache des résultats du banc différentiel (difftest2.py) : une fonction n'est rejouée que si
quelque chose dont dépend son résultat a changé.

Empreinte d'une fonction recompilée (fingerprints) : son assembleur tel que le banc l'assemble (après icall_asm),
normalisé (commentaires retirés, étiquettes internes renumérotées, données locales — constantes flottantes,
chaînes, tables — remplacées par l'empreinte de leur contenu), plus, de proche en proche, celui de toutes les
fonctions recompilées qu'elle appelle directement. Les appels par pointeur vont toujours vers l'original (icall.py :
`__tv_NOM` désigne le vecteur du jeu), ils n'ajoutent pas de dépendance recompilée. Les symboles extérieurs (globales
du registre, fonctions d'origine) entrent par leur nom et leur adresse.
La clé de cache ajoute : version du banc (contenu de ses outils), nombre de cas, graine, signature, registre de
retour comparé, zones de globales tirées.

Stockage : build/bench_cache/*.jsonl, un fichier par processus (ajout ligne à ligne : rien de perdu si le
processus est tué ; pas de verrou entre processus parallèles). compact() les fusionne (suite.py, en fin de passage).

EN: benchcache.py — cache of the differential test bench results (difftest2.py): a function is only replayed
if something its result depends on has changed.

Fingerprint of a rewritten function (fingerprints): its assembly as the test bench assembles it (after
icall_asm), normalized (comments removed, internal labels renumbered, local data — floating constants,
strings, tables — replaced by the fingerprint of their contents), plus, transitively, that of all the
rewritten functions it calls directly. Calls through pointers always go to the original (icall.py:
`__tv_NAME` designates the game's vector), they add no rewritten dependency. External symbols (registry
globals, original functions) enter by their name and their address.
The cache key adds: test bench version (contents of its tools), number of cases, seed, signature,
compared return register, global areas drawn.

Storage: build/bench_cache/*.jsonl, one file per process (appended line by line: nothing lost if the
process is killed; no lock between parallel processes). compact() merges them (suite.py, at the end of a
run).
"""
import glob
import hashlib
import json
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
CACHE_DIR = os.path.join(ROOT, "build/bench_cache")
TOOL_FILES = ["difftest.py", "difftest2.py", "pefemu.py", "platform_handlers.py", "icall.py", "imports.py",
              "ppcdis.py", "pefreloc.py", "benchcache.py"]

_TOKEN = re.compile(r"[A-Za-z_.$][\w.$]*")
_LABEL = re.compile(r"^([A-Za-z_.$][\w.$]*):")


def bench_version():
    h = hashlib.sha1()
    for f in TOOL_FILES:
        p = os.path.join(HERE, f)
        if os.path.exists(p):
            h.update(f.encode() + b"\0" + open(p, "rb").read())
    return h.hexdigest()


def _clean(line):
    if '"' not in line:
        line = re.sub(r"\s#.*$", "", line)
    line = line.strip()
    return "" if not line or line.startswith("# %bb") else line


def _parse(path):
    """-> (fonctions {nom: [lignes]}, données {étiquette: [lignes]}, noms globaux définis)
    EN: -> (functions {name: [lines]}, data {label: [lines]}, defined global names)"""
    funcs, data, globl = {}, {}, set()
    cur_f, cur_d = None, None
    fnames = set(re.findall(r"^\s*\.type\s+([\w.$]+),@function", open(path).read(), re.M))
    for raw in open(path):
        line = _clean(raw)
        m = _LABEL.match(raw)
        if cur_f is not None:
            funcs[cur_f].append(line)
            if m and m.group(1).startswith(".Lfunc_end"):
                cur_f = None
            continue
        if m and m.group(1) in fnames:
            cur_f, cur_d = m.group(1), None
            funcs[cur_f] = []
            continue
        if m:
            cur_d = m.group(1)
            data[cur_d] = []
            rest = raw[m.end():]
            if _clean(rest):
                data[cur_d].append(_clean(rest))
            continue
        if re.match(r"^\s*\.(section|text|globl|type|size|file|ident|addrsig)\b", raw):
            if line.startswith(".globl"):
                globl.add(line.split()[1])
            if not line.startswith(".size"):
                cur_d = None
            continue
        if cur_d is not None and line:
            data[cur_d].append(line)
    return funcs, data, globl


class Fingerprints:
    def __init__(self, asm_paths, externals):
        """externals(nom) -> représentation stable de l'adresse d'un symbole extérieur (ou None).
        EN: externals(name) -> stable representation of the address of an external symbol (or None)."""
        self.files = {}
        self.global_def = {}
        for p in asm_paths:
            funcs, data, globl = _parse(p)
            self.files[p] = (funcs, data)
            for f in funcs:
                if f in globl:
                    self.global_def[f] = p
        self.externals = externals
        self._body = {}
        self._data = {}

    def _data_hash(self, path, label, depth=0):
        k = (path, label)
        if k not in self._data:
            data = self.files[path][1]
            txt = []
            for line in data.get(label, ()):
                txt.append(_TOKEN.sub(lambda m: self._data_ref(path, m.group(0), depth), line))
            self._data[k] = hashlib.sha1("\n".join(txt).encode()).hexdigest()[:16]
        return self._data[k]

    def _data_ref(self, path, tok, depth):
        if tok in self.files[path][1] and depth < 4:
            return "D:" + self._data_hash(path, tok, depth + 1)
        if tok.startswith(".LBB"):
            return ".LBB"            # table de sauts : cibles internes à la fonction (contenu déjà dans le corps) | EN: jump table: targets internal to the function (contents already in the body)
        return tok

    def _resolve(self, path, name):
        """Fichier qui définit la fonction recompilée `name` vue depuis `path`, ou None (extérieure).
        EN: File that defines the rewritten function `name` as seen from `path`, or None (external)."""
        if name in self.files[path][0]:
            return path
        return self.global_def.get(name)

    def body(self, path, name):
        """(texte normalisé, dépendances recompilées [(fichier, nom)], symboles extérieurs)
        EN: (normalized text, rewritten dependencies [(file, name)], external symbols)"""
        k = (path, name)
        if k in self._body:
            return self._body[k]
        funcs, data = self.files[path]
        local = {}
        deps, ext = set(), set()
        out = []
        for line in funcs[name]:
            m = _LABEL.match(line)
            if m and m.group(1).startswith(".L"):
                local.setdefault(m.group(1), f".L{len(local)}")

        def sub(mo):
            t = mo.group(0)
            if t in local:
                return local[t]
            if t in data:
                return "D:" + self._data_hash(path, t)
            if t == name:
                return "SELF"
            r = self._resolve(path, t)
            if r is not None:
                deps.add((r, t))
                return t
            e = self.externals(t)
            if e is not None:
                ext.add((t, e))
            return t
        for line in funcs[name]:
            if line:
                out.append(_TOKEN.sub(sub, line))
        res = ("\n".join(out), sorted(deps), sorted(ext))
        self._body[k] = res
        return res

    def closure(self, path, name):
        """Empreinte de la fonction et de toutes les fonctions recompilées qu'elle appelle ; None si la fonction est
        absente de la construction PowerPC (ex. écrite seulement pour le natif, sous #ifdef R3_NATIVE).

        EN: Fingerprint of the function and of all the rewritten functions it calls; None if the function is absent
        from the PowerPC build (e.g. written only for native, under #ifdef R3_NATIVE)."""
        if path not in self.files or name not in self.files[path][0]:
            return None
        seen, todo = set(), [(path, name)]
        while todo:
            k = todo.pop()
            if k in seen:
                continue
            seen.add(k)
            todo.extend(self.body(*k)[1])
        h = hashlib.sha1()
        for p, n in sorted(seen):
            txt, _deps, ext = self.body(p, n)
            h.update(f"{os.path.basename(p)}:{n}\n{txt}\n{ext}\n".encode())
        return h.hexdigest()


def key(*parts):
    return hashlib.sha1(json.dumps(parts, sort_keys=True, default=str).encode()).hexdigest()


class Cache:
    def __init__(self, enabled=True):
        self.enabled = enabled
        self.entries = {}
        self.out = None
        if not enabled:
            return
        os.makedirs(CACHE_DIR, exist_ok=True)
        for f in glob.glob(os.path.join(CACHE_DIR, "*.jsonl")):
            try:
                for line in open(f):
                    try:
                        e = json.loads(line)
                        self.entries[e["key"]] = e
                    except (ValueError, KeyError):
                        pass        # ligne tronquée (processus tué pendant l'écriture) | EN: truncated line (process killed during the write)
            except OSError:
                pass

    def get(self, k):
        return self.entries.get(k) if self.enabled else None

    def put(self, k, result, line):
        if not self.enabled:
            return
        if self.out is None:
            self.out = open(os.path.join(CACHE_DIR, f"run-{os.getpid()}-{os.urandom(4).hex()}.jsonl"), "a")
        e = dict(key=k, result=result, line=line)
        self.entries[k] = e
        self.out.write(json.dumps(e, ensure_ascii=False) + "\n")
        self.out.flush()


def compact():
    """Fusionne les fichiers du cache en un seul (à appeler quand aucun banc ne tourne).
    EN: Merges the cache files into one (to be called when no test bench is running)."""
    files = glob.glob(os.path.join(CACHE_DIR, "*.jsonl"))
    if len(files) <= 1:
        return
    entries = {}
    for f in files:
        for line in open(f):
            try:
                e = json.loads(line)
                entries[e["key"]] = e
            except (ValueError, KeyError):
                pass
    tmp = os.path.join(CACHE_DIR, "cache.jsonl.tmp")
    with open(tmp, "w") as out:
        for e in entries.values():
            out.write(json.dumps(e, ensure_ascii=False) + "\n")
    for f in files:
        os.remove(f)
    os.rename(tmp, os.path.join(CACHE_DIR, "cache.jsonl"))
