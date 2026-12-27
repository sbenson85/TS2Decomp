#pragma once
// The storytelling album's picture files (see cAlbumManager.h): reading, scaling and writing them, and the camera's sketch
// effect. RVAs are 1.18.0.187; all are __cdecl.
#include "gz/cIGZBuffer.h"

#include <cstdint>
#include <vector>

class cIGZString;
class cRZString;

namespace nTSUI {

// 0x75f5b3: writes the picture at `path` as the next snapshot, and its thumbnail, of the current family's album (which
// becomes the current one), or else of the neighbourhood's, into the current album's directory. False, with neither file
// left, when one can't be written. `withKind` puts the neighbourhood kind's letter in front of the names.
bool __cdecl AddAlbumPicture(const char *path, const cGZRect *bounds, uint32_t quality, bool withKind);

// 0x75fd9c: the directory of the current album's files: the neighbourhood's once the album is saved there, else the user's.
cRZString *__cdecl CurrentAlbumDirectory();

// 0x75f88f and 0x75fbdd: "<prefix>snapshot_<album>_<index>.jpg" and "<prefix>thumbnail_<album>_<index>.jpg" in the current
// album's directory, whatever album `id` is. Always true.
bool __cdecl FormatSnapshotPath(uint32_t id, uint32_t index, const cIGZString *prefix, cIGZString *out);
bool __cdecl FormatThumbnailPath(uint32_t id, uint32_t index, const cIGZString *prefix, cIGZString *out);

// 0x75f4d6: the picture file at `path`, in the Gimex format `format`, as a new buffer.
bool __cdecl LoadPicture(const char *path, uint32_t format, cIGZBuffer **out);

// 0x75f362 and 0x75f904: the bitmap file `source` as the JPEG file `target`, whole or as a 128 by 96 thumbnail. The bounds
// are not used.
bool __cdecl WriteSnapshot(const char *source, const char *target, cGZRect bounds, uint32_t quality);
bool __cdecl WriteThumbnail(const char *source, const char *target, cGZRect bounds);

// 0x75fdda: the `bounds` of a picture as the bitmap file `path`, which is replaced.
bool __cdecl SaveBitmap(cIGZBuffer *picture, const char *path, cGZRect bounds);

// ---- the sketch effect ----

// One byte per pixel, row by row.
using PixelPlane = std::vector<uint8_t>;

// 0x76160b: turns the picture into a light grey drawing with its edges in dark grey.
void __cdecl ApplySketchEffect(cIGZBuffer *picture);

// 0x760f5d: the strengths of a colour plane's edges (Canny's method: the gradient of the smoothed plane, kept where it peaks
// along its own direction), into `strengths`. A border as wide as the filter is left as it was.
void __cdecl FindEdgeStrengths(const PixelPlane &plane, PixelPlane &strengths, int32_t width, int32_t height);

// 0x7617d5: adds the pixels whose strength is above the threshold to `edges`.
void __cdecl TraceEdges(PixelPlane &edges, const PixelPlane &strengths, uint32_t width, uint32_t height);

// 0x760eae: adds the pixel at (row, column) to `edges`, to follow the edge from it.
void __cdecl FollowEdge(PixelPlane &edges, const PixelPlane &strengths, uint32_t row, uint32_t column, uint32_t width,
                        uint32_t height);

// 0x760dc4: writes the drawing: each pixel its colours' average, lightened, and no lighter than a limit on an edge.
void __cdecl DrawSketch(cIGZBuffer *picture, const PixelPlane &red, const PixelPlane &green, const PixelPlane &blue,
                        const PixelPlane &edges, uint32_t width, uint32_t height);

} // namespace nTSUI
