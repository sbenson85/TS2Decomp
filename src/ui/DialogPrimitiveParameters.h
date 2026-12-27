#pragma once
#include <cstdint>

// The parameters of the dialog primitive (SimAntics opcode 0x24), as the object dialogs' Bind reads them: which texts
// the dialog has and where they come from. A text entry is an entry of string table 0x12d; the file with the table is
// the script's own, the object's or the globals'.
#pragma pack(push, 1)
struct DialogPrimitiveParameters {
    // mFlags. The five from the arguments take the entry from an argument of the target object in place of the one here.
    static constexpr uint8_t kTextsFromObjectFile = 0x01;
    static constexpr uint8_t kMessageFromArgument = 0x02;
    static constexpr uint8_t kFirstLabelFromArgument = 0x04;
    static constexpr uint8_t kSecondLabelFromArgument = 0x08;
    static constexpr uint8_t kTitleFromArgument = 0x10;
    static constexpr uint8_t kThirdLabelFromArgument = 0x20;
    static constexpr uint8_t kTextsFromGlobals = 0x40;

    // mOptions
    static constexpr uint8_t kIgnoreAnswer = 0x01;
    static constexpr uint8_t kNotModal = 0x80;

    // What the picture beside the message shows (bits 1 to 3 of mOptions).
    enum class Icon : uint8_t {
        kStackObject = 0, // or what the texts' tokens named last
        kNone = 1,
        kNeighbor = 2, // the neighbour whose id is the stack object's
        kScriptOwner = 3,
        kNamed = 4,
    };

    uint8_t mNotRead0[4];
    uint8_t mThirdLabelLow; // +0x04
    uint8_t mIconName;      // +0x05
    uint8_t mThirdLabelHigh; // +0x06
    uint8_t mFirstLabel;    // +0x07
    uint8_t mSecondLabel;   // +0x08
    uint8_t mType;          // +0x09
    uint8_t mTitle;         // +0x0a
    uint8_t mOptions;       // +0x0b
    uint8_t mFlags;         // +0x0c
    uint8_t mNotReadD[4];
    uint16_t mMessage;      // +0x11

    uint32_t GetThirdLabel() const { return static_cast<uint32_t>(mThirdLabelHigh << 8 | mThirdLabelLow); }
    Icon GetIcon() const { return static_cast<Icon>(mOptions >> 1 & 7); }
    bool HasFlag(uint8_t flag) const { return (mFlags & flag) != 0; }
    bool HasOption(uint8_t option) const { return (mOptions & option) != 0; }
};
#pragma pack(pop)
static_assert(sizeof(DialogPrimitiveParameters) == 0x13);
