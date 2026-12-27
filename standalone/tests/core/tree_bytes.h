#pragma once
// A behavior tree (BHAV) as the bytes of its record, and back.
#include "game/vtable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/cRZSerializableStream.h"
#include "simantics/cTSBehaviorTree.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace golden {

struct TreeRelease {
    void operator()(cTSBehaviorTree *tree) const { tree->Release(); }
};
using TreePointer = std::unique_ptr<cTSBehaviorTree, TreeRelease>;

inline TreePointer NewTree()
{
    TreePointer tree(cTSBehaviorTree::Create());
    tree->AddRef();
    return tree;
}

inline std::vector<uint8_t> TreeBytes(cTSBehaviorTree &tree)
{
    cRZSerializableStream stream(1);
    tree.Write(As<ifaces::cIGZOStream>(stream.GetOStream()));
    return {stream.GetData(), stream.GetData() + stream.GetDataSize()};
}

inline bool ReadTree(cTSBehaviorTree &tree, const std::vector<uint8_t> &bytes)
{
    cRZSerializableStream stream(1);
    stream.GetOStream()->SetVoid(bytes.data(), static_cast<uint32_t>(bytes.size()));
    return tree.Read(As<ifaces::cIGZIStream>(stream.GetIStream()));
}

} // namespace golden
