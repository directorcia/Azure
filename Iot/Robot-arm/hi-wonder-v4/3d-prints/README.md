# Connect Four 3D prints for the Hiwonder MaxArm

Final print files for the horizontal Connect Four board v2 and the piece holder v2. Both parts are sized for Ø26 mm × 1.5 mm flat discs. The firmware in [`../`](../README.md) expects that board size (215 × 190 mm, 7 × 6 cells of 28 mm) and that disc thickness.

Print the board once. Print one holder, or two if each colour should have its own pickup stack.

## Board v2

The board is a two-colour print: a light `Board_Base` and a dark `Board_Dark` inlay. Grid lines and Ø20 cell rings sit flush with the playing surface so a dropped disc lies flat. Column numbers 1–7 stand 0.6 mm proud on the near frame.

![Board v2 isometric view with sample discs](board/previews/board_iso.png)

![Board v2 top view, 215 × 190 × 7 mm](board/previews/board_top.png)

| Item | Value |
| --- | --- |
| Overall size | 215.0 × 190.0 × 7.0 mm |
| Playing field | 196 × 168 mm, 7 × 6 cells of 28 mm |
| Playing surface | Z 5.0; frame top Z 7.0 |
| Disc | Ø26 mm × 1.5 mm; top of a placed disc at Z 6.5 |
| Files | [`board/board.3mf`](board/board.3mf), [`board/stl/`](board/stl/), [`board/source/board.step`](board/source/board.step) |
| Cell centres | [`board/cell_coordinates.csv`](board/cell_coordinates.csv) |
| Checks | [`board/verify.json`](board/verify.json) |
| Details | [`board/README.md`](board/README.md) |

**Print settings.** No supports. Print flat. Two colours: `Board_Base` in light PLA (white or beige) and `Board_Dark` in black. 0.2 mm layers, 0.4 mm nozzle, 3 walls, 15% gyroid, 5 top layers, ironing on the top surfaces. PLA: 210–220 °C nozzle, 60 °C bed. About 121 g (114.7 g light, 6.4 g dark). A one-colour print hides the flush grid; only the raised numbers remain visible.

Place the numbered edge nearest the arm. Column 1 is on the left when viewed from that front edge.

## Piece holder v2

The holder is a low tower on a 64 × 64 × 6 mm base. Two thick curved walls guide the stack. Two 10 mm slots and two 45° gussets keep the walls stiff. The straight bore is 19 mm deep, which holds 12 discs at 1.5 mm.

![Piece holder v2 isometric view](piece-holder/previews/holder_v2_iso.png)

![Piece holder v2 top view](piece-holder/previews/holder_v2_top.png)

![Piece holder v2 front view](piece-holder/previews/holder_v2_front.png)

| Item | Value |
| --- | --- |
| Base | 64.0 × 64.0 × 6.0 mm, R10 corners |
| Bore / tower | Ø26.9 bore, Ø40.0 outside, 6.55 mm wall |
| Height | 27.5 mm overall; rim at Z 27.5 |
| Capacity | 12 discs at 1.5 mm inside the straight bore |
| Suction reach | 20.0 mm below the rim for the last 1.5 mm disc (5.0 mm under a 25 mm cup) |
| Files | [`piece-holder/connect4_piece_holder_v2.3mf`](piece-holder/connect4_piece_holder_v2.3mf), [`.stl`](piece-holder/connect4_piece_holder_v2.stl) |
| Source | [`piece-holder/source/`](piece-holder/source/) |
| Checks | [`piece-holder/verify.json`](piece-holder/verify.json) |
| Details | [`piece-holder/README.md`](piece-holder/README.md) |

**Print settings.** Print flat, no supports. 0.20 mm layers, 0.4 mm nozzle, 4 walls, 25% gyroid, top ironing. PLA: 220 °C nozzle, 65 °C bed on textured PEI. One holder is about 1 h 2 min and 25.5 g; two holders on one plate about 2 h 6 min and 51.7 g. Any PLA colour works; a dark holder makes yellow and red discs easier to see.

A full colour set of 21 discs does not fit. Top the holder up during a game, or use two holders. Calibrate pickup Z at the top of the loaded stack.

## Filament and colour tips

- Board: light body, dark grid. White or beige PLA with black PLA is the combination used for the previews.
- Discs: bring your own Ø26 mm × 1.5 mm flat discs, typically yellow and red. The suction cup needs a flat top face.
- Holder: any contrasting colour. Weight the base ledge if the holder slides when a disc is lifted.
- Keep the board surface smooth. Ironing helps the suction cup seat on a placed disc and on the empty cell.

## After printing

1. Confirm the board is 215 × 190 mm and the holder bore accepts a Ø26 mm disc without binding.
2. Fix the board with the numbered edge toward the arm, columns 1–7 left to right.
3. Place the holder within reach, load the stack, and follow the calibration guide in the [project README](../README.md).
