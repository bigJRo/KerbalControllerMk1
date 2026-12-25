![Kerbal Controller Mk1](../../Graphics/Social/README_Banner_1280x320.png)

# Drawing tools

`kc_package.py` builds each drawing package from the JSON config in
`Documents/Drawings/source/<KC-01-xxxx>/`; `kc_frame.py` draws the common A3 frame, revision
block and title block. Each source folder's README gives the command that regenerates its
drawings.

Printed parts have a STEP model as their master and no Fusion drawing. `kc_step_views.py`
projects a model into views on a 1:1 PDF page (exact hidden-line removal; any view direction),
and `kc_printed.py` finds the model's holes and places crops, tags, tables and dimensions from
model coordinates. A printed part's source folder has a `make_drawings.py` that uses them to
write its config (KC-01-2010, KC-01-2020). `render()` also draws section views (cut faces
hatched to ISO 128-50), and `kc_package.py` views take `cuts` (cutting-plane lines with arrows and letters).
`kc_printed.centre(sheet)` moves a sheet's views (and tables) so their joint extent, dims and
callouts included, sits centred in the free drawing area.

## Re-issues

- **2026-12-25:** `kc_package.py` gains the optional view key `cuts` (cutting-plane lines). No
  released drawing uses it; none needs rebuilding.

- **2026-12-25:** `kc_package.py` gains the optional view key `paths` (dashed assembly paths of
  exploded views, polylines in source mm) and the config key `package_list` (a package row that
  spans drawing families); `kc_step_views.render` gains `poly` (polygon hidden-line removal, for
  large assemblies). Without them the output is unchanged; no released drawing needs rebuilding.

- **2026-12-21:** `parts.json` gains C25118 (47 Ω 0402), C386757 (RJ45 jack) and C138714 (TPD4E05U06 ESD clamp) for
  KC-01-2703 Rev A. KC-01-1713 Rev B uses the last two and was released with the supplier's category text for them;
  rebuilt now, its BOM rows 7 and 10 read the new descriptions. It takes them at its next revision.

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
