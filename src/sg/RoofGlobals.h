// The roof meshes' constant data: names of the mesh groups and material subsets, and the diagonal roofs' step matrix.
// The original keeps each in a .data cell (a const char * or floats) that the program only ever reads (checked in Ghidra
// over every cross-reference of 0x100f964, 0x100fd94, 0x100fd98, 0x100fd9c, 0x100fdb8, 0x100fde0 and 0x100f97c), so they
// are constants here. Their values are the cells' bytes in the image.
#pragma once

namespace nTSSG::roofdata {

// Name cells (each a pointer to a string in .rdata).
constexpr const char *kFirstSubset = "subset0";                  // cell 0x100f964: the top's group
constexpr const char *kLowerSubset = "subsetlower";              // cell 0x100fd94
constexpr const char *kRoofStripSubset = "subsetroofstrip";      // cell 0x100fd98
constexpr const char *kRoofUpperStripSubset = "subsetroofupperstrip"; // cell 0x100fd9c
constexpr const char *kRoofSnowMaterial = "RoofSnowMaterial";    // cell 0x100fdb8: the snow's material subset
// The round roofs' (src/sg/cRoundRoof.cpp, lane 261212r) group and material names; cells read only (Ghidra, every
// cross-reference of 0x100fda0 .. 0x100fdb4).
constexpr const char *kDiagonalStripSubset = "subsetroofdiagonalstrip"; // cell 0x100fda0: the octagon's corner strips
constexpr const char *kRoofUnderMaterial = "RoofUnder";            // cell 0x100fda4
constexpr const char *kRoofTrimMaterial = "RoofTrim";              // cell 0x100fda8
constexpr const char *kRoofTopMaterial = "RoofTop";                // cell 0x100fdac
constexpr const char *kRoofEdgesMaterial = "RoofEdges";            // cell 0x100fdb0
constexpr const char *kRoofStripsMaterial = "RoofMaterialStrips";  // cell 0x100fdb4

// The 2 x 2 matrix at 0x100fde0 that turns a diagonal roof's grid steps ((m0, m1) is the step along a column, (m2, m3) the step along a row).
constexpr float kDiagonalStep[4] = {0.25f, 0.25f, -0.25f, 0.25f};

// The snow corner's normal (0x100f97c) and the zero vector (0x10da514, zero in the image and never written).
constexpr float kSnowCornerVector[3] = {0.0f, 1.0f, 0.0f};
constexpr float kZeroVector[3] = {0.0f, 0.0f, 0.0f};

} // namespace nTSSG::roofdata
