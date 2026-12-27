# cTSWinSceneGraphPIP: the picture-in-picture window (mapped, lane 261126n)

What we know from the image, for the lane that writes the class once its base, cGZWin, is ours. Until then it is not
written on a stand-in base (docs/standalone-shape.md). The names are in Ghidra (tentative, lane 261126n). There are no
status rows yet, because a status entry needs src and test.

The object is 0x114 bytes: cGZWin at +0 (0xf8 bytes, vtable 0xde4474, 173 slots), then the cITSWinSceneGraphPIP face at
+0xf8 (vtable 0xde472c, 11 slots).

| Offset | Default | Meaning |
|---|---|---|
| +0xfc | null | the target |
| +0x100 | made by the constructor | the camera |
| +0x104 | 0 | flags |
| +0x108 | 0.4 | field of view |
| +0x10c | 0.1 | camera offset term |
| +0x110 | 250.0 | camera offset term |

The functions (1,494 B):

| RVA | Size | Name | What it does |
|---|---|---|---|
| 0x62a86b | 67 | Create | The factory (cdecl). It calls operator new(0x114) and the constructor, and returns the +0xf8 face, or null. |
| 0x62a72d | 189 | constructor (__thiscall) | Runs cGZWin's constructor 0x92ff2a and stores both vtables. Sets the fields to the defaults above. Makes the camera through the framework (class 0xdca76dbb, iid 0x5ca76db6) and sets it up: its slot 97 with 0xb, its slot 124 with 1. |
| 0x62a7ea | 90 | destructor | Stores the vtables again, releases the target and the camera, then runs cGZWin's destructor 0x930094. |
| 0x62a849 | 34 | scalar deleting destructor | Slot 170, ret 4. |
| 0x62aafe | 45 | QueryInterface | Slot 0. For iid 0x8980d835 it gives the +0xf8 face and calls AddRef. Any other iid goes to cGZWin's QueryInterface. |
| 0x62ab2b | 11 | QueryInterface | Face slot 0. An adjustor thunk (-0xf8), not a hook point. |
| 0x62aae6 | 24 | vf4 (activate) | Returns true when cGZWin's flag-0x4000 test holds; otherwise runs cGZWin's activate. |
| 0x62acdd | 41 | vf5 (teardown) | If a target and a camera are held, calls the face's SetTarget(null). Then runs cGZWin's teardown. |
| 0x62ab36 | 26 | SetAreaRect | Slot 63. Passes the rectangle's four words to slot 64 (SetArea). |
| 0x62a8b4 | 562 | Draw | Slot 101; see below. |
| 0x54dd20 | 8 | HasNoTarget | Face slot 5. True when the target is null. The body is outside the class's block, so check its other references before hooking it. |
| 0x62ab69 | 30 | SetFlags | Face slot 7 (mask, on). Sets or clears the mask in the flags. |
| 0x62ab87 | 83 | SetTarget | Face slot 8. Removes the camera from the old target (its slot 46), assigns the new target (AddRef / Release), adds the camera to it (slot 45), then calls the window's slot 105. |
| 0x62abda | 259 | UpdateCamera | Face slot 9 (3 words). Places the camera from the target's transform: an offset built from +0x10c and +0x110 is rotated by the target's quaternion (0x1a6c40) and added to the target's position. Applies the field of view. |
| 0x62ab50 | 25 | SetCameraOffset | Face slot 10. Sets the two floats +0x10c and +0x110. |

Draw (0x62a8b4) does its work between the renderer's (+0x88) slots 43 and 44. It does it only when a target and a camera
are held:
1. It sets the camera's viewport to the window's area divided by the render size.
2. It sets the effects manager (0xb39000) and the state service's lights for the camera.
3. It draws the camera (its slot 123).
4. It restores the old state.

Then it calls slot 104 and returns 1.
