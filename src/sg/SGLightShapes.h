#pragma once
// The bound shapes the point and spot lights embed, and what their OnLightChanged bodies share (lane OT, scenegraph N2).
//
// A point light's bound is a nGZCompGeom::cTranslatedSphereShape embedded at +0x70 (the radius and centre) and a spot
// light's a cTranslatedConeShape at +0x80 (the radius, the half height and the position). Slot 37 of the light hands the
// shape out (GetBoundShape) to the shape code (collision, the lighting manager); the lights write the shapes' data
// directly.
#include <cstddef>
#include <cstdint>

#include "compgeom/ConvexShapes.h"

namespace nGZSceneGraph {

// The spot light's cone for a range and its two angles (0xa48540's and 0xa4a370's tail): half height range / 2, radius
// tan((falloffAngle + coneAngle) / 2) * range, the position (0, 0, -range / 2) (the apex sits at -range / 2 along z, the
// base half a range in front).
void FitSpotCone(nGZCompGeom::TranslatedCone &cone, float range, float falloffAngle, float coneAngle);

// The setting "lightRadianceRangeCutoff" of the configuration service (framework slot 5 with service
// 0xac1887e / iid 0x4bb0d269, the settings object's slot 9), 0.5 when it has none. The point and spot lights read it on
// every OnLightChanged. With no settings object the original calls through null (ORIGINAL-BUG style: so does this).
class RadianceCutoff {
public:
    RadianceCutoff();
    ~RadianceCutoff();
    RadianceCutoff(const RadianceCutoff &) = delete;
    RadianceCutoff &operator=(const RadianceCutoff &) = delete;
    float Value() const { return mValue; }

private:
    void *mSettings = nullptr; // held until the end of OnLightChanged (ScopedRef::ReleaseObject, as the original)
    float mValue = 0.5f;
};

// The reach of a light (the same in the point and spot lights): r = |colour * intensity| / cutoff; 0 when r <= 1, 10000
// for a falloff <= 0, else sqrt((r - 1) / falloff) (0 when that is not positive). NaN follows the compare instructions
// the original uses (comiss: unordered goes to the computing branch).
float LightRange(const float *colour, float intensity, float falloff, float cutoff);

// |colour|: the squares summed in float, the root taken in double and rounded back.
float LightColorLength(const float *colour);

} // namespace nGZSceneGraph
