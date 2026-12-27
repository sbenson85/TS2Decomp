#pragma once
// The slots of nGZSceneGraph::cGeometryDataContainer's cIGeometryDataContainer face (vtable 0xe73224, object + 0x2c)
// that the differential tests hold one by one, as adapters at their old addresses, and the virtual base's thunks
// (vtable 0xe73314). The bodies are in src/sg/cGeometryDataContainer.cpp; the class is cGeometryDataContainerClass.h.
#include "sg/cGeometryDataContainerClass.h"

#include <cstdint>

namespace nGZSceneGraph {

struct cGeometryDataContainerAdapters {
    static uint32_t __fastcall CountElements(cIGeometryDataContainer *face, void *)
    {
        return static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::CountElements();
    }
    static uint32_t __fastcall CountLinkages(cIGeometryDataContainer *face, void *)
    {
        return static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::CountLinkages();
    }
    static uint32_t __fastcall CountNamePairs(cIGeometryDataContainer *face, void *)
    {
        return static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::CountNamePairs();
    }
    static uint32_t __fastcall CountTransforms(cIGeometryDataContainer *face, void *)
    {
        return static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::CountTransforms();
    }
    static uint32_t __fastcall CountGroups(cIGeometryDataContainer *face, void *)
    {
        return static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::CountGroups();
    }
    static bool __fastcall LinkageHas(cIGeometryDataContainer *face, void *, uint32_t index, uint32_t which)
    {
        return static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::LinkageHas(index, which);
    }
    static const char *__fastcall GetNameSecond(cIGeometryDataContainer *face, void *, uint32_t index)
    {
        return static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::GetNameSecond(index);
    }
    static const char *__fastcall GetNameFirst(cIGeometryDataContainer *face, void *, uint32_t index)
    {
        return static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::GetNameFirst(index);
    }
    static cGeometryLinkageHeader *__fastcall GetLinkageHeader(cIGeometryDataContainer *face, void *, cGeometryLinkageHeader *out, uint32_t index)
    {
        return static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::GetLinkageHeader(out, index);
    }
    static cGeometryGroupInfo *__fastcall GetGroupInfo(cIGeometryDataContainer *face, void *, cGeometryGroupInfo *out, uint32_t index)
    {
        return static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::GetGroupInfo(out, index);
    }
    static cGeometryElementHeader *__fastcall GetElementHeader(cIGeometryDataContainer *face, void *, cGeometryElementHeader *out, uint32_t index)
    {
        return static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::GetElementHeader(out, index);
    }
    static void __fastcall SetElementSetFormat(cIGeometryDataContainer *face, void *, uint32_t index, uint32_t value)
    {
        static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::SetElementSetFormat(index, value);
    }
    static void __fastcall SetLinkageElement(cIGeometryDataContainer *face, void *, uint32_t index, uint32_t position, uint16_t element)
    {
        static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::SetLinkageElement(index, position, element);
    }
    static void __fastcall SetLinkageReferencedSize(cIGeometryDataContainer *face, void *, uint32_t index, uint32_t value)
    {
        static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::SetLinkageReferencedSize(index, value);
    }
    static cGeometryTransform *__fastcall GetTransform(cIGeometryDataContainer *face, void *, cGeometryTransform *out, uint32_t index)
    {
        return static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::GetTransform(out, index);
    }
    static void __fastcall ClearLinkageAliases(cIGeometryDataContainer *face, void *, uint32_t index, uint32_t which)
    {
        static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::ClearLinkageAliases(index, which);
    }
    static void __fastcall SetGroupVertexIndicesAndDrawOrder(cIGeometryDataContainer *face, void *, uint32_t index, const uint16_t *data, uint32_t count, int32_t drawOrder)
    {
        static_cast<cGeometryDataContainer *>(face)->cGeometryDataContainer::SetGroupVertexIndicesAndDrawOrder(index, data, count, drawOrder);
    }

    // The virtual base's thunks: `sub ecx, [ecx-4]; sub ecx, 0x50; jmp body`. The vtordisp below `this` leads to the
    // cSGResource part's face (object + 0x30) that the body takes as `this`.
    static int32_t __fastcall CompareIdentity(uint8_t *thunkThis, void *, void *other); // 0xa70bac -> 0xa3c3d0
    static void *__fastcall GetVirtualBase(uint8_t *thunkThis, void *, void *arg);      // 0xa72c76 -> 0xa3c720
    static void *__fastcall CopyKeyTo(uint8_t *thunkThis, void *, void *out);           // 0xa72c98 -> 0xa3c770
    static void __fastcall SetFlag(uint8_t *thunkThis, void *, uint8_t value);          // 0xa72d0f -> 0xa3c870
    static uint8_t __fastcall SetResource(uint8_t *thunkThis, void *, void *resource);  // 0xa72eee -> 0xa3cdd0
};

} // namespace nGZSceneGraph
