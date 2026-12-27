#pragma once

#include "sg/cBaseSGRoof.h"
#include "world/cBaseRoofType.h"

namespace nTSSG {

uint8_t GridHipEdgesOf(const nTSWorld::tRoofObject &roof, uint32_t column, uint32_t row);
uint8_t HalfHipEdgesOf(const nTSWorld::tRoofObject &roof, uint32_t column, uint32_t row);
uint8_t MansardHipEdgesOf(const nTSWorld::tRoofObject &roof, uint32_t column, uint32_t row);

template <class Scene, class Type>
class cSceneRoof : public Scene, public Type {
public:
    using RoofType = Type;
    using Type::Type;
    using Scene::AddRef;
    using Scene::Release;
    using Scene::QueryInterface;
    using Scene::RefCount;
    using Scene::RemoveRef;

    static constexpr uint32_t kSize = sizeof(Scene) + sizeof(Type);
    float HeightAt(float x, float y) override { return Type::InterpolatedHeight(x, y, 0.0f); }
    const std::vector<float> *GetHeights() override { return &this->mHeights; }
    const nTSWorld::tRoofObject *GetRoofObject() override { return this; }

protected:
    void BuildRoof(uint32_t id, uint8_t hasEaves)
    {
        this->InitializeRoof(*this, id, hasEaves);
        Type::ResizeHeights();
        Type::BuildHeights();
    }
};

} // namespace nTSSG
