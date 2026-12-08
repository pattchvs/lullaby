# Harmony import · curve deformers, Auto-Patch, line thickness

- Branch: fix-harmony-deformers
- Last session: 2026-12-08
- Tests: passing (37 ctest, plugin pytest)

## Done
- Deformer chains (`PEG -> Offset -> Curve... -> READ`) become one `deformer` node. It points to a
  `lullaby_curve_deform` layer whose `rest_bline` and animated `deform_bline` can be edited on the canvas.
- The Node Graph deforms the vector contours, so lines stay sharp (`mod_lullaby_nodes/curve_deformation.cpp`).
  Bitmaps inside a deformed drawing are placed but not bent.
- Auto-Patch works per drawing and keeps the depth of each one.
- Pencil lines: the `.tvg` value is a radius in drawing units, and `tGTB` holds the thickness profile.
- READ nodes that use a drawing layer of a shared element (`<layer val="..."/>`) load their own file.
- Templates (`.tpl`) without a Display output the whole character.
- Handles are stored in Harmony fields: angle and length are applied first, the 4:3 field aspect after.

## Left
- Weighted Deform, bone and game bone deformers are still reported as not translated.
- Deformers cannot be created from the Node View catalog yet; they come from the importer.

## Next step
Create deformers from the Node View (node + layer in one undo step).

## Open questions
- None.
