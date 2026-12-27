// Our compiler's tables of the uber outlet base (lane 261122s; tests/vtable_faces.h): the base's constructor and
// destructor store them, so the lifetime tests record a word that is one of them as the image's table of the same face.
#pragma once

#include "anim_channels_fixture.h"
#include "vtable_faces.h"

#include <cstring>

namespace outfaces {

// MSVC names each vftable by the base path that introduced it: the behaviour template's primary (+0), the persist
// referent (+0xc, the class's own unqualified name), the cIExtension face reached through the template's virtual base
// (+0xf8), cIGZUnknown (+0xe4) and the outlet face (+0xec). The slots test checks each against its face.
#define OUTFACES_TABLES(X)                                                                                                 \
    X(OutletVtPrimary,                                                                                                     \
      "??_7cChannelUberOutlet@nGZSceneDBAnim@@6B?$cAbstractBehaviorTypeST@VcExtensionV@nGZSceneGraph@@"                     \
      "UcExtensionBehaviorTraits@2@@nGZEvent@@@",                                                                          \
      0xe67c7c)                                                                                                            \
    X(OutletVtPersist, "??_7cChannelUberOutlet@nGZSceneDBAnim@@6B@", 0xe67c84)                                            \
    X(OutletVtUnknown, "??_7cChannelUberOutlet@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe67ca4)                               \
    X(OutletVtFace, "??_7cChannelUberOutlet@nGZSceneDBAnim@@6BcIChannelUberOutlet@1@@", 0xe67cb4)                         \
    X(OutletVtExtension,                                                                                                   \
      "??_7cChannelUberOutlet@nGZSceneDBAnim@@6B?$cAbstractBehaviorTypeMT@VcExtensionV@nGZSceneGraph@@"                     \
      "UcExtensionBehaviorTraits@2@@nGZEvent@@@",                                                                          \
      0xe67d30)                                                                                                            \
    OUTFACES_INTERFACE_TABLES(X)                                                                                           \
    OUTFACES_ATTRIBUTE_TABLES(X)                                                                                           \
    OUTFACES_Q_TABLES(X)                                                                                                   \
    OUTFACES_XYZ_TABLES(X)

// The interfaces' own tables, which a most-derived constructor stores while it builds the virtual bases (the image's
// constructors store the same words before the extension base part runs).
#define OUTFACES_INTERFACE_TABLES(X)                                                                                       \
    X(OutletIGZUnknown, "??_7cIGZUnknown@@6B@", 0xd9b428)                                                                  \
    X(OutletIOutlet, "??_7cIChannelUberOutlet@nGZSceneDBAnim@@6B01@@", 0xe63bdc)                                           \
    X(OutletIOutletUnknown, "??_7cIChannelUberOutlet@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe63c58)                          \
    X(OutletIExtension, "??_7cIExtension@nGZSceneGraph@@6B@", 0xdb3310)                                                    \
    X(OutAttrIAttribute, "??_7cIChannelUberOutletAttribute@nGZSceneDBAnim@@6B@", 0xe640b8)                                    \
    X(OutAttrIAttributeUnknown, "??_7cIChannelUberOutletAttribute@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe640dc)                \
    X(OutAttrIAttributeOutlet, "??_7cIChannelUberOutletAttribute@nGZSceneDBAnim@@6BcIChannelUberOutlet@1@@", 0xe640ec)

// cChannelUberOutletAttribute (lane 261122s): six vftables (the persist referent named by its base class) and the
// three vbtables (+0x4 on the extension's path, +0x148 the outlet face's, +0x154 the attribute face's).
#define OUTFACES_ATTRIBUTE_TABLES(X)                                                                                       \
    X(OutAttrVtPrimary,                                                                                                       \
      "??_7cChannelUberOutletAttribute@nGZSceneDBAnim@@6B?$cAbstractBehaviorTypeST@VcExtensionV@nGZSceneGraph@@"            \
      "UcExtensionBehaviorTraits@2@@nGZEvent@@@",                                                                          \
      0xe64168)                                                                                                            \
    X(OutAttrVtPersist, "??_7cChannelUberOutletAttribute@nGZSceneDBAnim@@6BcChannelUberOutlet@1@@", 0xe64170)               \
    X(OutAttrVtUnknown, "??_7cChannelUberOutletAttribute@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64190)                        \
    X(OutAttrVtOutlet, "??_7cChannelUberOutletAttribute@nGZSceneDBAnim@@6BcIChannelUberOutlet@1@@", 0xe641a0)                \
    X(OutAttrVtFace, "??_7cChannelUberOutletAttribute@nGZSceneDBAnim@@6BcIChannelUberOutletAttribute@1@@", 0xe6421c)         \
    X(OutAttrVtExtension,                                                                                                     \
      "??_7cChannelUberOutletAttribute@nGZSceneDBAnim@@6B?$cAbstractBehaviorTypeMT@VcExtensionV@nGZSceneGraph@@"            \
      "UcExtensionBehaviorTraits@2@@nGZEvent@@@",                                                                          \
      0xe64240)                                                                                                            \
    X(OutAttrVbt, "??_8cChannelUberOutletAttribute@nGZSceneDBAnim@@7BcExtension@nGZSceneGraph@@@", 0xe642ac)                 \
    X(OutAttrVbtOutlet, "??_8cChannelUberOutletAttribute@nGZSceneDBAnim@@7BcIChannelUberOutlet@1@@", 0xe642c0)               \
    X(OutAttrVbtFace, "??_8cChannelUberOutletAttribute@nGZSceneDBAnim@@7BcIChannelUberOutletAttribute@1@@", 0xe642c8)

// cChannelUberOutletQ (lane 261122s): the interface's three tables, the class's six vftables and three vbtables (+0x4,
// +0x104 the outlet face's, +0x110 the quaternion face's).
#define OUTFACES_Q_TABLES(X)                                                                                               \
    X(OutQI, "??_7cIChannelUberOutletQ@nGZSceneDBAnim@@6B@", 0xe63c68)                                                     \
    X(OutQIUnknown, "??_7cIChannelUberOutletQ@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe63c74)                                 \
    X(OutQIOutlet, "??_7cIChannelUberOutletQ@nGZSceneDBAnim@@6BcIChannelUberOutlet@1@@", 0xe63c84)                         \
    X(OutQVtPrimary,                                                                                                       \
      "??_7cChannelUberOutletQ@nGZSceneDBAnim@@6B?$cAbstractBehaviorTypeST@VcExtensionV@nGZSceneGraph@@"                   \
      "UcExtensionBehaviorTraits@2@@nGZEvent@@@",                                                                          \
      0xe63d00)                                                                                                            \
    X(OutQVtPersist, "??_7cChannelUberOutletQ@nGZSceneDBAnim@@6BcChannelUberOutlet@1@@", 0xe63d08)                         \
    X(OutQVtUnknown, "??_7cChannelUberOutletQ@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe63d28)                                 \
    X(OutQVtOutlet, "??_7cChannelUberOutletQ@nGZSceneDBAnim@@6BcIChannelUberOutlet@1@@", 0xe63d38)                         \
    X(OutQVtFace, "??_7cChannelUberOutletQ@nGZSceneDBAnim@@6BcIChannelUberOutletQ@1@@", 0xe63db4)                          \
    X(OutQVtExtension,                                                                                                     \
      "??_7cChannelUberOutletQ@nGZSceneDBAnim@@6B?$cAbstractBehaviorTypeMT@VcExtensionV@nGZSceneGraph@@"                   \
      "UcExtensionBehaviorTraits@2@@nGZEvent@@@",                                                                          \
      0xe63dc0)                                                                                                            \
    X(OutQVbt, "??_8cChannelUberOutletQ@nGZSceneDBAnim@@7BcExtension@nGZSceneGraph@@@", 0xe63e2c)                          \
    X(OutQVbtOutlet, "??_8cChannelUberOutletQ@nGZSceneDBAnim@@7BcIChannelUberOutlet@1@@", 0xe63e40)                        \
    X(OutQVbtFace, "??_8cChannelUberOutletQ@nGZSceneDBAnim@@7BcIChannelUberOutletQ@1@@", 0xe63e48)

// cChannelUberOutletXYZ (lane 261122s): the interface's three tables, the class's six vftables and three vbtables
// (+0x4, +0xfc the outlet face's, +0x108 the translation face's).
#define OUTFACES_XYZ_TABLES(X)                                                                                             \
    X(OutXyzI, "??_7cIChannelUberOutletXYZ@nGZSceneDBAnim@@6B@", 0xe63e94)                                                 \
    X(OutXyzIUnknown, "??_7cIChannelUberOutletXYZ@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe63e9c)                             \
    X(OutXyzIOutlet, "??_7cIChannelUberOutletXYZ@nGZSceneDBAnim@@6BcIChannelUberOutlet@1@@", 0xe63eac)                     \
    X(OutXyzVtPrimary,                                                                                                     \
      "??_7cChannelUberOutletXYZ@nGZSceneDBAnim@@6B?$cAbstractBehaviorTypeST@VcExtensionV@nGZSceneGraph@@"                 \
      "UcExtensionBehaviorTraits@2@@nGZEvent@@@",                                                                          \
      0xe63f28)                                                                                                            \
    X(OutXyzVtPersist, "??_7cChannelUberOutletXYZ@nGZSceneDBAnim@@6BcChannelUberOutlet@1@@", 0xe63f30)                     \
    X(OutXyzVtUnknown, "??_7cChannelUberOutletXYZ@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe63f50)                             \
    X(OutXyzVtOutlet, "??_7cChannelUberOutletXYZ@nGZSceneDBAnim@@6BcIChannelUberOutlet@1@@", 0xe63f60)                     \
    X(OutXyzVtFace, "??_7cChannelUberOutletXYZ@nGZSceneDBAnim@@6BcIChannelUberOutletXYZ@1@@", 0xe63fdc)                    \
    X(OutXyzVtExtension,                                                                                                   \
      "??_7cChannelUberOutletXYZ@nGZSceneDBAnim@@6B?$cAbstractBehaviorTypeMT@VcExtensionV@nGZSceneGraph@@"                 \
      "UcExtensionBehaviorTraits@2@@nGZEvent@@@",                                                                          \
      0xe63fe4)                                                                                                            \
    X(OutXyzVbt, "??_8cChannelUberOutletXYZ@nGZSceneDBAnim@@7BcExtension@nGZSceneGraph@@@", 0xe64050)                      \
    X(OutXyzVbtOutlet, "??_8cChannelUberOutletXYZ@nGZSceneDBAnim@@7BcIChannelUberOutlet@1@@", 0xe64064)                    \
    X(OutXyzVbtFace, "??_8cChannelUberOutletXYZ@nGZSceneDBAnim@@7BcIChannelUberOutletXYZ@1@@", 0xe6406c)

} // namespace outfaces
VTFACES_TABLES(OUTFACES_TABLES);

// The base's replacements call the extension base part's destructor (0xa3b880) and IsKindOf (0xa3c130) as C++ calls to
// cExtension's members, so the tests' stand-ins patch those members (names the linker resolves to the decorated ones; a
// wrong decoration fails the link).
#pragma comment(linker, "/alternatename:_OUTFACES_cExtension_Destructor=??1cExtension@nGZSceneGraph@@UAE@XZ")
#pragma comment(linker, "/alternatename:_OUTFACES_cExtension_IsKindOf=?IsKindOf@cExtension@nGZSceneGraph@@UAE_NI@Z")
extern "C" const uint8_t OUTFACES_cExtension_Destructor, OUTFACES_cExtension_IsKindOf;

namespace outfaces {

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(OUTFACES_TABLES, w, w); }

// anfx::Words with each word mapped through VtWord.
inline void MappedWords(anfx::Blob &blob, const void *at, size_t bytes)
{
    for (size_t i = 0; i + 4 <= bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(at) + i, 4);
        blob.push_back(VtWord(w));
    }
}

} // namespace outfaces
