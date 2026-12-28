#!/usr/bin/env python3
"""
host_build.py -- build and test KCMk1_Expansion on the host, without a Teensy toolchain.

The sketch is one main tab (KCMk1_Expansion.ino: setup() and loop()) plus .cpp / .h
pairs, compiled one by one with g++ against the stand-ins in tools/host/ (the Teensy
core with I2C target mode, pin interrupts, WS2812Serial), which simulate time, pins,
Serial and the buses.

  python3 tools/host_build.py           # compile every file
  python3 tools/host_build.py --test    # build and run the selftest (tools/tests/)
  python3 tools/host_build.py --all     # both, plus the config check against the master and
                                        # the checklists against the manual (gen_checklists.py)
  python3 tools/host_build.py --test --shots DIR   # and write each page the selftest draws as a PNG

The config check compares the EXT address, sync byte and status length, and the frame
sync bytes and lengths, with KCMk1_Master's config.h and infodisp_link.cpp, so the two
ends of EXT cannot drift apart.

Exit status 0 when everything passes.
"""

import argparse
import glob
import os
import re
import shutil
import subprocess
import struct
import sys
import tempfile
import zlib

HERE   = os.path.dirname(os.path.abspath(__file__))
SKETCH = os.path.dirname(HERE)
HOST   = os.path.join(HERE, "host")
TESTS  = os.path.join(HERE, "tests")
MASTER = os.path.join(os.path.dirname(SKETCH), "KCMk1_Master")
DISPLAYS = os.path.join(os.path.dirname(SKETCH), "Displays")
LIBS   = os.path.join(DISPLAYS, "libraries")
KDC    = os.path.join(LIBS, "KerbalDisplayCommon", "src")
FB     = os.path.join(DISPLAYS, "tools", "host_stubs_fb")
COMMON = os.path.join(os.path.dirname(SKETCH), "Common")

FLAGS = ["-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter",
         "-Wno-format-truncation", "-DKCM_HOST=1"]


def prepare(out_dir):
    """The displays' library on the host, as the displays' render_screen.py builds it:
    a copy of KerbalDisplayCommon.h with its absolute Windows include of body_params.h
    made a plain one, the library .cpp beside it, and the displays' framebuffer stand-in
    for the LT7683 (RA8876_t41_p keeps a 1024 x 600 RGB565 framebuffer and writes PPM)
    and the file-backed SD. Returns the include path and the library sources."""
    hdr = open(os.path.join(KDC, "KerbalDisplayCommon.h"), encoding="utf-8", errors="replace").read()
    hdr = re.sub(r'#include\s+"[A-Za-z]:\\[^"]*body_params\.h"', '#include <body_params.h>', hdr)
    open(os.path.join(out_dir, "KerbalDisplayCommon.h"), "w").write(hdr)
    shutil.copy(os.path.join(KDC, "KerbalDisplayCommon.cpp"), out_dir)
    for f in ("RA8876_t41_p.h", "SD.h"):
        shutil.copy(os.path.join(FB, f), out_dir)
    inc = [out_dir, HOST, SKETCH, KDC, os.path.join(KDC, "fonts_ili"),
           os.path.join(LIBS, "KCM_Display", "src"), os.path.join(LIBS, "KCMk1_SystemConfig", "src"), COMMON]
    return inc, [os.path.join(out_dir, "KerbalDisplayCommon.cpp")]


def sketch_sources():
    return sorted(glob.glob(os.path.join(SKETCH, "*.cpp"))) + [os.path.join(SKETCH, "KCMk1_Expansion.ino")]


def compile_one(src, out_dir, syntax_only, inc, library=False):
    ino = src.endswith(".ino")
    # a library is not ours to fix: built as the IDE would, without -Werror
    flags = ["-std=gnu++17", "-w", "-DKCM_HOST=1"] if library else FLAGS
    # the displays' library and stand-ins are system headers: their warnings are not ours
    cmd = ["g++"] + flags + [("-I" if d in (HOST, SKETCH) else "-isystem") + d for d in inc] + \
        (["-include", "Arduino.h", "-x", "c++"] if ino else []) + [src]
    obj = None
    if syntax_only:
        cmd += ["-fsyntax-only"]
    else:
        obj = os.path.join(out_dir, os.path.basename(src) + ".o")
        cmd += ["-c", "-o", obj]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0 or r.stderr:
        sys.stdout.write(r.stderr)
    return r.returncode == 0, obj


def build():
    print("== KCMk1_Expansion: compile")
    tmp = tempfile.mkdtemp(prefix="kcm_exp_")
    try:
        inc, libs = prepare(tmp)
        ok = all([compile_one(s, None, True, inc)[0] for s in sketch_sources()] +
                 [compile_one(s, None, True, inc, True)[0] for s in libs])
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("== compile: %s" % ("OK" if ok else "FAILED"))
    return ok


def png_from_ppm(ppm_path, png_path):
    """Binary PPM (P6) to an 8-bit RGB PNG, standard library only (as the displays' render_screen.py)."""
    d = open(ppm_path, "rb").read()
    m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", d)
    w, h = int(m.group(1)), int(m.group(2))
    raw = d[m.end():]
    rows = b"".join(b"\x00" + raw[y * w * 3:(y + 1) * w * 3] for y in range(h))

    def chunk(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)

    with open(png_path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(rows, 9)))
        f.write(chunk(b"IEND", b""))


def selftest(shots=None):
    print("== KCMk1_Expansion: selftest")
    out = tempfile.mkdtemp(prefix="kcm_exp_")
    try:
        inc, libs = prepare(out)
        objs = []
        for s in sketch_sources() + [os.path.join(HOST, "host_globals.cpp")] + sorted(glob.glob(os.path.join(TESTS, "*.cpp"))) + libs:
            good, obj = compile_one(s, out, False, inc, s in libs)
            if not good:
                print("== selftest: BUILD FAILED")
                return False
            objs.append(obj)
        exe = os.path.join(out, "selftest")
        r = subprocess.run(["g++", "-o", exe] + objs, capture_output=True, text=True)
        if r.returncode != 0:
            sys.stdout.write(r.stderr)
            print("== selftest: LINK FAILED")
            return False
        if shots:
            os.makedirs(shots, exist_ok=True)
        env = dict(os.environ, KCM_SD_ROOT=os.path.join(DISPLAYS, "assets"), KCM_SHOTS=os.path.abspath(shots) if shots else "")
        ok = subprocess.run([exe], env=env).returncode == 0
        if shots:
            for ppm in sorted(glob.glob(os.path.join(shots, "*.ppm"))):
                png_from_ppm(ppm, ppm[:-4] + ".png")
                os.remove(ppm)
            print("== pictures in %s" % shots)
        return ok
    finally:
        shutil.rmtree(out, ignore_errors=True)


def num(pattern, text):
    m = re.search(pattern, text)
    return int(m.group(1), 0) if m else None


def config_check():
    mine = open(os.path.join(SKETCH, "config.h")).read() + open(os.path.join(SKETCH, "checklist.h")).read()
    mcfg = open(os.path.join(MASTER, "config.h")).read()
    midl = open(os.path.join(MASTER, "infodisp_link.h")).read() + open(os.path.join(MASTER, "infodisp_link.cpp")).read()
    ok = True
    pairs = [
        ("ADDR_EXPANSION", mcfg, r"\bADDR_EXPANSION\s*=\s*(0x[0-9A-Fa-f]+|\d+)"),
        ("SYNC_EXPANSION", mcfg, r"\bSYNC_EXPANSION\s*=\s*(0x[0-9A-Fa-f]+|\d+)"),
        ("EXP_STATUS_LEN", mcfg, r"\bEXP_STATUS_LEN\s*=\s*(\d+)"),
        ("SYNC_BACKLIGHT", mcfg, r"\bSYNC_BACKLIGHT\s*=\s*(0x[0-9A-Fa-f]+)"),
        ("BACKLIGHT_LEN", mcfg, r"\bBACKLIGHT_LEN\s*=\s*(\d+)"),
        ("SYNC_ASCENT", midl, r"IDL_SYNC_ASCENT\s*=\s*(0x[0-9A-Fa-f]+)"),
        ("SYNC_AIRCRAFT", midl, r"IDL_SYNC_AIRCRAFT\s*=\s*(0x[0-9A-Fa-f]+)"),
        ("SYNC_ROVER", midl, r"IDL_SYNC_ROVER\s*=\s*(0x[0-9A-Fa-f]+)"),
        ("SYNC_ORBITAL", midl, r"IDL_SYNC_ORBITAL\s*=\s*(0x[0-9A-Fa-f]+)"),
        ("SYNC_LANDING", midl, r"IDL_SYNC_LANDING\s*=\s*(0x[0-9A-Fa-f]+)"),
        ("SYNC_SUMMARY", midl, r"IDL_SYNC_SUMMARY\s*=\s*(0x[0-9A-Fa-f]+)"),
        ("LEN_ASCENT", midl, r"IDL_LEN_ASCENT\s*=\s*(\d+)"),
        ("LEN_AIRCRAFT", midl, r"IDL_LEN_AIRCRAFT\s*=\s*(\d+)"),
        ("LEN_ROVER", midl, r"IDL_LEN_ROVER\s*=\s*(\d+)"),
        ("LEN_ORBITAL", midl, r"IDL_LEN_ORBITAL\s*=\s*(\d+)"),
        ("LEN_LANDING", midl, r"IDL_LEN_LANDING\s*=\s*(\d+)"),
        ("LEN_SUMMARY", midl, r"IDL_LEN_SUMMARY\s*=\s*(\d+)"),
        ("SYNC_PANEL_STATE", mcfg, r"\bSYNC_PANEL_STATE\s*=\s*(0x[0-9A-Fa-f]+)"),
        ("LEN_PANEL_STATE", mcfg, r"\bPANEL_STATE_LEN\s*=\s*(\d+)"),
        ("SYNC_VERSIONS", mcfg, r"\bSYNC_VERSIONS\s*=\s*(0x[0-9A-Fa-f]+)"),
        ("LEN_VERSIONS", mcfg, r"\bVERSIONS_LEN\s*=\s*(\d+)"),
    ]
    for name, text, pat in pairs:
        a = num(r"\b%s\s*=\s*(0x[0-9A-Fa-f]+|\d+)" % name, mine)
        b = num(pat, text)
        if a is None or b is None or a != b:
            print("  config mismatch: %s = %s here, %s on the master" % (name, a, b))
            ok = False
    print("== config check (vs KCMk1_Master): %s" % ("OK" if ok else "FAILED"))
    return ok


def checklist_check():
    """checklists_data.h against the manual's chapter 9 (tools/gen_checklists.py --check)."""
    r = subprocess.run([sys.executable, os.path.join(HERE, "gen_checklists.py"), "--check"])
    print("== checklists vs the manual: %s" % ("OK" if r.returncode == 0 else "FAILED"))
    return r.returncode == 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--test", action="store_true", help="build and run the selftest")
    ap.add_argument("--all", action="store_true", help="compile, config check, selftest")
    ap.add_argument("--shots", metavar="DIR", help="with --test or --all: write the pages the selftest draws as PNGs")
    a = ap.parse_args()
    if a.all:
        ok = build()
        ok = config_check() and ok
        ok = checklist_check() and ok
        ok = selftest(a.shots) and ok
    elif a.test:
        ok = selftest(a.shots)
    else:
        ok = build()
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
