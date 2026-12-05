#!/usr/bin/env python3
"""Build every image the displays' microSD cards use (and the spare screens) from the
artwork in Documents/Graphics, as 24-bit BMPs in Software/Displays/assets (the card source;
run Software/Displays/tools/make_sd_cards.py afterwards) and as PNGs in
Software/Displays/assets/png.

    python3 build_display_bitmaps.py        # needs Node + Playwright (Chromium) and Pillow

Sources:
  <Body>-Display_236x164      Graphics/Bodies/KSPWiki/Display/*.png (already 236 x 164)
  KASA_Meatball_236x164       Graphics/Logos/KASA_Meatball.svg, placed as the old bitmap
  StandbySplash, CompanyLogo, KASA_Meatball, KASA_Retro, KASA_Worm  (1024 x 600 and 800 x 480)
                              Graphics/Splash/*_1024x600.svg; 800 x 480 is the same screen
                              scaled to fit and centred on its background colour
  VIcon_NN (72 x 72), VIcon60_NN (60 x 60)
                              Graphics/VesselIcons/VIcon_NN_*.svg
  Standby_<display>_1024x600  each 7in display's own standby screen (Annunciator, InfoDisp1,
                              InfoDisp2, ResourceDisp), from Graphics/Splash/Standby_*.svg;
                              StandbySplash stays on every card as the fallback
  KCMK1/SPLASH.BMP (240 x 320) Sys Info Display card splash, from
                              Graphics/Splash/SysInfo_Splash_240x320.svg (PNG copy
                              png/SysInfo_Splash_240x320.png); the firmware draws its version
                              in the black band at the foot
  Rover/*                     unchanged (made by Software/Displays/tools/rover_art.py); PNG
                              copies only
"""
import glob, json, os, re, shutil, subprocess, sys, tempfile
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
G = os.path.normpath(os.path.join(HERE, ".."))
DISP = os.path.normpath(os.path.join(G, "..", "..", "Software", "Displays"))
ASSETS = os.path.join(DISP, "assets"); PNG = os.path.join(ASSETS, "png")
sys.path.insert(0, os.path.join(DISP, "tools"))

def to_bmp(png, bmp):
    subprocess.run([sys.executable, os.path.join(DISP, "tools", "kcm_bmp.py"), "png2bmp", png, bmp],
                   check=True, stdout=subprocess.DEVNULL)

def groups(svg):
    return "".join(re.findall(r"<g id=.*?</g>", open(svg, encoding="utf-8").read(), re.S))

def main():
    os.makedirs(PNG, exist_ok=True); os.makedirs(os.path.join(PNG, "Rover"), exist_ok=True)
    tmp = tempfile.mkdtemp(); jobs = []
    # SOI-screen meatball, 236 x 164, as the old bitmap (meatball 864 x 776 at 0.16, at 57,20)
    mb = os.path.join(tmp, "KASA_Meatball_236x164.svg")
    open(mb, "w").write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 236 164" width="236" height="164">'
                        '<rect width="236" height="164" fill="#000000"/><g transform="translate(57 20) scale(0.16)">'
                        + groups(os.path.join(G, "Logos", "KASA_Meatball.svg")) + "</g></svg>")
    jobs.append({"svg": mb, "out": os.path.join(PNG, "KASA_Meatball_236x164.png"), "w": 236, "h": 164, "bg": "#000000"})
    for name, bg in (("StandbySplash", "#000000"), ("CompanyLogo", "#231F20"), ("KASA_Meatball", "#231F20"),
                     ("KASA_Retro", "#231F20"), ("KASA_Worm", "#000000")):
        svg = os.path.join(G, "Splash", f"{name}_1024x600.svg")
        for w, h in ((1024, 600), (800, 480)):
            jobs.append({"svg": svg, "out": os.path.join(PNG, f"{name}_{w}x{h}.png"), "w": w, "h": h, "bg": bg})
    for key in ("Annunciator", "InfoDisp1", "InfoDisp2", "ResourceDisp"):      # each display's own standby
        jobs.append({"svg": os.path.join(G, "Splash", f"Standby_{key}_1024x600.svg"),
                     "out": os.path.join(PNG, f"Standby_{key}_1024x600.png"), "w": 1024, "h": 600, "bg": "#0B1020"})
    jobs.append({"svg": os.path.join(G, "Splash", "SysInfo_Splash_240x320.svg"),
                 "out": os.path.join(PNG, "SysInfo_Splash_240x320.png"), "w": 240, "h": 320, "bg": "#000000"})
    for svg in sorted(glob.glob(os.path.join(G, "VesselIcons", "VIcon_[0-9][0-9]_*.svg"))):
        nn = os.path.basename(svg)[6:8]
        jobs.append({"svg": svg, "out": os.path.join(PNG, f"VIcon_{nn}.png"), "w": 72, "h": 72, "bg": "#000000"})
        jobs.append({"svg": svg, "out": os.path.join(PNG, f"VIcon60_{nn}.png"), "w": 60, "h": 60, "bg": "#000000"})
    jf = os.path.join(tmp, "jobs.json"); json.dump(jobs, open(jf, "w"))
    subprocess.run(["node", os.path.join(HERE, "render_jobs.js"), jf], check=True)
    for f in sorted(glob.glob(os.path.join(G, "Bodies", "KSPWiki", "Display", "*-Display_236x164.png"))):
        shutil.copyfile(f, os.path.join(PNG, os.path.basename(f)))
    n = 0
    for png in sorted(glob.glob(os.path.join(PNG, "*.png"))):
        Image.open(png).convert("RGB").save(png)               # opaque RGB, no alpha
        to_bmp(png, os.path.join(ASSETS, os.path.basename(png)[:-4] + ".bmp")); n += 1
    os.makedirs(os.path.join(ASSETS, "KCMK1"), exist_ok=True)     # the Sys Info card's path
    os.replace(os.path.join(ASSETS, "SysInfo_Splash_240x320.bmp"), os.path.join(ASSETS, "KCMK1", "SPLASH.BMP"))
    for bmp in sorted(glob.glob(os.path.join(ASSETS, "Rover", "*.bmp"))):
        Image.open(bmp).convert("RGB").save(os.path.join(PNG, "Rover", os.path.basename(bmp)[:-4] + ".png"))
    shutil.rmtree(tmp)
    print(f"{n} BMPs written to {ASSETS}; PNGs in {PNG} (plus Rover)")

if __name__ == "__main__":
    main()
