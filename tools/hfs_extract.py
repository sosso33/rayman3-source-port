#!/usr/bin/env python3
"""
hfs_extract.py — copie récursive d'un dossier d'un volume HFS standard (hfsutils), avec les deux forks
et le type/créateur, vers un système de fichiers macOS.

  hfs_extract.py IMAGE ":Dossier" DESTINATION

EN: hfs_extract.py — recursive copy of a folder from a standard HFS volume (hfsutils), with both forks and the
type/creator, to a macOS file system.

  hfs_extract.py IMAGE ":Folder" DESTINATION
"""
import os
import struct
import subprocess
import sys
import tempfile


def run(*a):
    return subprocess.run(a, capture_output=True, check=True).stdout


def copy_file(hpath, dest, tmp):
    mb = os.path.join(tmp, "f.bin")
    run("hcopy", "-m", hpath, mb)
    b = open(mb, "rb").read()
    dl, rl = struct.unpack(">II", b[83:91])
    data = b[128:128 + dl]
    o = 128 + ((dl + 127) // 128) * 128
    rsrc = b[o:o + rl]
    with open(dest, "wb") as f:
        f.write(data)
    if rl:
        with open(dest + "/..namedfork/rsrc", "wb") as f:
            f.write(rsrc)
    finfo = b[65:73] + bytes(24)
    subprocess.run(["xattr", "-wx", "com.apple.FinderInfo", finfo.hex(), dest], check=True)
    os.unlink(mb)


def walk(hdir, dest, tmp):
    os.makedirs(dest, exist_ok=True)
    names = run("hls", "-1aF", hdir).decode("mac_roman").splitlines()
    for n in names:
        if not n or n in (".DS_Store",):
            continue
        if n.endswith(":"):
            walk(hdir.rstrip(":") + ":" + n, os.path.join(dest, n[:-1].replace("/", ":")), tmp)
        else:
            name = n.rstrip("*")
            copy_file(hdir.rstrip(":") + ":" + name, os.path.join(dest, name.replace("/", ":")), tmp)
            print(name)


if __name__ == "__main__":
    img, hdir, dest = sys.argv[1:4]
    run("hmount", img)
    try:
        with tempfile.TemporaryDirectory() as tmp:
            walk(hdir, dest, tmp)
    finally:
        subprocess.run(["humount"])
