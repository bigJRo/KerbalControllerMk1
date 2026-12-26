![Kerbal Controller Mk1](../../Graphics/Social/README_Banner_1280x320.png)

# Drawing tools

`kc_package.py` builds each drawing package from the JSON config in
`Documents/Drawings/source/<KC-01-xxxx>/`; `kc_frame.py` draws the common A3 frame, revision
block and title block. Each source folder's README gives the command that regenerates its
drawings.

## STEP views

`kc_step_views.py MODEL.step SPEC.json OUT.pdf` projects a STEP model into drawing views (OpenCascade
hidden-line removal: visible edges and silhouettes, optionally smooth and hidden edges). It writes them at
their drawing scale on PDF pages, and `kc_package.py` crops these like a Fusion export, with
`line_scale` 1.0. The tool prints each view's `src` box. It needs `cadquery-ocp` 7.9 (the 8.x
release renamed the static methods these tools call). First used for KC-01-1061 Rev B sheet 1. With
`"poly": true` in the spec it uses the mesh-based algorithm instead (seconds instead of minutes on
assemblies with threaded vendor screws; KC-01-1060 Rev B).

## Re-issues

- **2026-12-26:** `kc_holes.py` takes a `min_dia` in a view's `hole_view`. Round holes smaller than it are
  left out of the hole table, as for a grille's perforations, which a detail gives instead. Used by KC-01-1061 Rev B (`min_dia` 3.3).

- **2026-12-06:** fix in `kc_package.py`: a view's added `balloons` reused the variable `d` (the document id), so any
  sheet after one with added balloons failed to build its title block. Drawings built before the fix are unaffected
  (none had added balloons before their last sheet).

- **2026-12-05:** released drawings regenerated at their current revisions and dates with
  vector title-block logos (KASA meatball and JCW drawn from `assets/*.svg` instead of PNGs);
  no content change, no revision rows added. Each re-issued PDF was checked page by page
  against the one it replaces: differences only inside the title-block logo box.
  KC-01-1021 Rev B needed `doc_date` "1": 2026-11-26 in `KC-01-1020.json` to reproduce its
  released date (added). Not re-issued (still with PNG logos): KC-01-2713 and KC-01-2714 Rev -
  (`parts.json` now gives C3347 a different package and description from the released ones;
  they take the vector logos at their next revision).
