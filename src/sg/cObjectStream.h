#pragma once
// nTSSG::cObject's ReadFromStream (primary slot 3, 0x25dd70) and the helpers it uses, lane 261126t: the object's
// model, skins, materials, placement, node transforms and morph weights read back from a persist record's stream. A
// material attribute's name may be "<material>-cutout-<cutout>" (the material, then the subset's cutout texture).
//
// The bodies are members of two helper classes in sg/cObjectStream.cpp (an ObjectReader and an ObjectWriter over the
// object's data); cObjectStreamAdapters is the hook ABI of the game's functions, which take the object as `this`.
#include "rz/cRZString.h"

#include <cstdint>
#include <string>

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
}

namespace nTSSG {

struct cObjectMembers; // sg/cObject.h

struct cObjectStreamAdapters {
    // 0x25dd70 (__thiscall on the object, ret 4): cObject's primary slot 3. The stream holds the object kind
    // 0xfa1c39f7, a version (0xc-0x11; anything else, or another kind, answers false) and an unused string, then:
    // - the model: before 0xd its name and an unused word, from 0xd the object's skins undone; from 0xe the model's
    //   name (empty: the owner's model, which also stands in when the named one does not load);
    // - the skins (signed count): name, kind (0x11 on; else 0xc), then their material attributes (name, subset), each
    //   applied to the skin (sg/cObjectStream.cpp ReadMaterial; '#' names resolved through the persist system);
    // - from 0xf the object's translation and rotation (cITransformNode slots 64 / 65);
    // - the named nodes' transforms (before 0xf with an unused float);
    // - from 0x10 the morph weights (channel, morph, weight), sent to every node with that morph.
    // True once the version is accepted.
    static uint8_t __fastcall ReadFromStream(cObjectMembers *self, void *, ifaces::cIGZIStream *stream);

    // 0x264930 (__thiscall on the object, ret 4): cObject's primary slot 4 (also cIObject slot 100), version 0x11 of
    // what ReadFromStream reads: the kind and version, "cObject", the model name; the object's own skins (name, word,
    // and the name map's names and keys); its transform; the bones (a cFindBonesTraversal, skipping flag 0xf) by tag
    // with their transforms; the morph weights (each distinct channel / morph pair once, case-insensitively, across
    // the composition nodes of the object's tree, the first node's weight kept).
    // Always true (al = 1).
    static uint8_t __fastcall WriteToStream(cObjectMembers *self, void *, ifaces::cIGZOStream *stream);

    // 0x2574c0 (__thiscall, ret 4, returns out): a cRZString built on the raw memory `out` from a copy of `text` (the
    // game's vtable, refcount 0).
    static cRZString *__fastcall ConstructRZStringFromStd(cRZString *out, void *, const std::string *text);
};

// 0x25d390 (__cdecl): `text` split at its first "-cutout-": `rest` takes the whole text (its slot 4, FromChar) and
// keeps what follows the delimiter, `head` gets what came before it (or "" when there is no delimiter). True when
// `head` is not empty (its slot 7, Strlen).
bool __cdecl SplitCutoutName(const char *text, cRZString *head, cRZString *rest);

} // namespace nTSSG
