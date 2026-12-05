![Kerbal Controller Mk1](../Social/README_Banner_1280x320.png)

# Vessel-type icons (vector)

The 17 vessel-type icons the Annunciator and the Information Displays draw (`VIcon_NN.bmp` at
72 × 72 and `VIcon60_NN.bmp` at 60 × 60 on the microSD cards, indexed by KSP `VesselType` 0–16),
traced from the 72 × 72 originals in `Documents/User/assets/vessel_icons` (2026-12-05).

- `VIcon_NN_Name.ai` / `.svg`: one icon each, 72 × 72 units; white artwork in group `icon` over a
  black square in group `background` (delete the background for use on light pages).
- `VesselIcons_sheet.ai` / `.svg`: all 17 with their names, for reference.

The sources are only 72 px, so fine detail (thin lines, small dots) is approximate. Traced with
`../Logos/tools/trace_logo.py` (8× upsampled, colour unmixing and a 0.6 px blur for smooth
edges) and saved as PDF-compatible `.ai` with
`../Logos/tools/render.js`.
