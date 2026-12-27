#pragma once
// Area 1: the computational geometry (src/compgeom/) and the world's tile maths (src/world/WorldTileMath.h,
// WorldTileRects.h). Whole-number inputs, so most answers can be worked out by hand; the others are pinned by bits.
#include "golden_check.h"

#include "compgeom/ConvexShapes.h"
#include "compgeom/Frames.h"
#include "compgeom/Frustum.h"
#include "compgeom/LookMatrix.h"
#include "compgeom/Matrix4.h"
#include "compgeom/QuatSlerp4.h"
#include "compgeom/Rigid.h"
#include "compgeom/SeparatingAxes.h"
#include "compgeom/ShapePairs.h"
#include "compgeom/TriangleSet.h"
#include "misc/Quaternion.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"

namespace golden {

class MathSuite {
public:
    explicit MathSuite(Report &report) : mReport(report) {}

    void Run()
    {
        mReport.Suite("transforms");
        Rotations();
        Slerp();
        Rigid();
        Frames();
        Matrices();
        mReport.Suite("shapes");
        Boxes();
        FirstHits();
        Distances();
        View();
        Triangles();
        mReport.Suite("tile maths");
        FixedPoint();
        Facings();
        Quadrants();
        Edges();
    }

private:
    using Vec3 = nGZCompGeom::Vec3;

    static constexpr float kSqrtHalf = 0.70710677f;
    static constexpr float kQuarterTurnZ[4] = {0, 0, kSqrtHalf, kSqrtHalf};

    // ---- transforms ----

    void Rotations()
    {
        using namespace nGZCompGeom;
        float matrix[9], quaternion[4], angles[3];
        QuaternionToMatrix(matrix, kQuarterTurnZ);
        mReport.Floats("a quarter turn about z as a matrix", matrix,
                       {5.9604645e-08f, -0.99999994f, 0, 0.99999994f, 5.9604645e-08f, 0, 0, 0, 1});

        EulerAnglesToMatrix3(matrix, 0.1f, 0.2f, 0.3f);
        mReport.Floats("three angles as a matrix", matrix,
                       {0.9362934f, -0.27509585f, 0.21835066f, 0.2896295f, 0.95642513f, -0.036957018f, -0.19866933f,
                        0.0978434f, 0.9751704f});
        Matrix3ToEulerAngles(angles, matrix);
        mReport.Floats("the matrix's angles again", angles, {0.1f, 0.19999999f, 0.29999998f});

        const float turn[3] = {0.5f, -1.25f, 2.0f};
        EulerAnglesToQuaternion(quaternion, turn);
        mReport.Floats("three angles as a quaternion", quaternion, {0.5854404f, -0.13747275f, 0.7393994f, 0.30273625f});
        QuaternionToEulerAngles(angles, quaternion);
        mReport.Floats("the quaternion's angles again", angles, {0.49999958f, -1.25f, 2});

        float vector[3] = {1, 2, 3};
        RotateByInverseQuaternion(vector, kQuarterTurnZ);
        mReport.Floats("a vector turned back a quarter", vector, {2, -0.9999998f, 3});

        const Vec3 north{0, 5, 0}, up{0, 0, 1}, slope{1, 2, -2};
        LookMatrix(matrix, &north, &up);
        mReport.Floats("looking along y", matrix, {1, 0, 0, 0, 1, 0, 0, 0, 1});
        LookMatrix(matrix, &slope, &up);
        mReport.Floats("looking down a slope", matrix,
                       {0.8944273f, 0.33333334f, 0.2981424f, -0.44721365f, 0.6666667f, 0.5962848f, 0, -0.6666667f,
                        0.745356f});
    }

    void Slerp()
    {
        using nGZCompGeom::QuatSlerp4;
        const float still[4] = {0, 0, 0, 1};
        const float nearby[4] = {0, 0, 0.0099998331f, 0.99995f};
        const float backwards[4] = {0, 0, -kSqrtHalf, -kSqrtHalf}; // the same turn as kQuarterTurnZ
        float out[4];
        QuatSlerp4(out, 0.0f, still, kQuarterTurnZ);
        mReport.Floats("slerp at its start", out, {0, 0, 0, 0.99999994f});
        QuatSlerp4(out, 0.5f, still, kQuarterTurnZ);
        mReport.Floats("slerp half way to a quarter turn", out, {0, 0, 0.38268343f, 0.9238795f});
        QuatSlerp4(out, 0.25f, still, backwards);
        mReport.Floats("slerp takes the shorter arc", out, {0, 0, -0.19509032f, -0.98078525f});
        QuatSlerp4(out, 0.25f, still, nearby);
        mReport.Floats("slerp between near rotations is linear", out, {0, 0, 0.0024999583f, 0.9999875f});
    }

    void Rigid()
    {
        nGZCompGeom::RigidTransform3 place{{10, 20, 30}, {0, 0, kSqrtHalf, kSqrtHalf}};
        Vec3 point{1, 2, 3};
        place.TransformPoint(&point);
        mReport.Floats("a point placed", &point.x, {8, 21, 33});
        place.InverseTransformPoint(&point);
        mReport.Floats("the point taken back", &point.x, {1, 2, 3});

        float plane[4] = {1, 0, 0, -1}; // x = 1
        place.TransformPlane(plane);
        mReport.Floats("a plane placed", plane, {5.9604645e-08f, 0.99999994f, 0, -20.999998f});

        nGZCompGeom::RigidTransform3 twice = place;
        twice.Compose(&place);
        mReport.Floats("a placement after itself", &twice.translation.x, {-9.999998f, 30, 60, 0, 0, 1, 0});
        nGZCompGeom::RigidTransform3 back = place;
        back.Invert();
        mReport.Floats("a placement inverted", &back.translation.x,
                       {-19.999998f, 9.999998f, -30, -0.0f, -0.0f, -0.70710677f, 0.70710677f});
        mReport.Equal("a placement nearly equals itself", nGZCompGeom::RigidNearlyEqual(&place, &place), true);
        mReport.Equal("a placement does not nearly equal its inverse",
                      nGZCompGeom::RigidNearlyEqual(&place, &back), false);
    }

    void Frames()
    {
        // Twice as large, a quarter turn about z, moved by (1, 2, 3).
        nGZCompGeom::FramePlacement frame{};
        frame.mFlags = 1;
        const math::Quaternion turn{kQuarterTurnZ[0], kQuarterTurnZ[1], kQuarterTurnZ[2], kQuarterTurnZ[3]};
        frame.SetRotationAndScale(&turn, 2.0f);
        frame.mOffset[0] = 1;
        frame.mOffset[1] = 2;
        frame.mOffset[2] = 3;
        mReport.Equal("a scaled turn's flags", frame.mFlags, 7);
        mReport.Float("a scaled turn's scale", nGZCompGeom::AsFrame(frame).Scale(), 1.9999999f);

        const Vec3 point{1, 2, 3};
        const Vec3 placed = nGZCompGeom::FramePoint(frame, point);
        mReport.Floats("a point through a frame", &placed.x, {-2.9999995f, 4, 9});
        const Vec3 back = nGZCompGeom::FrameInversePoint(frame, placed);
        mReport.Floats("the point back through it", &back.x, {0.9999999f, 1.9999998f, 3.0000002f});
        const Vec3 turned = nGZCompGeom::FrameVector(frame, point);
        mReport.Floats("a vector through a frame", &turned.x, {-3.9999995f, 2, 6});

        nGZCompGeom::FramePlacement whole = frame, inverse = frame;
        inverse.Invert();
        mReport.Floats("a frame inverted", inverse.mMatrix,
                       {2.9802326e-08f, 0.5f, 0, -0.5f, 2.9802326e-08f, 0, 0, 0, 0.50000006f, -1, 0.49999994f,
                        -1.5000002f});
        whole.Compose(&inverse);
        mReport.Floats("a frame and its inverse", whole.mMatrix,
                       {0.99999994f, 0, 0, 0, 0.99999994f, 0, 0, 0, 1.0000001f, 0, 0, 0});
    }

    void Matrices()
    {
        using namespace nGZCompGeom;
        const float square[9] = {2, 0, 1, 1, 3, 2, 1, 1, 4};
        float inverse[9], product[9];
        InverseMatrix3(inverse, square);
        mReport.Floats("a 3x3 inverse", inverse,
                       {0.5555556f, 0.055555556f, -0.16666667f, -0.1111111f, 0.38888887f, -0.16666667f, -0.11111112f,
                        -0.11111111f, 0.33333334f});
        const float singular[9] = {1, 2, 3, 2, 4, 6, 1, 0, 1};
        InverseMatrix3(inverse, singular);
        mReport.Floats("a singular 3x3 has none", inverse, {0, 0, 0, 0, 0, 0, 0, 0, 0});
        MatrixProduct(product, square, square);
        mReport.Floats("a 3x3 product", product, {5, 1, 6, 7, 11, 15, 7, 7, 19});

        const float rotation[9] = {0, -1, 0, 1, 0, 0, 0, 0, 1}, scale[3] = {2, 4, 8}, move[3] = {5, 6, 7};
        float whole[16], back[16], both[16];
        Matrix4FromRotationScaleTranslation(rotation, scale, move, whole);
        mReport.Floats("a 4x4 of its parts", whole, {0, -4, 0, 5, 2, 0, 0, 6, 0, 0, 8, 7, 0, 0, 0, 1});
        Matrix4Inverse(back, whole);
        mReport.Floats("a 4x4 inverse", back,
                       {0, 0.5f, 0, -3, -0.25f, 1.2417634e-08f, 0, 1.2499999f, -1.1920929e-08f, 0, 0.125f, -0.87499994f,
                        0, 0, 0, 1});
        Matrix4Multiply(both, whole, back);
        mReport.Floats("a 4x4 by its inverse", both,
                       {1, 0, 0, 0, 2.4835268e-08f, 1, 0, 0, 0, 4.7683717e-08f, 1, 0, 0, 0, 0, 1});
    }

    // ---- shapes ----

    void Boxes()
    {
        nGZCompGeom::BoundBox box{{0, 0, 0}, {1, 2, 3}};
        box.Extend({-1, 5, 1});
        mReport.Floats("a box grown to a point", &box.min.x, {-1, 0, 0, 1, 5, 3});
        box.Grow({{0, -2, -2}, {4, 0, 0}});
        mReport.Floats("a box grown to a box", &box.min.x, {-1, -2, -2, 4, 5, 3});
        Vec3 corner;
        box.Corner(&corner, 5);
        mReport.Floats("corner 5 of a box", &corner.x, {4, -2, 3});
        mReport.Equal("a box holds its own corner", box.Contains(corner), true);
        mReport.Equal("a box does not hold a point outside", box.Contains(Vec3{4.5f, 0, 0}), false);

        const nGZCompGeom::Cuboid cuboid{{1, 2, 3}};
        const nGZCompGeom::BoundBox turned = cuboid.BoxInRigid({{10, 20, 30}, {0, 0, kSqrtHalf, kSqrtHalf}});
        mReport.Floats("the box of a turned cuboid", &turned.min.x, {8, 19, 27, 12, 21, 33});
    }

    void FirstHits()
    {
        using namespace nGZCompGeom;
        // One ray along x, at each shape three units in front of it.
        const Ray3 ray{{{-5, 0, 0}, {2, 0, 0}}}, away{{{-5, 0, 0}, {-2, 0, 0}}};
        const Segment3 shortOfIt{{-5, 0, 0}, {-3, 0, 0}};
        const Line3 slanted{{{-3, 0.25f, 0.125f}, {1, 0.125f, 0.0625f}}};

        TranslatedSphere ball{{2}, {0, 0, 0}};
        TranslatedCuboid block{{{2, 1, 1}}, {0, 0, 0}};
        OrientedCuboid turnedBlock{{{1, 2, 1}}, {{0, 0, 0}, {0, 0, kSqrtHalf, kSqrtHalf}}};
        TranslatedCone cone{{2, 2}, {0, 0, 0}}; // at z = 0, half way up, its radius is 1

        Ask("sphere", *cTranslatedSphereShape::Create(), ball, ray, away, shortOfIt, slanted, 1.5f, 1.04582298f);
        Ask("cuboid", *cTranslatedCuboidShape::Create(), block, ray, away, shortOfIt, slanted, 1.5f, 1);
        Ask("turned cuboid", *cOrientedCuboidShape::Create(), turnedBlock, ray, away, shortOfIt, slanted, 1.49999988f,
            0.999999821f);
        Ask("cone", *cTranslatedConeShape::Create(), cone, ray, away, shortOfIt, slanted, 2.0f, 2.32495332f);
    }

    template <class Shape, class Data>
    void Ask(const std::string &name, Shape &shape, const Data &data, const nGZCompGeom::Ray3 &ray,
             const nGZCompGeom::Ray3 &away, const nGZCompGeom::Segment3 &shortOfIt, const nGZCompGeom::Line3 &slanted,
             float rayHit, float slantedHit)
    {
        shape.AddRef();
        *shape.ShapeData() = data;
        float t = -1;
        mReport.Equal((name + ": the ray hits").c_str(), shape.FirstHitRay(&t, &ray), true);
        mReport.Float((name + ": where the ray hits").c_str(), t, rayHit);
        mReport.Equal((name + ": the ray away from it misses").c_str(), shape.IntersectsRay(&away), false);
        mReport.Equal((name + ": the segment short of it misses").c_str(), shape.IntersectsSegment(&shortOfIt), false);
        t = -1;
        shape.FirstHitLine(&t, &slanted);
        mReport.Float((name + ": where the slanted line hits").c_str(), t, slantedHit);
        shape.Release();
    }

    void Distances()
    {
        using namespace nGZCompGeom;
        const Vec3 point{4, 3, 0};
        const Vec3 origin{0, 0, 0}, alongX{2, 0, 0}, end{1, 0, 0};
        const Line3 line{{origin, {-1, 0, 0}}};
        const Ray3 ray{{origin, {-1, 0, 0}}};
        const Segment3 segment{origin, end};
        mReport.Float("a point to a line, squared", float(PointLineDistanceSquared(&point, &line)), 9);
        mReport.Float("a point to a ray's start, squared", float(PointRayDistanceSquared(&point, &ray)), 25);
        mReport.Float("a point to a segment's end, squared", float(PointSegmentDistanceSquared(&point, &segment)), 18);
        const Line3 onAxis{{origin, alongX}};
        mReport.Equal("a line holds its own point", onAxis.Contains({7, 0, 0}), true);
        mReport.Equal("a line does not hold a point beside it", onAxis.Contains({7, 0.125f, 0}), false);
    }

    void View()
    {
        using namespace nGZCompGeom;
        const float unit[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; // x and y in -1..1, z in 0..1
        Frustum view;
        view.FromView(unit);
        Digest planes;
        planes.Add(&view.plane[0][0], 24);
        mReport.Equal("a unit view's planes", planes, "24:a861cea07841fc08");
        const Vec3 half{0.25f, 0.25f, 0.25f}, inside{0, 0, 0.5f}, across{1, 0, 0.5f}, outside{3, 0, 0.5f};
        uint8_t mask = 0;
        mReport.Equal("a box inside the view", view.ClassifyBoxAt(&mask, &half, &inside), -1);
        mReport.Equal("a box inside clears every plane", uint32_t(mask), 0x3f);
        mask = 0;
        mReport.Equal("a box across the right plane", view.ClassifyBoxAt(&mask, &half, &across), 0);
        mReport.Equal("a box across is inside every plane but one", uint32_t(mask), 0x37);
        mask = 0;
        mReport.Equal("a box outside the view", view.ClassifyBoxAt(&mask, &half, &outside), 1);
    }

    // A pyramid on a square of side 2 with its top at z = 2, as six triangles.
    static void BuildPyramid(nGZCompGeom::TriangleSet &set)
    {
        static constexpr Vec3 kCorners[5] = {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}, {0, 0, 2}};
        static constexpr uint16_t kFaces[6][3] = {{0, 1, 4}, {1, 2, 4}, {2, 3, 4}, {3, 0, 4}, {0, 2, 1}, {0, 3, 2}};
        set.Resize(5, 6);
        for (uint16_t i = 0; i < 5; ++i) set.SetVertex(i, &kCorners[i]);
        for (int32_t i = 0; i < 6; ++i) set.SetTriangle(i, kFaces[i][0], kFaces[i][1], kFaces[i][2]);
        set.Build();
    }

    void Triangles()
    {
        using namespace nGZCompGeom;
        cTriangleSetShape &pyramid = *cTriangleSetShape::Create();
        pyramid.AddRef();
        TriangleSet &set = *pyramid.ShapeData();
        BuildPyramid(set);
        mReport.Equal("the pyramid's tree has a node less than triangles", uint32_t(set.mTree.mNodes.size()), 5);
        Digest tree;
        for (const AABBTreeNode &node : set.mTree.mNodes) {
            tree.Add(&node.box.half.x, 3);
            tree.Add(&node.centre.x, 3);
            tree.Add(node.left);
            tree.Add(node.right);
        }
        mReport.Equal("the pyramid's tree", tree, "40:67356b6674365a8f");
        BoundBox box;
        pyramid.GetBoundBox(&box);
        mReport.Floats("the pyramid's box", &box.min.x, {-1, -1, 0, 1, 1, 2});

        float t = -1;
        const Ray3 down{{{0.25f, 0.125f, 5}, {0, 0, -1}}}, past{{{1.5f, 0, 5}, {0, 0, -1}}};
        mReport.Equal("a ray down meets the pyramid", pyramid.FirstHitRay(&t, &down), true);
        mReport.Float("where it meets the face", t, 3.5f);
        mReport.Equal("a ray beside it does not", pyramid.IntersectsRay(&past), false);

        const FrameMath here = At(0, 0, 0), beside = At(1.5f, 0, 0), apart = At(1.5f, 0, 1.5f);
        mReport.Equal("two pyramids side by side overlap", SetMeetsSetTest(&set, &here, &set, &beside), true);
        mReport.Equal("a pyramid past the other's slope is clear", SetMeetsSetTest(&set, &here, &set, &apart), false);
        const Cuboid block{{0.5f, 0.5f, 0.5f}};
        const FrameMath atTop = At(0, 0, 2), atShoulder = At(1.25f, 1.25f, 1.5f);
        mReport.Equal("a block over the top meets it", SetMeetsCuboidTest(&set, &here, &block, &atTop), true);
        mReport.Equal("a block at its shoulder is clear", SetMeetsCuboidTest(&set, &here, &block, &atShoulder), false);
        pyramid.Release();
    }
    static nGZCompGeom::FrameMath At(float x, float y, float z)
    {
        nGZCompGeom::FrameMath frame{};
        frame.mFlags = 1;
        frame.mMatrix[0] = frame.mMatrix[4] = frame.mMatrix[8] = 1;
        frame.mOffset[0] = x;
        frame.mOffset[1] = y;
        frame.mOffset[2] = z;
        return frame;
    }

    // ---- tile maths ----

    void FixedPoint()
    {
        const float position[2] = {12.75f, -3.0000153f};
        int32_t fixed[2];
        worldmath::FloatsToFixed16(fixed, position);
        mReport.Equal("a position in 16.16", Report::List(fixed), "835584 -196609");
        const int32_t stored[2] = {0x18000, -0x4000};
        float back[2];
        worldmath::Fixed16ToFloats(back, stored);
        mReport.Floats("16.16 as floats", back, {1.5f, -0.25f});

        const int32_t tile[3] = {5, -7, 2};
        int8_t bytes[3];
        worldmath::TileToBytes(bytes, tile);
        mReport.Equal("a tile as bytes: y, x and the level counted from 1",
                      Report::List(std::vector<int>(bytes, bytes + 3)),
                      "-7 5 3");
        const float rough[3] = {1.13f, 2.87f, 4.5f};
        float snapped[3];
        worldmath::SnapToQuarters(snapped, rough);
        mReport.Floats("a position to quarters of a tile", snapped, {1.25f, 2.75f, 4.5f});
    }

    void Facings()
    {
        float angles[4];
        for (int32_t i = 0; i < 4; ++i) angles[i] = worldmath::FacingAngle(i * 2 - 1);
        mReport.Floats("facings as angles", angles, {0.7853982f, -0.7853982f, -2.3561945f, -3.926991f});
        std::vector<int32_t> notches, facings;
        for (int32_t eighth = -9; eighth <= 9; ++eighth) {
            const float angle = float(eighth) * 0.7853982f + 0.01f;
            notches.push_back(worldmath::AngleToNotch(angle));
            facings.push_back(worldmath::AngleToFacing(angle));
        }
        mReport.Equal("angles as notches", Report::List(notches), "3 2 1 0 7 6 5 4 3 2 1 0 7 6 5 4 3 2 1");
        mReport.Equal("angles as facings", Report::List(facings), "1 0 -1 -2 -3 4 3 2 1 0 -1 -2 -3 4 3 2 1 0 -1");
        float turn[4];
        worldmath::FacingQuaternion(turn, 3);
        mReport.Floats("facing 3 as a quaternion", turn, {0, 0, 0.9238795f, -0.38268352f});
    }

    void Quadrants()
    {
        // Every quarter by the middles of a 4 by 4 grid, those on the diagonals included.
        std::vector<int32_t> quarters;
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
                quarters.push_back(worldmath::QuadrantOfPoint((float(x) + 0.5f) / 4, (float(y) + 0.5f) / 4));
        mReport.Equal("the quarters of a tile", Report::List(quarters), "1 8 8 4 1 1 4 4 1 2 2 4 2 2 2 2");

        const nTSWorld::WorldPoint point{6.9f, 3.5f, 1};
        worldmath::TileQuadrant tile{};
        worldmath::PositionToTileQuadrant(&tile, &point.x);
        mReport.Equal("a position's tile and quarter", Text(tile), "6 3 1 4");
        float centre[3];
        worldmath::QuadrantCentre(centre, &tile);
        mReport.Floats("the quarter's middle", centre, {6.8333335f, 3.5f, Bits(0x1)});

        std::string walk;
        for (uint32_t step = 0; step < 3; ++step) {
            worldmath::TileQuadrant next = tile;
            worldmath::StepQuadrantTile(&next, &tile, step);
            walk += Text(next) + "; ";
        }
        mReport.Equal("the quarters around it", walk, "6 3 1 8; 6 3 1 2; 7 3 1 1; ");
        std::vector<int32_t> opposite;
        for (const int quarter : {1, 2, 4, 8, 3, 6, 9, 12, 15, 5})
            opposite.push_back(worldmath::OppositeQuadrant(int8_t(quarter)));
        mReport.Equal("opposite quarters", Report::List(opposite), "4 8 1 2 12 9 6 3 15 255");
    }

    static std::string Text(const worldmath::TileQuadrant &tile)
    {
        return Report::List(std::vector<int32_t>{tile.x, tile.y, tile.level, tile.quadrant});
    }

    void Edges()
    {
        // The six edges of a tile, each drawn both ways: the edge's cell, its first form and the quarters beside it.
        static constexpr float kEnds[6][4] = {{4, 7, 5, 7}, {4, 7, 4, 8}, {4, 8, 5, 8},
                                              {5, 7, 5, 8}, {4, 7, 5, 8}, {4, 8, 5, 7}};
        Digest edges;
        std::string masks;
        for (const auto &end : kEnds)
            for (const bool reversed : {false, true}) {
                nTSWorld::WorldPoint ends[2] = {{end[0], end[1], 1}, {end[2], end[3], 1}};
                if (reversed) std::swap(ends[0], ends[1]);
                int32_t cell[5];
                worldrect::CellOfRect(cell, &ends[0].x);
                float canonical[6];
                worldrect::CanonicalSegment(canonical, &ends[0].x);
                worldmath::TileQuadrant beside{};
                worldrect::SegmentToQuadrants(&beside, &ends[0].x);
                for (const int32_t word : cell) edges.Add(word);
                edges.Add(canonical, 6);
                masks += std::to_string(cell[3]) + "/" + std::to_string(beside.quadrant) + " ";
            }
        mReport.Equal("a tile's edges and the quarters beside them", masks,
                      "4/2 1/8 2/1 8/4 4/2 1/8 2/1 8/4 32/12 32/3 16/9 16/6 ");
        mReport.Equal("a tile's edges as cells and segments", edges, "132:48d5568762dd4291");

        const nTSWorld::WorldPoint wall[2] = {{2, 0, 0}, {2, 4, 0}};
        const auto crosses = [&wall](float fromX, float fromY, float toX, float toY) {
            const float from[2] = {fromX, fromY}, to[2] = {toX, toY}, direction[2] = {toX - fromX, toY - fromY};
            return worldmath::SegmentCrossesPath(&wall[0].x, from, to, direction);
        };
        mReport.Equal("a path through a wall crosses it", crosses(0, 1, 4, 3), true);
        mReport.Equal("a path round a wall's end does not", crosses(0, 5, 4, 5), false);
        mReport.Equal("a path short of a wall does not", crosses(0, 1, 1.5f, 1), false);
    }

    Report &mReport;
};

} // namespace golden
