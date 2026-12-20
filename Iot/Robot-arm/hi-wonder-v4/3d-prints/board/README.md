# Connect Four board v2 for the Hiwonder MaxArm

This is the final horizontal board for Ø26 mm × 1.5 mm flat discs. There are no printed pieces. The discs sit directly on the playing surface.

v2 changes from the earlier board:

- The grid lines and Ø20 cell rings are flush with the playing surface (top at Z 5.0) instead of standing 0.6 mm proud. They remain a separate `Board_Dark` part, inlaid into 1 mm pockets.
- The column numbers 1–7 on the frame still stand 0.6 mm proud.

The model was made in SolidCraft. `source/board.step` is the CAD export. Every figure below was measured from the exported meshes (see `verify.json`).

## Files

- `board.3mf`: `Board_Base` (light) + `Board_Dark` (dark), two objects for a two-colour print
- `stl/board_base.stl`, `stl/board_dark.stl`
- `source/board.step`: STEP source
- `source/board_nocolour.3mf`: single-material 3MF of the same geometry
- `cell_coordinates.csv`: the centre of every cell. The origin is the board's front-left outer corner, and centre-relative X/Y are included too.
- `previews/board_top.png`, `previews/board_iso.png`
- `verify.json`

## Board

- Overall 215.0 × 190.0 × 7.0 mm. Fits a 270 × 270 mm bed (Snapmaker U1) and the Artisan.
- The playing field is 196 × 168 mm: 7 columns × 6 rows of 28 mm cells. The playing surface is at Z 5.0 and the frame top at Z 7.0, so the frame is raised 2 mm. The frame is 9.5 mm wide at the left and right and 11 mm at the front and back.
- `Board_Dark`:
  - Grid lines 1.2 mm wide.
  - A Ø20 ring 1 mm wide in each cell.
  - Both are flush with the surface (Z 5.0), sitting in 1 mm pockets.
  - The column numbers are seven-segment digits 7.4 mm tall on the front frame, standing 0.6 mm proud (top at Z 7.6). Column 1 is on the left when viewed from the front.
  - `Board_Dark` has 50 shells in one object: the grid, 42 rings and 7 digits.
  - It fills its pockets exactly, with no overlap. The union volume equals the sum of the two parts.
- Cell centres from the board centre: X = -84 + 28×(col-1), Y = -70 + 28×(row-1). From the front-left corner: 23.5 + 28×(col-1), 25 + 28×(row-1). Row 1 is at the front, next to the numbers.
- A placed piece (1.5 mm) has its top at Z 6.5. The arm's suction cup should come down to Z 6.5 relative to the board base.
- The lines are flush, so an off-centre drop no longer tilts a piece. It lies flat a little off-centre in the cell. The only raised edges are the frame walls (2 mm) around the field.

Use `cell_coordinates.csv` when checking the physical board against the arm calibration. Firmware cell names map as: column 1–7 left to right, row a–f from the numbered front edge outward (`a1` is column 1, row 1).

## Print notes (Snapmaker U1 / Artisan, Orca Slicer)

- No supports. Print flat, as exported.
- Two colours are recommended. With one filament the flush grid and rings will not show; only the raised numbers will.
- Two-colour (U1): import `board.3mf` and load it as a single object with multiple parts. Assign `Board_Base` to filament 1 (light, e.g. white or beige PLA) and `Board_Dark` to filament 2 (black). The colour change only happens between Z 4.0 and 7.6, so a small prime tower is enough.
- The pieces sit directly on the board's top surface, so make that surface smooth. Turn on ironing for the top surfaces (Orca: Quality > Ironing > Top surfaces) for the flattest playing surface. Ironing also blends the flush inlay edges.
- Suggested: 0.2 mm layers (0.12 mm for the top 2 mm is optional, for sharper numbers), 0.4 mm nozzle, 3 walls, 15% gyroid infill, 5 top layers. PLA on the U1: 210–220 °C nozzle, 60 °C bed. Add a brim only if the bed is cold or draughty.
- About 121 g of filament in total from the U1 slice: 114.7 g white and 6.4 g black.

## Assembly

The board is a single two-colour print. After printing, check that the playing surface is flat, the numbered edge is the near side facing the arm, and a Ø26 mm disc sits inside a cell without rocking on a raised grid line.
