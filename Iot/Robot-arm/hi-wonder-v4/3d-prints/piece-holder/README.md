# Connect Four piece holder v2 for the Hiwonder MaxArm

This holder stores a pickup stack of Ø26 mm × 1.5 mm discs for the suction cup. Print two holders if you want one stack per colour.

v2 design notes:

- The four thin posts and four 12 mm slots of the first holder are replaced by two thick curved walls (6.55 mm radial wall, Ø40 outside, Ø26.9 bore) with only two opposing 10 mm slots, plus two 45° triangular buttress gussets, 6 mm wide.
- The guide is kept low, so the cup never has to reach far below the rim. The suction nozzle on this arm is about 25 mm deep.
- The base is 64 × 64 × 6 mm with R10 corners, flat underneath, with a flat ledge around the tower and gussets for weights.

The straight bore was later raised 2 mm, so an 11-piece stack (about 19 mm, about 1.73 mm per piece) sits completely inside the straight guide wall. The tower, slots and funnel moved up with it. Everything else is unchanged.

Modelled in SolidCraft. Source files are `source/connect4_piece_holder_v2.solidcraft` and `source/connect4_piece_holder_v2.step`.

## Dimensions (measured from the mesh)

- Base: 64.0 × 64.0 × 6.0 mm, corner radius R10, flat underside with no pockets.
- Stack floor: Z 6.0. It has a Ø16 × 0.6 mm relief well and a 2 mm wide × 0.6 mm deep groove running out through both slots.
- Tower: Ø40.0 outside, Ø26.9 bore, so the wall is 6.55 mm thick.
- Two slots on the X axis, 10.0 mm wide, open from the floor to the rim. They leave two curved walls of about 136° each.
- Two gussets on the Y axis, 6 mm wide. Each is a 45° triangle running from the base at radius 29.5 up to Z 15.5 on the tower wall.
- Straight bore from Z 6.0 to Z 25.0 (**19.0 mm**). The 45° lead-in funnel goes from Z 25.0 to the rim at **Z 27.5**, with a mouth of about Ø31.9.
- Total height **27.5 mm**, which is **21.5 mm** above the floor.

## Suction reach

- Last 1.5 mm piece: top at Z 7.5, so the cup reaches 27.5 − 7.5 = **20.0 mm** below the rim. That leaves 5.0 mm under the 25 mm limit.
- Last ~1.73 mm piece: top at about Z 7.73, so the reach is about **19.8 mm**, leaving about 5.2 mm.

## Stack capacity

- Inside the straight bore (19 mm): 12 pieces at 1.5 mm, 11 pieces at ~1.73 mm (about 19 mm), or 9 at 2.0 mm.
- A full colour set of 21 pieces (31.5 mm at 1.5 mm, about 36 mm at 1.73 mm) does not fit. Top the holder up during a game, or use several holders.

The firmware stacked-pickup default drop is 1.5 mm per piece, matching these 1.5 mm discs. Calibrate pickup Z at the top of the full stack, not at the table.

## Print notes (Snapmaker U1, Snapmaker Orca 2.4.2)

Snapmaker U1 0.4 nozzle, Textured PEI, 0.20 mm Standard, 4 walls, 25% gyroid, top ironing, no supports, PLA SnapSpeed 220 °C nozzle / 65 °C bed. Print flat as exported. There are no bridges, and no downward face is shallower than 45°.

- One holder: 1 h 2 min, 25.5 g.
- Two holders on one plate: 2 h 6 min, 51.7 g.

Any contrasting PLA colour is fine. A dark holder makes yellow and red discs easier to see.

## Files

- `connect4_piece_holder_v2.3mf` / `.stl`
- `source/connect4_piece_holder_v2.solidcraft` / `.step`
- `previews/holder_v2_iso.png`, `holder_v2_top.png`, `holder_v2_front.png`
- `verify.json`

## Assembly

Place the holder on a stable surface within the arm's reach, with the two slots facing a direction the suction cup can approach. Weight the base ledge if the holder slides when the cup lifts a disc. Load discs flat, one on another, and keep the stack inside the straight bore.
