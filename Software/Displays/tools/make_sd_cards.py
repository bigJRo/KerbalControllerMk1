#!/usr/bin/env python3
"""
make_sd_cards.py -- build the one microSD card image every display uses.

../SD_Cards/KCMk1_Display_Card/ holds every file any KCMk1 display reads, laid out as it
goes on the card: copy the folder's CONTENTS to the root of each display's card. The five
display cards are the same (owner, 2026-12-05): the Annunciator, Information Display 1 and
2 and Resource Display (Teensy 4.1 slots) and the Sys Info Display (/KCMK1/SPLASH.BMP).
Each display reads only its own files and ignores the rest. The source is ../assets/;
rerun this after changing it.

The Annunciator's DFPlayer Mini has its own card, ../SD_Cards/KCMk1_Annunciator_DFPlayer/
(the GPWS voice clips, named as the DFPlayer requires; recorded, kept by hand there).

    python3 tools/make_sd_cards.py           # rebuild the display card folder
    python3 tools/make_sd_cards.py --check   # verify it is complete and in sync, that every
                                             # literal "/....bmp" path in each sketch is on
                                             # it, and one GPWS clip per GPWS_CLIP_* number
                                             # on the DFPlayer card

The master and the ATtiny modules have no card (../SD_Cards/README.md).
"""
import argparse
import filecmp
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DISPLAYS = os.path.normpath(os.path.join(HERE, ".."))
ASSETS = os.path.join(DISPLAYS, "assets")
CARDS = os.path.join(DISPLAYS, "SD_Cards")
CARD = "KCMk1_Display_Card"                 # the one display card image
DFP = "KCMk1_Annunciator_DFPlayer"          # the DFPlayer's own card (kept by hand)
BODY_PARAMS = os.path.normpath(os.path.join(DISPLAYS, "..", "Common", "body_params.h"))
DFP_CARD = os.path.join(CARDS, "KCMk1_Annunciator_DFPlayer")
GPWS_INO = os.path.join(DISPLAYS, "KCMk1_Annunciator", "GPWS.ino")


def body_images():
    """The SOI globe BMPs, read from the shared body table so a new body cannot be missed."""
    txt = open(BODY_PARAMS).read()
    return sorted(set(m.lstrip("/") for m in re.findall(r'"(/[A-Za-z0-9_-]+-Display_236x164\.bmp)"', txt)))


def manifest():
    rover = sorted("Rover/" + f for f in os.listdir(os.path.join(ASSETS, "Rover")) if f.endswith(".bmp"))
    return {
        "KCMk1_Annunciator": body_images() + [
            "KASA_Meatball_236x164.bmp",
            "StandbySplash_1024x600.bmp",
            "Standby_Annunciator_1024x600.bmp",
        ] + ["VIcon_%02d.bmp" % i for i in range(17)],
        "KCMk1_InfoDisp": [                 # one card image for both units
            "StandbySplash_1024x600.bmp",
            "Standby_InfoDisp1_1024x600.bmp",
            "Standby_InfoDisp2_1024x600.bmp",
        ] + ["VIcon60_%02d.bmp" % i for i in range(17)] + rover,
        "KCMk1_ResourceDisp": [
            "StandbySplash_1024x600.bmp",
            "Standby_ResourceDisp_1024x600.bmp",
        ],
        "KCMk1_SysInfo": [                  # optional: without it the sketch draws the same splash
            "KCMK1/SPLASH.BMP",
        ],
    }

NO_STANDBY = {"KCMk1_SysInfo"}              # not on the shared 7" library: no standby splash


def source(f):
    return os.path.join(ASSETS, f)


def card_list(man):
    """Every file on the display card: the union of the firmware manifests."""
    return sorted(set(f for files in man.values() for f in files))


def card_files(card):
    root = os.path.join(CARDS, card)
    found = []
    for d, _, files in os.walk(root):
        for f in files:
            found.append(os.path.relpath(os.path.join(d, f), root).replace(os.sep, "/"))
    return sorted(found)


def sketch_paths(card):
    """Literal "/name.bmp" paths in the sketch's own tabs (formatted names are in the manifest)."""
    paths = set()
    sk = os.path.join(DISPLAYS, card)
    for f in os.listdir(sk):
        if f.endswith((".ino", ".h")):
            paths |= set(re.findall(r'"/([A-Za-z0-9_./-]+\.bmp)"', open(os.path.join(sk, f), errors="replace").read()))
    return paths


def build(man):
    root = os.path.join(CARDS, CARD)
    files = card_list(man); want = set(files)
    for d in os.listdir(CARDS):                 # the old per-firmware folders
        p = os.path.join(CARDS, d)
        if os.path.isdir(p) and d not in (CARD, DFP):
            shutil.rmtree(p)
    for f in card_files(CARD):                  # drop files no longer wanted
        if f not in want:
            os.remove(os.path.join(root, f))
    for f in files:
        src, dst = source(f), os.path.join(root, f)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if not os.path.exists(dst) or not filecmp.cmp(src, dst, shallow=False):
            shutil.copyfile(src, dst)
    for d, dirs, files_ in os.walk(root, topdown=False):   # prune empty folders
        if d != root and not os.listdir(d):
            os.rmdir(d)
    size = sum(os.path.getsize(os.path.join(root, f)) for f in files)
    print("%-20s %4d files  %5.1f MB" % (CARD, len(files), size / 1e6))


def check(man):
    bad = 0
    root = os.path.join(CARDS, CARD)
    files = card_list(man); have = set(card_files(CARD))
    for f in files:
        if not os.path.exists(source(f)):
            print("%s missing from its source" % f); bad += 1
        elif f not in have:
            print("%s missing from the card folder" % f); bad += 1
        elif not filecmp.cmp(source(f), os.path.join(root, f), shallow=False):
            print("%s differs from its source" % f); bad += 1
    for f in sorted(have - set(files)):
        print("%s is on the card but not wanted" % f); bad += 1
    for d in os.listdir(CARDS):
        if os.path.isdir(os.path.join(CARDS, d)) and d not in (CARD, DFP):
            print("SD_Cards/%s: an old per-firmware folder (one display card for all now)" % d); bad += 1
    for card in man:                            # each sketch's literal paths are on the card
        for p in sorted(sketch_paths(card)):
            if p not in files and not p.startswith("Rover/"):
                print("%s: the sketch reads /%s, which is not on the card" % (card, p)); bad += 1
        if card not in NO_STANDBY and "StandbySplash_1024x600.bmp" not in man[card]:
            print("%s: no standby splash" % card); bad += 1
    bad += check_dfplayer()
    print("check: %s" % ("OK" if not bad else "%d problem(s)" % bad))
    return bad


def check_dfplayer():
    """The GPWS voice card (kept by hand, not built from assets/): exactly one MP3 or WAV in
    01/ for every GPWS_CLIP_* number in GPWS.ino. The DFPlayer picks a track by the file
    name's three leading digits, so anything after them is free text."""
    bad = 0
    folder = int(re.search(r"#define\s+GPWS_FOLDER\s+(\d+)", open(GPWS_INO).read()).group(1))
    clips = sorted(set(int(n) for n in re.findall(r"#define\s+GPWS_CLIP_\w+\s+(\d+)", open(GPWS_INO).read())))
    d = os.path.join(DFP_CARD, "%02d" % folder)
    files = os.listdir(d) if os.path.isdir(d) else []
    for n in clips:
        hits = [f for f in files if f[:3] == "%03d" % n and f.lower().endswith((".mp3", ".wav"))]
        if len(hits) != 1:
            print("DFPlayer: %02d/%03d: %s" % (folder, n, "missing" if not hits else "%d files" % len(hits)))
            bad += 1
    extra = [f for f in files if not (f[:3].isdigit() and int(f[:3]) in clips)]
    for f in extra:
        print("DFPlayer: %02d/%s is not a GPWS clip" % (folder, f)); bad += 1
    if not bad:
        print("DFPlayer card: %d clips, %02d/%03d..%03d" % (len(clips), folder, clips[0], clips[-1]))
    return bad


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    man = manifest()
    if a.check:
        sys.exit(1 if check(man) else 0)
    build(man)
    check(man)


if __name__ == "__main__":
    main()
