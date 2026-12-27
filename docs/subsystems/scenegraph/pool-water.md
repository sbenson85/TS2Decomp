# The pool water (cTSCommonPoolWater, cHeightField, cPoolWaterGeometryNode)

Lane 261127t. Range 0xcbb7c0-0xcbde00 (31 bodies, 10,017 B); none of it ran in the reference runs (a lot with a pool
whose water effect has the body flag is needed). Linked from `docs/subsystems/scenegraph.md`.

## Who makes it and what it does
The COM director's factory 0xcbd760 (class 0x4c181525, registered in src/rz/COMDirectorData.cpp) is the only maker:
`new (0x60)`, constructor 0xcbb810. Its one known user is cTSWaterEffect (src/ts/cTSWaterEffect.cpp, the effect a
water description with flag bit 0 makes): Init, SetParams(&description+0x14), SetMode(short), SetSize(byte, byte),
Build, then the node (slot 11) is translated to the effect's position and put under the owner's composition tree.
Every frame the effect calls Update(dt); TakeBodyDown calls Shutdown. Splashes arrive as message 0x4c8edbe5 (sent by
cTSWaterEffect::Splash with the position and two numbers in hundredths) and become Disturb calls.

The water is a damped wave equation on a (cols * cpu + 1) x (rows * cpu + 1) height field, stepped at a fixed 30 Hz.
The current and previous fields are two cHeightField objects; each step swaps their vectors and writes the new
heights into the current one. The geometry node (cPoolWaterGeometryNode) reads the current field at draw time and
writes positions and normals into the dynamic vertex array itself.

## cTSCommonPoolWater (0x60 bytes, RTTI 0x10c8028)
Faces: cITSCommonPoolWater (+0, vtable 0xeb7e9c, 13 slots, iid 0x4c18151d) and cIGZMessageTarget2 (+4, 0xeb7ed4).

| Offset | Field |
|---|---|
| +0x08 | byte: initialised (Init sets, Shutdown clears) |
| +0x0c | reference count |
| +0x10 | std::set<uint32_t> message ids; the constructor inserts 0x4c8edbe5 |
| +0x18, +0x1c | cols, rows (4, 4; SetSize) |
| +0x20 | cells per unit (4; SetMode's word 0x3c is the mode, this one is never set by a slot) |
| +0x24 | cell size, float (1.0; Build sets (float)(1.0 / (double)cpu)) |
| +0x28, +0x2c | vertex columns and rows: cols * cpu + 1, rows * cpu + 1 (Build) |
| +0x30 | cIShapeRefNode* (the node slot 11 returns) |
| +0x34 | byte 1: enabled (never cleared) |
| +0x35 | byte 0: moving (Disturb sets; the step clears when the energy falls below the threshold) |
| +0x38 | int 0 (zeroed by ResetFields; never read) |
| +0x3c | mode (1; SetMode) |
| +0x40, +0x44 | cHeightField* current, previous |
| +0x48 | float time accumulator |
| +0x4c..+0x5c | SetParams' five floats: speed 30, damping 0.01, damping scale 100, rest threshold 0.01, splash scale 0.25 |

Slots (primary): 0 QI 0xcbd8d0 (riid 1 and 0x4c18151d: this; 0x452294aa: the +4 face; counted through slot 1);
1 AddRef (library body 0x15e520: ++[+0xc]); 2 Release 0xcbd930 (at 0: slot 12(1), returns 0); 3 Init 0xcbd7d0 (once:
two new heightfields into +0x40/+0x44, the set's ids subscribed, 0x1c0458); 4 Shutdown 0xcbdcd0 (once: with a node,
the node, then both fields released; the ids unsubscribed, 0x1c081e); 5 SetSize 0xcbd9e0; 6 SetMode (shared_vf_20c6f0,
under the hook threshold); 7 SetParams 0xcbd950 (five floats copied); 8 Build 0xcbbc60; 9 Update 0xcbdd40 (enabled and
moving: Advance 0xcbdd60); 10 Disturb 0xcbba80 (x, y, strength, radius; ret 0x10); 11 GetNode (shared_vf_1457d0,
returns +0x30, not counted); 12 deleting destructor 0xcbba60 (body 0xcbb8f0: +0x44, +0x40 released through slot 1,
+0x30 through slot 2, the set destroyed). +4 face: QI thunk 0xcbd91d, AddRef shared_vf_1f4daf, Release thunk 0xcbd945,
DoMessage 0xcbd560.

Helpers: Advance 0xcbdd60 (accumulate dt; while >= 1/30: subtract, Step(1/30)); Step 0xcbddb0 (swap the vectors;
for interior cells (1..w-2, 1..h-2) new = (sum of the 4 previous neighbours) * k + prev * (2 - 4k) - cur, k =
cell^2 * (dt * speed)^2; energy += (new - cur)^2; cur = (1 - damping / ((new - cur)^2 * scale + 1)) * new; when
threshold > energy both fields are zeroed and moving cleared); ResetFields 0xcbdbb0 (both fields resized to +0x28 x
+0x2c, cell size and its inverse stored, zeroed; +0x38 and +0x48 zeroed); cHeightField::Resize 0xcbd970.

DoMessage (face +4): QI 0x65297976 for the standard face; the message's type (slot 4 of the message) must be
0x4c8edbe5; x = Data1 / 100 (unsigned), y = Data2 / 100 (unsigned), strength = Data3 / 100, radius = Data4 / 100
(signed), all through double. With a node: its local transform (slot 53) gives tx, ty; dx = x - tx, dy = y - ty; when
(float)cols > dx and (float)rows > dy: Disturb(round(cpu * dx), round(cpu * dy), strength, ceil(radius)) through
slot 10 (rounding by the 1.5 * 2^23 add; ceil as round(r + 0.5), minus one when that minus one equals r). Always
false.

Disturb: the current field must be non-empty; amp = strength * splashScale / (float)radius; for ring i < radius the
box (x - i .. x + i, y - i .. y + i), clamped to 1 .. w-2 / 1 .. h-2, each cell += amp (the next ring grows from the
clamped box; the walk stops when the box leaves the field). Moving set.

Build: w = cols * cpu, h = rows * cpu, cell = 1 / cpu, +0x28/+0x2c = w + 1, h + 1. The shape ref node (class
0x65245517) made once, else emptied (RemoveShape while ShapeCount). Two shapes; by mode 0..3: 0 MakePoolWaterRectMesh
(1 morph) plus the normals quad (0xcbc120, 1 morph); 1 the grid node (0xcbc4d0) plus the normals quad (4 morphs);
2 the grid alone; 3 the diamond lattice node (0xcbc800); 4..7 the grid alone like 2 (the jump table 0xcbc0f8 has 8
entries); above 7 (unsigned) no geometry. Shape 1 gets the surface ("poolWater-%d" by mode, subset "subset0"), shape 2 the quad with "poolWaterLayer-%d"
bound to "layer_%d" per morph; shape 2 is added only with morphs. Modes other than 0: ResetFields.

## cHeightField (0x24 bytes, RTTI 0x10c800c, vtable 0xeb7e84)
rz::cRZRefCount-derived (slots 1-4 the base's): +8 width, +0xc height, +0x10 std::vector<float> (the heights,
row-major, width per row), +0x1c cell size (1.0), +0x20 its inverse (1.0). Constructor 0xcbb7c0 (inline in Init),
deleting destructor 0xcbb980 (its only own slot), Resize 0xcbd970 (width, height, vector resized with 0.0f).

## cPoolWaterGeometryNode (0x13c bytes, RTTI 0x10c804c)
nGZSceneGraph::cGeometryNode with no interface of its own: the vbase cISGResource at +0x138 (vtordisp +0x134), +0x12c
the cHeightField (counted), +0x130 the kind (1 the grid, 2 the diamond lattice). The constructor is inline in its two
makers 0xcbc4d0 and 0xcbc800. Own bodies: vf50 0xcbb9f0 (deleting destructor), +20 face slot 12 thunk 0xcbb96d,
render slot 8 0xcbda00 (copies the vertices into the dynamic array, then rewrites the heights and normals: 0xcbcde0
for kind 1, 0xcbd070 for kind 2), and those two.

The original's RTTI names the class in the global namespace (`.?AVcPoolWaterGeometryNode@@`); ours is
`nTSSG::cPoolWaterGeometryNode` (`src/sg/cPoolWaterGeometryNode.h`), so tests that classify vtables by RTTI name must
accept both (tests/sg_pool_water_node.cpp, Role). MakePoolWaterLayers 0xcbc120 lives beside it but is a free function
building a plain cGeometryNode (class 0x7ba3838c): `morphs` stacked quads, each its own group `layer_N`, and a
named-only bounding volume. The writers do nothing unless the vertex count matches the field (w*h for the grid,
(2h-1)w-h+1 for the lattice); positions get the height scaled by half the inverse cell, normals the central
differences clamped to the field (z = 1). Render returns 0 when the dynamic array is shorter than count*stride and
picks the declaration by the hardware byte (low byte only). Original bugs kept: NewSurface and MakePoolWaterLayers
don't check their allocations (`// ORIGINAL-BUG:` in the source).

## Plan and state
See the lane report in `docs/subsystems/scenegraph.md` (SG-POOL).
