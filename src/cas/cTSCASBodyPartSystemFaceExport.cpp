// nTSCASCore::cTSCASBodyPartSystem (lane KB): slot 84, the export of a part's mesh as a Wavefront .obj file (and its
// composite texture as a .bmp). The face's `this` is the subobject at +0x1c; see cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"

#include "gz/GraphicServices.h"
#include "gz/cImageManipDX.h"
#include "gz/cRZAutoRefCount.h"
#include "gz/cTextureDX.h"
#include "misc/UtilitiesE.h"
#include "rz/cRZTextFile.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"
#include "sg/cTextureImage.h"
#include "sg/cTextureManager.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace nTSCASCore {

namespace {

// 0xeba938 (0x358637be, one step above 1e-6f): the squared distance above which a corner gets its own coordinate.
constexpr float kUvTolerance = 0x1.0c6f7cp-20f;
static_assert(kUvTolerance > 1e-6f, "the image's constant is the float after 1e-6f");
// cRZTextFile::Open's arguments as the original passes them (write, create, no sharing).
constexpr uint32_t kOpenAccess = 2, kOpenCreation = 1, kOpenSharing = 0;

// cRZTextFile's formatted write (0x1c4396, __cdecl): printf into a line, written with its end of line.
template <typename... Args> void WriteLine(cRZTextFile &file, const char *format, Args... args)
{
    file.WriteFormatted(format, args...);
}

struct Point3 {
    float mXyz[3] = {};
};
struct Uv {
    float mU, mV;
};

// What the export collects from the entry's vertex and face groups.
struct ObjMesh {
    std::map<int32_t, Point3> mPositions;  // by the vertex's position index
    std::map<int32_t, Point3> mNormals;    // by its normal index
    std::map<int32_t, int32_t> mUvOfPosition; // the first coordinate seen for a position index
    std::vector<Uv> mUvs;
    std::vector<uint32_t> mCornerUvs;      // per face corner, in face order
    uint16_t mLastPosition = 0, mLastNormal = 0; // the largest indices seen

    void AddCorner(const PartMeshVertex &v)
    {
        mPositions[v.mPositionIndex] = Point3{{v.mPosition[0], v.mPosition[1], v.mPosition[2]}};
        if (mLastPosition < v.mPositionIndex) mLastPosition = v.mPositionIndex;
        mNormals[v.mNormalIndex] = Point3{{v.mNormal[0], v.mNormal[1], v.mNormal[2]}};
        if (mLastNormal < v.mNormalIndex) mLastNormal = v.mNormalIndex;
        uint16_t uv;
        const auto seen = mUvOfPosition.find(v.mPositionIndex);
        if (seen == mUvOfPosition.end()) {
            mUvs.push_back(Uv{v.mUv[0], v.mUv[1]});
            uv = static_cast<uint16_t>(mUvs.size() - 1);
            mUvOfPosition[v.mPositionIndex] = uv;
        } else {
            uv = static_cast<uint16_t>(seen->second);
            const Uv &kept = mUvs[uv];
            const float du = kept.mU - v.mUv[0], dv = kept.mV - v.mUv[1];
            if (du * du + dv * dv > kUvTolerance) {
                // its own coordinate, not remembered for the position
                mUvs.push_back(Uv{v.mUv[0], v.mUv[1]});
                uv = static_cast<uint16_t>(mUvs.size() - 1);
            }
        }
        mCornerUvs.push_back(uv);
    }
};

// ORIGINAL-BUG (not reproduced): the original fills missing indices with nodes whose value it never writes, so their
// lines print whatever the heap held; ours print zeros.
// Indices 0..last each get an entry (when the map has any).
void FillGaps(std::map<int32_t, Point3> &points, uint16_t last)
{
    if (points.empty()) return;
    for (int32_t i = 0; i <= last; ++i) points.try_emplace(i);
}

void WritePoints(cRZTextFile &file, const char *countFormat, const char *lineFormat, const std::map<int32_t, Point3> &points)
{
    WriteLine(file, countFormat, static_cast<uint32_t>(points.size()));
    for (const auto &[index, p] : points) {
        WriteLine(file, lineFormat, static_cast<double>(p.mXyz[0]), static_cast<double>(p.mXyz[1]), static_cast<double>(p.mXyz[2]));
    }
    WriteLine(file, "");
}

// The composite texture of the part's face, saved as `path` + ".bmp" (each step may find nothing).
void SaveTexture(nGZSceneGraph::cIShape *part, const char *path)
{
    const char *const material = part->MaterialNameOf("face");
    if (material == nullptr) return;
    nGZSceneGraph::cITextureManager *const textures = nGZSceneGraph::TextureManager();
    nGZSceneGraph::cIMaterialManager *const materials = GetCachedQueriedObject();
    const nGZSceneGraph::MaterialInfo info = materials->GetInfo(materials->FindOrLoad(material));
    const char *const textureName =
        static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material)->FindProperty("compositeBaseTextureName");
    if (textureName == nullptr) return;
    if (!textures->Has(textureName)) return;
    auto *const texture = static_cast<nGZSceneGraph::cITexture *>(textures->GetTexture(textures->FindOrLoad(textureName)));
    if (texture == nullptr) return;
    nGZGraphic4::cITextureBase *const deviceTexture = texture->GetDeviceTexture(0);
    if (deviceTexture == nullptr) return;
    cRZAutoRefCount<nGZGraphic4::cITexture> image;
    if (!deviceTexture->QueryInterface(nGZGraphic4::kIidTexture, image.AsPPVoid())) return;
    if (image->GetTargetLockableSurface(0) == nullptr) return;
    const std::string bmpName = std::string(path) + ".bmp";
    auto *const imageManip = static_cast<nGZGraphic4::cIImageManip *>(nGZGraphic4::GetImageManipCached());
    imageManip->SaveSurfaceToFile(bmpName.c_str(), image->GetTargetSurface(0), 0);
}

} // namespace

bool BodyPartSystemIface::ExportFaceObj(const char *path, uint32_t kind, uint32_t key)
{
    cRZTextFile file((std::string(path) + ".obj").c_str());
    if (!file.Open(kOpenAccess, kOpenCreation, kOpenSharing)) return false;
    WriteLine(file, "# Export of face from CAS");

    cTSCASBodyPartSystem *const system = System();
    const uint32_t id = mAge != 0 ? 2 : 0;
    PartMeshEntry *const entry = system->GetOrLoadPartMesh(kind, key, id, 0);
    system->ApplyModifierStack(entry);
    system->RecomputeNormals(entry);

    // Face group g indexes vertex group g.
    ObjMesh mesh;
    for (size_t g = 0; g < entry->mFaceGroups.size(); ++g) {
        for (const PartMeshFace &face : entry->mFaceGroups[g]) {
            for (const uint16_t corner : face.mCorners) mesh.AddCorner(entry->mGroups[g][corner]);
        }
    }
    FillGaps(mesh.mPositions, mesh.mLastPosition);
    FillGaps(mesh.mNormals, mesh.mLastNormal);

    WritePoints(file, "#  %d position vertices", "v %f %f %f", mesh.mPositions);
    WriteLine(file, "# Next %d UV texture coordinates", static_cast<uint32_t>(mesh.mUvs.size()));
    for (const Uv &uv : mesh.mUvs) WriteLine(file, "vt %f %f", static_cast<double>(uv.mU), static_cast<double>(1.0f - uv.mV));
    WriteLine(file, "");
    WritePoints(file, "# Next %d normals", "vn %f %f %f", mesh.mNormals);
    // ORIGINAL-BUG: the face count line gives the number of face groups, not of faces.
    WriteLine(file, "# Next %d faces", static_cast<uint32_t>(entry->mFaceGroups.size()));
    const uint32_t *cornerUv = mesh.mCornerUvs.data();
    for (size_t g = 0; g < entry->mFaceGroups.size(); ++g) {
        const PartMeshGroup &vertices = entry->mGroups[g];
        for (const PartMeshFace &face : entry->mFaceGroups[g]) {
            const PartMeshVertex &a = vertices[face.mCorners[0]];
            const PartMeshVertex &b = vertices[face.mCorners[1]];
            const PartMeshVertex &c = vertices[face.mCorners[2]];
            // 1-based: position / coordinate / normal per corner
            WriteLine(file, "f %d/%d/%d %d/%d/%d %d/%d/%d", a.mPositionIndex + 1, cornerUv[0] + 1, a.mNormalIndex + 1, b.mPositionIndex + 1, cornerUv[1] + 1,
                      b.mNormalIndex + 1, c.mPositionIndex + 1, cornerUv[2] + 1, c.mNormalIndex + 1);
            cornerUv += 3;
        }
    }
    WriteLine(file, "");
    file.Close();

    const cRZAutoRefCount<nGZSceneGraph::cIShape> part(ShapeOf(kind, key, id));
    if (part) SaveTexture(part.Get(), path);
    return true;
}

} // namespace nTSCASCore
