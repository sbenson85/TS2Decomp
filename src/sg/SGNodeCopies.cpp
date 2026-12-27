#include "sg/SGNodeCopies.h"

#include <new>

namespace nGZSceneGraph {

cCompositionTreeNode *__fastcall SGNodeCopiesAdapters::ConstructCompositionTreeNode(void *memory, void *)
{
    return ::new (memory) cCompositionTreeNode;
}

cTransformNode *__fastcall SGNodeCopiesAdapters::ConstructTransformNode(void *memory, void *)
{
    return ::new (memory) cTransformNode;
}

} // namespace nGZSceneGraph
