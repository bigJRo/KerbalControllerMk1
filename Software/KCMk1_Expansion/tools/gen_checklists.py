#!/usr/bin/env python3
"""
gen_checklists.py -- the expansion's checklists from the Technical Information Manual.

Reads chapter 9, "Craft Configuration Checklists", of
Documents/User/Technical_Information_Manual.docx (python-docx) and writes
checklists_data.h: the 35 lists in the manual's order, each row's location code,
control and position as the manual gives them, whether the row is carried from the
previous phase (the manual's check mark) or as required (a bracketed position), and
the test the expansion runs on it (Expansion_Checklists.md §3, §4, §8).

A row whose control or position this script does not know stops the generation, so a
change to the manual's lists is noticed rather than shown wrong.

  python3 tools/gen_checklists.py            # write checklists_data.h
  python3 tools/gen_checklists.py --check    # exit 1 if checklists_data.h is not what
                                             # the manual gives (host_build.py --all)
"""

import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SKETCH = os.path.dirname(HERE)
REPO = os.path.dirname(os.path.dirname(SKETCH))
MANUAL = os.path.join(REPO, "Documents", "User", "Technical_Information_Manual.docx")
OUT = os.path.join(SKETCH, "checklists_data.h")

# Short names for the index (14 characters), in the manual's order
SHORT = {
    "Baseline": "BASELINE", "Liftoff": "LIFTOFF", "Orbit Insertion": "ORBIT INSERT", "Orbit": "ORBIT",
    "Rendezvous & Docking": "RNDZ & DOCK", "Undocking": "UNDOCK", "Maneuver Burn": "MNVR BURN",
    "Descent Burn": "DESCENT BURN", "Powered Descent & Landing": "PWR DESCENT",
    "Airless Body Landing": "AIRLESS LAND", "Landed": "LANDED", "EVA": "EVA",
    "Rover Driving": "ROVER DRIVE", "Rover Stationary": "ROVER STOP", "Re-Entry": "RE-ENTRY",
    "Unpowered Atmosphere Descent": "UNPWR DESCENT", "Aircraft Pre-Flight Startup": "ACFT STARTUP",
    "Aircraft Take Off": "ACFT TAKEOFF", "Aircraft Flight": "ACFT FLIGHT", "Aircraft Landing": "ACFT LANDING",
    "Shuttle Launch": "SHTL LAUNCH", "Shuttle Orbital Insertion": "SHTL INSERT", "Shuttle Orbital": "SHTL ORBIT",
    "Shuttle De-Orbit Burn": "SHTL DEORBIT", "Shuttle Re-Entry": "SHTL RE-ENTRY",
    "Shuttle Glide & Landing": "SHTL LANDING", "SSTO Pre-Flight Startup": "SSTO STARTUP",
    "SSTO Take Off": "SSTO TAKEOFF", "SSTO Flight": "SSTO FLIGHT", "SSTO Hypersonic Transition": "SSTO HYPERSONIC",
    "SSTO Orbital Insertion": "SSTO INSERT", "SSTO Orbit": "SSTO ORBIT", "SSTO De-Orbit Burn": "SSTO DEORBIT",
    "SSTO Re-Entry": "SSTO RE-ENTRY", "SSTO Landing": "SSTO LANDING",
}

# The panel's switches, in SwitchId order from 1 (KCMk1_Master switches.h): name, off, on
SWITCHES = ["MSTR", "DISPL", "SCE", "UPTLM", "LTG", "A/P", "ENGINE", "THRTL",
            "CHUTE", "GEAR", "BRAKE", "EXT LT", "SAS", "RCS", "THC/RHC", "AUDIO"]
SW_WORDS = {"SCE": ("NORM", "AUX"), "UPTLM": ("INHIB", "XMIT"), "A/P": ("INHIB", "ENAB"),
            "ENGINE": ("SAFE", "ARM"), "THRTL": ("STD", "FINE"), "CHUTE": ("SAFE", "ARM"),
            "GEAR": ("UP", "DOWN"), "BRAKE": ("REL", "LOCK"), "EXT LT": ("OFF", "ILLUM"),
            "SAS": ("OFF", "ENAB"), "RCS": ("OFF", "ENAB"), "THC/RHC": ("NORM", "PREC"),
            "AUDIO": ("MUTE", "LIVE")}

# Custom action groups (KCMk1_Master panel_function.cpp, panel_vehicle.cpp, panel_aux.cpp)
CAG = {"LES": 25, "AIR INTAKE": 33, "FLAPS": 39, "AIR BRAKE": 38, "SCIENCE COLLECT": 28,
       "ENGINE ALT": 27, "SCIENCE GROUP 1": 30, "ENGINE GROUP 1": 29, "SCIENCE GROUP 2": 32,
       "ENGINE GROUP 2": 31, "ANTENNA": 13, "FUEL CELL": 14, "SOLAR ARRAY": 15, "CARGO DOOR": 16,
       "RADIATOR": 17, "LADDER": 18}
STATE_MACHINES = {"HEAT SHIELD": (19, 20), "MAIN (parachutes)": (21, 22), "DROGUE (parachutes)": (23, 24)}

# Simpit AutopilotMode
SAS = {"Stability Assist": 0, "Prograde": 1, "Retrograde": 2, "Normal": 3, "Antinormal": 4,
       "Radial In": 5, "Radial Out": 6, "Target": 7, "Anti-Target": 8, "Maneuver": 9}
# The Information Display's ScreenType (KCMk1_InfoDisp.h)
SCREENS = {"LAUNCH": 0, "PRE-LAUNCH": 0, "ASCENT": 0, "CIRCULARIZATION": 0, "ORBIT": 1, "SPACECRAFT": 2,
           "MANEUVER": 3, "TARGET": 4, "DOCKING": 5, "POWERED DESCENT": 6, "VEHICLE INFO": 7,
           "AIRCRAFT": 8, "ROVER": 9, "DE-ORBIT": 11, "RE-ENTRY": 11, "NAVIGATION": 13, "ROVER MAP": 18}
PRESETS = {"SPC": 1, "XPD": 2, "SRF": 3, "ACFT": 4, "LSP": 5, "ADV": 6}

# The NAME column (18 characters) where the manual's name is longer or mixed case
CONTROL_SHORT = {"Information Display 1": "INFO DISPLAY 1", "Information Display 2": "INFO DISPLAY 2",
                 "Resource Display preset": "RES DISP PRESET", "ABORT arming switch": "ABORT ARMING",
                 "STAGE arming switch": "STAGE ARMING", "GPWS mode (ENA)": "GPWS MODE",
                 "GPWS threshold": "GPWS THRESHOLD", "Control group (CTRL GRP)": "CTRL GRP",
                 "Control point (PRI / ALT)": "CONTROL POINT", "DROGUE (parachutes)": "DROGUE",
                 "MAIN (parachutes)": "MAIN CHUTE", "Pre-Warp Time": "PRE-WARP TIME",
                 "Time warp": "TIME WARP", "Control mode": "CONTROL MODE", "SAS mode": "SAS MODE",
                 "RHC trim": "RHC TRIM"}

# Test kinds (checklist.h ClTest)
CT = ["CT_NONE", "CT_HAND", "CT_SWITCH", "CT_GEAR_200", "CT_CAG", "CT_SM", "CT_SAS", "CT_MODE",
      "CT_GROUP", "CT_WARP", "CT_PREWARP", "CT_TRIM", "CT_GPWS", "CT_GPWS_THR", "CT_ID", "CT_RD"]


class Unknown(Exception):
    pass


def wanted_short(want):
    """The WANTED column: the manual's position, compacted."""
    w = want.strip("[]")
    fixed = {"Callouts only, RNDZ (amber)": "CALLOUTS+RNDZ", "Full GPWS (green)": "FULL",
             "Clear (RESET TRIM)": "CLEAR", "Press to undock": "PRESS", "1× (STOP)": "1x",
             "UP (DOWN below 200 m)": "UP, DOWN <200 m", "Stability Assist": "STAB ASSIST",
             "As required": "AS REQUIRED"}
    if w in fixed:
        return fixed[w]
    m = re.fullmatch(r"AUTO \((.+)\)", w)
    if m:
        inner = m.group(1).replace(", then ", "/").replace(" or ", "/").replace(" / ", "/")
        return "AUTO " + inner.upper()
    return w.replace(" or ", "/").upper()


def classify(loc, control, want):
    """(test, a, b) for a row, or raise Unknown."""
    asreq = want.startswith("[") and want.endswith("]")
    w = want.strip("[]")
    if w in ("—", "As required"):
        return ("CT_NONE", 0, 0)
    group = loc.split()[1]
    if group == "SW":
        if control not in SW_WORDS:
            raise Unknown(control)
        off, on = SW_WORDS[control]
        if control == "GEAR" and w == "UP (DOWN below 200 m)":
            return ("CT_GEAR_200", SWITCHES.index("GEAR") + 1, 0)
        if w not in (off, on):
            raise Unknown(f"{control} – {want}")
        return ("CT_SWITCH", SWITCHES.index(control) + 1, 1 if w == on else 0)
    if control in CAG:
        if w not in ("ON", "OFF"):
            raise Unknown(f"{control} – {want}")
        return ("CT_CAG", CAG[control], 1 if w == "ON" else 0)
    if control in STATE_MACHINES:
        dep, cut = STATE_MACHINES[control]
        st = {"READY": 0, "DEPLOYED": 1, "RELEASED": 2}
        if w not in st:
            raise Unknown(f"{control} – {want}")
        return ("CT_SM", dep, cut | (st[w] << 8))
    if control == "Control point (PRI / ALT)":
        return ("CT_CAG", {"PRI": 35, "ALT": 36}[w], 1)
    if control in ("UN DOCK", "EVA LIGHTS", "HELMET", "JET PACK", "ABORT arming switch", "STAGE arming switch"):
        return ("CT_HAND", 0, 0)
    if control == "SAS mode":
        if w not in SAS:
            raise Unknown(f"{control} – {want}")
        return ("CT_SAS", SAS[w], 0)
    if control == "Control mode":
        return ("CT_MODE", {"RVR": 0, "PLN": 1, "SPC": 2}[w], 0)
    if control == "Control group (CTRL GRP)":
        mask = 0
        for g in re.split(r"\s+or\s+", w):
            if not g.isdigit() or not 1 <= int(g) <= 6:
                raise Unknown(f"{control} – {want}")
            mask |= 1 << int(g)
        return ("CT_GROUP", 0, mask)
    if control == "Time warp":
        if not w.startswith("1×"):
            raise Unknown(f"{control} – {want}")
        return ("CT_WARP", 0, 0)
    if control == "Pre-Warp Time":
        m = re.fullmatch(r"(\d+) MIN", w)
        if not m:
            raise Unknown(f"{control} – {want}")
        return ("CT_PREWARP", 0, int(m.group(1)))
    if control == "RHC trim":
        return ("CT_TRIM", 0, 0)
    if control == "GPWS mode (ENA)":
        modes = {"OFF": (0, 0), "Full GPWS (green)": (1, 0), "Callouts only, RNDZ (amber)": (2, 1)}
        if w not in modes:
            raise Unknown(f"{control} – {want}")
        return ("CT_GPWS", modes[w][0], modes[w][1])
    if control == "GPWS threshold":
        m = re.fullmatch(r"(\d+) m", w)
        if not m:
            raise Unknown(f"{control} – {want}")
        return ("CT_GPWS_THR", 0, int(m.group(1)))
    if control in ("Information Display 1", "Information Display 2"):
        unit = int(control[-1])
        m = re.fullmatch(r"AUTO(?: \((.+)\))?", w)
        if not m:
            raise Unknown(f"{control} – {want}")
        mask = 0
        if m.group(1):
            for s in re.split(r",\s*then\s+|\s+or\s+|\s*/\s*", m.group(1)):
                if s not in SCREENS:
                    raise Unknown(f"{control} – {want}: screen {s}")
                mask |= 1 << SCREENS[s]
        return ("CT_ID", unit, mask)
    if control == "Resource Display preset":
        if w not in PRESETS:
            raise Unknown(f"{control} – {want}")
        return ("CT_RD", PRESETS[w], 0)
    raise Unknown(f"{loc} {control}")


def read_manual(path):
    import docx
    from docx.table import Table
    from docx.text.paragraph import Paragraph
    d = docx.Document(path)
    seq = []
    for el in d.element.body.iterchildren():
        tag = el.tag.split("}")[1]
        if tag == "p":
            seq.append(("p", Paragraph(el, d)))
        elif tag == "tbl":
            seq.append(("t", Table(el, d)))
    lists, cur, in_ch9 = [], None, False
    for kind, o in seq:
        if kind == "p":
            t = o.text.strip()
            style = o.style.name if o.style is not None else ""
            if style.startswith("Heading 1"):
                in_ch9 = "Craft Configuration Checklists" in t
                continue
            if not in_ch9:
                continue
            if style.startswith("Heading 2") and t.endswith(" Configuration"):
                name = t[: -len(" Configuration")]
                cur = {"name": name, "follows": "", "rows": []}
                lists.append(cur)
            elif cur is not None and not cur["rows"]:
                if t.startswith("Starts from the baseline"):
                    cur["follows"] = "BASELINE"
                elif t.startswith("Previous phase:"):
                    cur["follows"] = t[len("Previous phase:"):].split(".")[0].strip()
        elif in_ch9 and cur is not None and not cur["rows"]:
            for r in o.rows:
                cells = [c.text.strip() for c in r.cells]
                if len(cells) != 3 or not re.fullmatch(r"[AB][12] [A-Z0-9]+", cells[0]):
                    continue
                if " – " not in cells[1]:
                    raise Unknown(f"{cur['name']}: row '{cells[1]}'")
                control, want = cells[1].split(" – ", 1)
                cur["rows"].append((cells[0], control, want, cells[2] == "√"))
    return lists


def c_str(s):
    """A C string the panel's fonts can draw: ASCII only (the manual's dashes and the
    multiplication sign become their ASCII forms; anything else stops the script)."""
    s = s.replace("×", "x").replace("—", "-").replace("–", "-")
    if any(ord(ch) > 126 for ch in s):
        raise Unknown(f"a character the panel cannot draw in '{s}'")
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def generate(lists):
    for l in lists:
        if l["name"] not in SHORT:
            raise Unknown(f"list '{l['name']}' has no short name")
    names = {l["name"]: SHORT[l["name"]] for l in lists}
    out = ["// checklists_data.h -- GENERATED by tools/gen_checklists.py from the Technical",
           "// Information Manual (KSC-MAN-0117), chapter 9, Craft Configuration Checklists.",
           "// Do not edit: change the manual and run the script (host_build.py --all checks it).",
           "#pragma once", '#include "checklist.h"', ""]
    for i, l in enumerate(lists):
        out.append(f"static const ClItem CL_{i}[] = {{")
        for loc, control, want, prev in l["rows"]:
            test, a, b = classify(loc, control, want)
            flags = []
            if prev:
                flags.append("CLF_PREV")
            if want.startswith("[") and want.endswith("]"):
                flags.append("CLF_ASREQ")
            short = CONTROL_SHORT.get(control, control.upper())
            out.append(f"  {{ {c_str(loc)}, {c_str(short)}, {c_str(want)}, {c_str(wanted_short(want))}, "
                       f"{test}, {a}, {b}u, {'|'.join(flags) or '0'} }},")
        out.append("};")
    out.append("")
    out.append("static const ClList CL_LISTS[] = {")
    for i, l in enumerate(lists):
        follows = l["follows"]
        fshort = names.get(follows, follows.upper()) if follows else ""
        out.append(f"  {{ {c_str(names[l['name']])}, {c_str(l['name'])}, \"9.{i + 1}\", {c_str(fshort)}, "
                   f"CL_{i}, {len(l['rows'])} }},")
    out.append("};")
    out.append(f"static const uint8_t CL_LIST_COUNT = {len(lists)};")
    out.append(f"static const uint8_t CL_MAX_ITEMS = {max(len(l['rows']) for l in lists)};")
    out.append("")
    return "\n".join(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true", help="compare with checklists_data.h, write nothing")
    ap.add_argument("--manual", default=MANUAL)
    args = ap.parse_args()
    try:
        import docx  # noqa: F401
    except ImportError:
        print("gen_checklists: python-docx is not installed (pip install python-docx): not checked")
        return 0 if args.check else 2
    try:
        lists = read_manual(args.manual)
        if not lists:
            raise Unknown("no lists found in chapter 9")
        text = generate(lists)
    except Unknown as e:
        print(f"gen_checklists: the manual has a row this script does not know: {e}")
        return 1
    if args.check:
        have = open(OUT, encoding="utf-8").read() if os.path.exists(OUT) else ""
        if have != text:
            print("gen_checklists: checklists_data.h is not what the manual's chapter 9 gives: "
                  "run tools/gen_checklists.py")
            return 1
        print(f"gen_checklists: checklists_data.h matches the manual ({len(lists)} lists, "
              f"{sum(len(l['rows']) for l in lists)} rows)")
        return 0
    open(OUT, "w", encoding="utf-8").write(text)
    print(f"gen_checklists: wrote {OUT} ({len(lists)} lists, {sum(len(l['rows']) for l in lists)} rows)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
