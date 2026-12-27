// A cTSObject's object arrays: slots 265-275 (field map and conventions: src/ts/cTSObject.h).
//
// An object keeps a list of word arrays (mObjectArrays) and, per array, one cursor word (mObjectArrayCursors) that
// tree primitives step through it with. Every index is the low word of its argument, taken as signed: a negative
// index, or one past the end, finds nothing (null, 0, or no write). The cursor-based slots (271 / 272) check the
// array index against the list of arrays only in the original, then read the array's cursor unchecked; ours also
// checks it against the cursor list (an object read from a save can hold fewer cursors than arrays: cTSObject::Read,
// 0x53b0b0, fills the cursor list without resizing it), so a missing cursor finds nothing instead of reading past it.
#include "ts/cTSObject.h"

#include <cstdint>
#include <vector>

namespace {

bool InRange(int16_t index, size_t size)
{
    return index >= 0 && static_cast<size_t>(index) < size;
}

} // namespace

TSObjectWordArray *cTSObject::GetCinematicTarget(int16_t array)
{
    if (!InRange(array, mObjectArrays.size())) return nullptr;
    return &mObjectArrays[array];
}

int32_t cTSObject::GetCinematicTargetCount()
{
    return static_cast<int32_t>(mObjectArrays.size());
}

int16_t *cTSObject::GetObjectArrayElementPtr(int16_t array, int16_t element)
{
    if (!InRange(array, mObjectArrays.size())) return nullptr;
    TSObjectWordArray &words = mObjectArrays[array];
    if (!InRange(element, words.size())) return nullptr;
    return &words[element];
}

int16_t cTSObject::GetObjectArrayElement(int16_t array, int16_t element)
{
    if (!InRange(array, mObjectArrays.size())) return 0;
    const TSObjectWordArray &words = mObjectArrays[array];
    if (!InRange(element, words.size())) return 0;
    return words[element];
}

int16_t *cTSObject::GetObjectArrayCursorPtr(int16_t array)
{
    if (!InRange(array, mObjectArrayCursors.size())) return nullptr;
    return &mObjectArrayCursors[array];
}

void cTSObject::SetObjectArrayCursor(int16_t array, int16_t cursor)
{
    if (InRange(array, mObjectArrayCursors.size())) mObjectArrayCursors[array] = cursor;
}

int16_t *cTSObject::GetObjectArrayCursorElementPtr(int16_t array)
{
    if (!InRange(array, mObjectArrays.size())) return nullptr;
    if (!InRange(array, mObjectArrayCursors.size())) return nullptr;
    TSObjectWordArray &words = mObjectArrays[array];
    const int16_t cursor = mObjectArrayCursors[array];
    if (!InRange(cursor, words.size())) return nullptr;
    return &words[cursor];
}

void cTSObject::SetObjectArrayCursorElement(int16_t array, int16_t value)
{
    if (!InRange(array, mObjectArrays.size())) return;
    if (!InRange(array, mObjectArrayCursors.size())) return;
    TSObjectWordArray &words = mObjectArrays[array];
    const int16_t cursor = mObjectArrayCursors[array];
    if (InRange(cursor, words.size())) words[cursor] = value;
}

int16_t cTSObject::GetObjectArraySize(int16_t array)
{
    if (!InRange(array, mObjectArrays.size())) return 0;
    return static_cast<int16_t>(mObjectArrays[array].size());
}

int16_t cTSObject::GetObjectArrayCursor(int16_t array)
{
    if (!InRange(array, mObjectArrayCursors.size())) return 0;
    return mObjectArrayCursors[array];
}

void cTSObject::SetObjectArrayElement(int16_t array, int16_t element, int16_t value)
{
    if (!InRange(array, mObjectArrays.size())) return;
    TSObjectWordArray &words = mObjectArrays[array];
    if (InRange(element, words.size())) words[element] = value;
}
