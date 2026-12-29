#!/usr/bin/env python3
"""Regenerate all the label artwork into the folders of Documents/Labels: the PNGs, and
the SVG, PDF and sheet files in each set's vector/ folder. Runs every script into a
scratch folder, then copies the sets into place under their folder names (the B2 layout
previews become _layout.png; the Stability Control sets go to colour/ and black/; the
text-only Stability Control set b2_labels.py still writes is left out).

Usage: make_all.py FONT [LABELS_DIR]      LABELS_DIR defaults to this folder's parent"""
import os, sys, glob, shutil, subprocess, tempfile

font = os.path.abspath(sys.argv[1])
here = os.path.dirname(os.path.abspath(__file__))
labels = os.path.abspath(sys.argv[2]) if len(sys.argv) > 2 else os.path.dirname(here)
tmp = tempfile.mkdtemp(prefix="kcmk1_labels_")

def run(script, *args):
    subprocess.run([sys.executable, os.path.join(here, script)] + list(args), check=True)

def put(src, dst):
    """Copy a set folder's files (and its vector/ folder) into dst."""
    for root, _, files in os.walk(src):
        rel = os.path.relpath(root, src)
        os.makedirs(os.path.join(dst, rel), exist_ok=True)
        for f in files:
            shutil.copy2(os.path.join(root, f), os.path.join(dst, rel, f))

T = lambda *p: os.path.join(tmp, *p)
run("ag_labels.py", font, T("Action_Control_0x22"))
run("btn_labels.py", font, T("UI_Control_0x20"))
run("wide_labels.py", font, T("Function_Control_0x21"))
run("cam_labels.py", font, T("Translation_Joystick_0x29"))
run("mbk_labels.py", font, T("GPWS_0x2A"))
run("mbk_warp_labels.py", font, T("PreWarp_Time_0x2B"))
run("seg7.py", "200", T("GPWS_0x2A", "GPWS_7seg_200.png"))
run("seg7.py", "8.8.8.8.", T("GPWS_0x2A", "GPWS_7seg_8888_fit.png"))
run("seg7.py", "60", T("PreWarp_Time_0x2B", "PreWarp_7seg_60.png"))
run("vec.py", "sheet", "GPWS_7seg", *sorted(glob.glob(T("GPWS_0x2A", "vector", "GPWS_7seg_*.svg"))))
run("vec.py", "sheet", "PreWarp_7seg", *sorted(glob.glob(T("PreWarp_Time_0x2B", "vector", "PreWarp_7seg_*.svg"))))
run("exp_key_labels.py", font, T("Keyboard_0x15"))
run("b2_labels.py", font, T("b2"))
run("sas_labels.py", font, T("sas"))

for s in ("Action_Control_0x22", "UI_Control_0x20", "Function_Control_0x21",
          "Translation_Joystick_0x29", "GPWS_0x2A"):
    put(T(s), os.path.join(labels, "A2", s))
put(T("PreWarp_Time_0x2B"), os.path.join(labels, "B2", "PreWarp_Time_0x2B"))
put(T("Keyboard_0x15"), os.path.join(labels, "Expansion", "Keyboard_0x15"))
for s in ("Vehicle_Control_0x24", "Time_Control_0x25", "AUX_CTRL_0x26", "Rotation_Joystick_0x28"):
    put(T("b2", s), os.path.join(labels, "B2", s))
    shutil.copy2(T("b2", s + "_layout.png"), os.path.join(labels, "B2", s, "_layout.png"))
for v in ("colour", "black"):
    put(T("sas", "Stability_Control_0x23_" + v), os.path.join(labels, "B2", "Stability_Control_0x23", v))
    shutil.copy2(T("sas", "Stability_Control_0x23_%s_layout.png" % v),
                 os.path.join(labels, "B2", "Stability_Control_0x23", "_layout_%s.png" % v))
shutil.rmtree(tmp)
subprocess.run([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "letter_sheet.py"), labels], check=True)
print("written to", labels)
