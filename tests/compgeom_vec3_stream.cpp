// Differential tests of the compgeom vector and quaternion stream operators (src/compgeom/VecStream.cpp; the Vec3 pair
// lane 261124f, the quaternion pairs lane 261126t): original vs ours, each called directly.
//
//   compgeom_read_vec2 / compgeom_write_vec2   0x1a81c0 / 0x1a8260   (lane 261204am) as the Vec3 pair for the two floats
//       x, y (the effects' particle, meta-particle and decal descriptions and the neighbourhood road occupants read theirs
//       through these).
//   compgeom_read_vec3    0x1a81f0   nGZCompGeom::ReadVec3 on the input stream fake s1m::kIStream (cIGZIStream, what the
//       camera controller manager's load hands LoadState 0xb48f30, which reads its bookmarks' points through this): each
//       GetFloat32 (slot 12) is logged with where it writes (normalised: a destination block of our own), writes the
//       next drawn word (random bits, NaN payloads, infinities, zeros of both signs) and answers a drawn 0 or 1 (a
//       stream past its end answers false; the reader goes on). The destination starts at a drawn word of a block filled
//       with a marker, so a write outside the three floats shows. Noted: the block's words after and eax.
//   compgeom_write_vec3   0x1a82a0   nGZCompGeom::WriteVec3 on the output stream fake s1m::kOStream (cIGZOStream, what
//       the manager's save hands SaveState 0xb4aa40): each SetFloat32 (slot 12) is logged with its value and answers a
//       drawn 0 or 1. Noted: the source block's words after (unchanged) and eax.
//   compgeom_read_quaternion / compgeom_write_quaternion   0x1a8220 / 0x1a82f0   the same for the four floats x, y, z, w.
//   compgeom_read_rotation / compgeom_write_rotation       0x1a67f0 / 0x1a6820   the transform-rotation pair (what
//       cObject's ReadFromStream, the anim and choreo requests use): as the quaternion pair; the read's GetFloat32 calls
//       write a quaternion of the reader's own on the stack (the log shows the stack marker) and each read also notes the
//       destination block, so a destination written before the fourth read shows.
#include "sg_camera_fx.h"

#include "compgeom/VecStream.h"

#include <array>
#include <bit>
#include <random>

namespace {

constexpr uint32_t kBlockTag = 0x78000000;
constexpr uint32_t kMarker = 0xcdcdcdcdu;

drawfx::Fake gIStream, gOStream;
uint32_t gBlock[8];
uint32_t gWords[4], gAnswers[4];
unsigned gAt;
bool gNoteBlockOnRead;

uint32_t DrawWord(std::mt19937 &rng)
{
    static constexpr uint32_t kSpecial[] = {0x00000000u, 0x80000000u, 0x7f800000u, 0xff800000u, 0x7fc00001u,
                                            0xffc12345u, 0x7f800001u, 0x00000001u, 0x3f800000u, 0xbf800000u};
    return rng() % 3 ? std::bit_cast<uint32_t>(float(int(rng() % 2001) - 1000) * 0.125f)
           : rng() % 2 ? rng()
                       : kSpecial[rng() % std::size(kSpecial)];
}

void NoteBlock(const char *what = "block")
{
    for (uint32_t w : gBlock) drawfx::Note(what, w);
}

// The input stream's GetFloat32: the next drawn word written where it is asked to, the drawn answer.
uint32_t GetFloat(drawfx::Fake &, const uint32_t *a)
{
    const unsigned i = gAt < 4 ? gAt : 3;
    ++gAt;
    if (gNoteBlockOnRead) NoteBlock("block at read");
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = gWords[i];
    return gAnswers[i];
}

// The output stream's SetFloat32: the drawn answer, in call order (the fake logs the value).
uint32_t SetFloat(drawfx::Fake &, const uint32_t *)
{
    const unsigned i = gAt < 4 ? gAt : 3;
    ++gAt;
    return gAnswers[i];
}

// Each side's world: the block filled with the marker, the streams reset; then the draw.
void Build(uint32_t, drawfx::Cells &)
{
    std::fill(std::begin(gBlock), std::end(gBlock), kMarker);
    drawfx::AddRange(gBlock, sizeof gBlock, kBlockTag);
    gIStream.Reset<s1m::kIStream>(523);
    gIStream.On(12, &GetFloat);
    gOStream.Reset<s1m::kOStream>(521);
    gOStream.On(12, &SetFloat);
    gAt = 0;
    gNoteBlockOnRead = false;
}

void Draw(std::mt19937 &rng)
{
    gAt = 0;
    for (unsigned i = 0; i < 4; ++i) {
        gWords[i] = DrawWord(rng);
        gAnswers[i] = rng() % 4 ? 1u : 0u;
    }
}

// A reader run 3 times a case into a drawn place of the marker-filled block.
template <class T, class Fn>
void CheckRead(difftest::Context &ctx, const char *name, Fn original, Fn ours, unsigned span, bool noteOnRead)
{
    sgfx::CheckSides(ctx, name, 400, &Build, [&](bool isOriginal, std::mt19937 &rng) {
        gNoteBlockOnRead = noteOnRead;
        for (unsigned call = 0; call < 3; ++call) {
            Draw(rng);
            auto *const v = reinterpret_cast<T *>(gBlock + rng() % (9 - span));
            auto *const stream = reinterpret_cast<ifaces::cIGZIStream *>(&gIStream);
            ifaces::cIGZIStream *const r = isOriginal ? original(stream, v) : ours(stream, v);
            drawfx::Note("eax", drawfx::Norm(drawfx::P(r)));
            drawfx::Note("reads", gAt);
            NoteBlock();
        }
    });
}

// A writer run 3 times a case from a drawn place of a block of drawn words.
template <class T, class Fn>
void CheckWrite(difftest::Context &ctx, const char *name, Fn original, Fn ours, unsigned span)
{
    sgfx::CheckSides(ctx, name, 400, &Build, [&](bool isOriginal, std::mt19937 &rng) {
        for (unsigned call = 0; call < 3; ++call) {
            Draw(rng);
            const unsigned at = rng() % (9 - span);
            for (unsigned i = 0; i < 8; ++i) gBlock[i] = DrawWord(rng);
            const auto *const v = reinterpret_cast<const T *>(gBlock + at);
            auto *const stream = reinterpret_cast<ifaces::cIGZOStream *>(&gOStream);
            ifaces::cIGZOStream *const r = isOriginal ? original(stream, v) : ours(stream, v);
            drawfx::Note("eax", drawfx::Norm(drawfx::P(r)));
            drawfx::Note("writes", gAt);
            NoteBlock();
        }
    });
}

using ReadVec2Fn = ifaces::cIGZIStream *(__cdecl *)(ifaces::cIGZIStream *, nGZCompGeom::Vec2 *);
using WriteVec2Fn = ifaces::cIGZOStream *(__cdecl *)(ifaces::cIGZOStream *, const nGZCompGeom::Vec2 *);
using ReadVecFn = ifaces::cIGZIStream *(__cdecl *)(ifaces::cIGZIStream *, nGZCompGeom::Vec3 *);
using WriteVecFn = ifaces::cIGZOStream *(__cdecl *)(ifaces::cIGZOStream *, const nGZCompGeom::Vec3 *);
using ReadQuatFn = ifaces::cIGZIStream *(__cdecl *)(ifaces::cIGZIStream *, math::Quaternion *);
using WriteQuatFn = ifaces::cIGZOStream *(__cdecl *)(ifaces::cIGZOStream *, const math::Quaternion *);

} // namespace

DIFF_TEST(compgeom_read_vec2, 0x1a81c0)
{
    CheckRead<nGZCompGeom::Vec2>(ctx, "read vec2", ctx.Original<ReadVec2Fn>(0x1a81c0), &nGZCompGeom::ReadVec2, 2, false);
}

DIFF_TEST(compgeom_write_vec2, 0x1a8260)
{
    CheckWrite<nGZCompGeom::Vec2>(ctx, "write vec2", ctx.Original<WriteVec2Fn>(0x1a8260), &nGZCompGeom::WriteVec2, 2);
}

DIFF_TEST(compgeom_read_vec3, 0x1a81f0)
{
    CheckRead<nGZCompGeom::Vec3>(ctx, "read vec3", ctx.Original<ReadVecFn>(0x1a81f0), &nGZCompGeom::ReadVec3, 3, false);
}

DIFF_TEST(compgeom_write_vec3, 0x1a82a0)
{
    CheckWrite<nGZCompGeom::Vec3>(ctx, "write vec3", ctx.Original<WriteVecFn>(0x1a82a0), &nGZCompGeom::WriteVec3, 3);
}

DIFF_TEST(compgeom_read_quaternion, 0x1a8220)
{
    CheckRead<math::Quaternion>(ctx, "read quaternion", ctx.Original<ReadQuatFn>(0x1a8220),
                                &nGZCompGeom::ReadQuaternion, 4, false);
}

DIFF_TEST(compgeom_write_quaternion, 0x1a82f0)
{
    CheckWrite<math::Quaternion>(ctx, "write quaternion", ctx.Original<WriteQuatFn>(0x1a82f0),
                                 &nGZCompGeom::WriteQuaternion, 4);
}

DIFF_TEST(compgeom_read_rotation, 0x1a67f0)
{
    CheckRead<math::Quaternion>(ctx, "read rotation", ctx.Original<ReadQuatFn>(0x1a67f0), &nGZCompGeom::ReadRotation,
                                4, true);
}

DIFF_TEST(compgeom_write_rotation, 0x1a6820)
{
    CheckWrite<math::Quaternion>(ctx, "write rotation", ctx.Original<WriteQuatFn>(0x1a6820),
                                 &nGZCompGeom::WriteRotation, 4);
}
