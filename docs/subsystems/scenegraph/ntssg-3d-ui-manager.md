# nTSSG::c3DUIManager (lane 261127s)

The scene-graph side of the game's "3D UI": tube props laid between two points (one arched Bezier tube per record;
who adds the records is not traced yet) and a rounded-rectangle overlay over a screen rectangle. Source:
`src/sg/c3DUIManager.h/.cpp`; tests `tests/sg_3d_ui_manager_*.cpp`. RVAs are 1.18.0.187.

## Creation and ownership

- Factory 0x37ab30 (86 B, `new 0x3c`, null-checked, ctor 0x378a70), referenced only by the COM director's class table
  (`src/rz/COMDirectorData.cpp`); the ctor is called only by the factory, the dtor 0x378b90 only by the deleting dtor
  (slot 12). The factory is the only hook; every other body is in effect through callers.
- The object lives in cTSSGSystem +0x100. Interface `cI3DUIManager`, iid 0x2c9a6250 (QI answers 1 and that iid only;
  the message-target face +4 is not handed out by QI).

## Layout (0x3c bytes)

| offset | member |
|---|---|
| +0 | `cI3DUIManager` (game vtable 0xdbbd44, 13 slots) |
| +4 | `cIGZMessageTarget2` (game vtable 0xdbbd7c; DoMessage 0x37a590) |
| +8 | reference count |
| +0xc | `std::set<uint32_t>` message ids (nothing in the class inserts one) |
| +0x14 | byte: building (set by BeginBuild, cleared by BuildProps; slot 11 returns it) |
| +0x15 | byte: initialised |
| +0x18 | uint32: the vertex base of the next tube (`Tube` adds sides * segments) |
| +0x1c | byte: overlay shown |
| +0x20 | `std::vector<ConstRec>` (0x44-byte records) |
| +0x2c / +0x30 | props: shape-ref node (class 0x65245517 iid 0xa516cd10) and shape (0xfc6eb1f7 / 0x3c6eb1f0) |
| +0x34 / +0x38 | overlay: shape-ref node and shape (same classes) |

The ctor clears +0x14/+0x15 as one word; the dtor releases +0x38, +0x34, +0x30, +0x2c (declaration order reversed),
then the vector, then the set.

`ConstRec` (0x44): +0 int index (the vector's size when added), +4 float start[3], +0x10 float end[3],
+0x1c std::string material name, +0x34 float radius, +0x38 uint sides, +0x3c uint segments, +0x40 float angle (degrees).
Its copy construct 0x378960 and range destroy 0x378610 are the compiler's `std::vector<ConstRec>` members.

## cI3DUIManager slots

| slot | RVA | name | behaviour |
|---|---|---|---|
| 0 | 0x37abd0 | QueryInterface | iids 1, 0x2c9a6250; false for a null out |
| 1, 2 | shared | AddRef / Release | Release deletes through slot 12 |
| 3 | 0x37aba0 | Init | registers the message ids (slot 5 of the set walker), +0x15 = 1; true |
| 4 | 0x37ac50 | Shutdown | when initialised: empties and drops both nodes (props, overlay), unregisters; true |
| 5 | 0x37a390 | ClearProps | drops the records; removes the props shape's part when its render info says it has one |
| 6 | 0x379780 | BeginBuild | slot 11, building = 1, vertex base 0, then ClearProps |
| 7 | 0x3795c0 | AddConstRec | (start, end xyz, material, radius, sides, segments, angle): appends a record |
| 8 | 0x37a610 | BuildProps | builds every record's tube into one mesh on the props shape, material per subset |
| 9 | 0x378ca0 | ShowOverlay | (centre, x, y, w, h, corner radius, material): the overlay quad |
| 10 | 0x37ac10 | HideOverlay | when the overlay shape has a part (render info +0x10): removes part 0, shown = 0 (else shown stays) |
| 11 | shared_vf_16db30 | IsBuilding | returns +0x14 |
| 12 | 0x378c80 | deleting dtor | |

## The geometry

- **ControlPoints 0x37a3f0** (stdcall, ret 0xc): two Bezier control points above the line start..end at a quarter and
  three quarters of its plan length, raised by `tan(angle) * L / 4` over the higher end.
- **Tube 0x3797a0** (thiscall, ret 0x24): the cubic Bezier through start, the two control points and end, sampled at
  `segments` points (t = i / (segments - 1)); a Frenet-like frame per sample (tangent, the normal from the tangent x
  second derivative x tangent, guarded to 1 when its length is tiny); a ring of `sides` vertices (angle step
  2pi / (sides - 1), so the last vertex repeats the first) with outward normals; group "subset<index>"; then two
  index passes (outer and inner faces, quads as four indices). ORIGINAL-BUG: segments 0 underflows the index pass count.
- **CornerArc 0x37a910** (cdecl): 13 points of a quarter circle of radius r around one corner (start angle per kind
  0/1/2/4: 0, pi/2, pi, 3pi/2; step pi/24), unprojected through a 4x4 matrix.
- **ShowOverlay**: the neighbourhood's extent (cITSNeighborhood slots 52/53 times slot 50, rounded up) gives two far
  points; the viewer's viewport matrix inverse unprojects the rectangle's centre and its four rounded corners; the fan
  around the centre plus two triangles to the far points, layer tag 999, one subset "subset0" bound to the material.

## Fixtures and receivers

Fakes: the director (class objects for the node, shape, geometry node and indexed-mesh builder), the shape-ref node
(cIShapeRefNode, cICompositionTreeNode children), cIShape (BindMaterial 34, AddPart 41, RemovePart 42, GetRenderInfo
52), cIGeometryNode (AddPart 32), cIIndexedMeshBuilder (a virtual cIGeometryBuilder base), the cached scene manager
(AddNodeToFrame 8, GetViewer 18), the state service (slot 33) and the viewer (GetViewport 141), cTSGlobals and the
neighbourhood (slots 50, 52, 53).

## Tests and status

All 18 own bodies verified by lane 261127s (db/status/c3DUIManager.jsonl). The only hook is the factory 0x37ab30;
everything else is in effect through the objects it makes (the +4 QueryInterface thunk 0x37abf9 is unhooked, reached
through our table). `sg_3d_ui_manager_life` (tests/sg_3d_ui_manager_life.cpp): lives from the factory or the
constructor on a junk block, random slot calls through both faces, the object, records, fakes and heap compared.
`sg_3d_ui_manager_geometry` (same file): ControlPoints, Tube and CornerArc called directly (straight tubes, NaN, every
corner kind). `sg_3d_ui_manager_slots` (tests/sg_3d_ui_manager_slots.cpp): the slot numbers in the game's tables and in
ours. Narrowing: Tube with segments 0 is not called (the ORIGINAL-BUG pass runs about 4e9 times).
The shared bodies (AddRef 0x145260, Release 0x313300, IsBuilding 0x16db30, the +4 AddRef/Release thunks) have no entries.
