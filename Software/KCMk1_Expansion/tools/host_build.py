#!/usr/bin/env python3
"""
host_build.py -- build and test KCMk1_Expansion on the host, without a Teensy toolchain.

The sketch is one main tab (KCMk1_Expansion.ino: setup() and loop()) plus .cpp / .h
pairs, compiled one by one with g++ against the stand-ins in tools/host/ (the Teensy
core with I2C target mode, pin interrupts, WS2812Serial), which simulate time, pins,
Serial and the buses.

  python3 tools/host_build.py           # compile every file
  python3 tools/host_build.py --test    # build and run the selftest (tools/tests/)
  python3 tools/host_build.py --all     # both, plus the config check against the master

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
import sys
import tempfile

HERE   = os.path.dirname(os.path.abspath(__file__))
SKETCH = os.path.dirname(HERE)
HOST   = os.path.join(HERE, "host")
TESTS  = os.path.join(HERE, "tests")
MASTER = os.path.join(os.path.dirname(SKETCH), "KCMk1_Master")

FLAGS = ["-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter",
         "-Wno-format-truncation", "-DKCM_HOST=1"]


def sketch_sources():
    return sorted(glob.glob(os.path.join(SKETCH, "*.cpp"))) + [os.path.join(SKETCH, "KCMk1_Expansion.ino")]


def compile_one(src, out_dir, syntax_only):
    ino = src.endswith(".ino")
    cmd = ["g++"] + FLAGS + ["-I" + HOST, "-I" + SKETCH] + \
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
    ok = all([compile_one(s, None, True)[0] for s in sketch_sources()])
    print("== compile: %s" % ("OK" if ok else "FAILED"))
    return ok


def selftest():
    print("== KCMk1_Expansion: selftest")
    out = tempfile.mkdtemp(prefix="kcm_exp_")
    try:
        objs = []
        for s in sketch_sources() + [os.path.join(HOST, "host_globals.cpp")] + sorted(glob.glob(os.path.join(TESTS, "*.cpp"))):
            good, obj = compile_one(s, out, False)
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
        return subprocess.run([exe]).returncode == 0
    finally:
        shutil.rmtree(out, ignore_errors=True)


def num(pattern, text):
    m = re.search(pattern, text)
    return int(m.group(1), 0) if m else None


def config_check():
    mine = open(os.path.join(SKETCH, "config.h")).read()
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
    ]
    for name, text, pat in pairs:
        a = num(r"\b%s\s*=\s*(0x[0-9A-Fa-f]+|\d+)" % name, mine)
        b = num(pat, text)
        if a is None or b is None or a != b:
            print("  config mismatch: %s = %s here, %s on the master" % (name, a, b))
            ok = False
    print("== config check (vs KCMk1_Master): %s" % ("OK" if ok else "FAILED"))
    return ok


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--test", action="store_true", help="build and run the selftest")
    ap.add_argument("--all", action="store_true", help="compile, config check, selftest")
    a = ap.parse_args()
    if a.all:
        ok = build()
        ok = config_check() and ok
        ok = selftest() and ok
    elif a.test:
        ok = selftest()
    else:
        ok = build()
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
