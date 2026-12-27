#pragma once
// EA iSND mixer: the decoders. For each encoding there are three nodes: one plays samples in memory once, one loops
// them, and one plays the packets of a packet player.
#include "audio/EaSoundMixerInternal.h"

#include <new>

namespace isnd {

// ---- XA: blocks of 28 samples, each predicted from the two before it ----

constexpr int kXaBlockFrames = 28;

class XaDecoder {
public:
    struct History {
        float last;
        float beforeLast;
    };

    XaDecoder();                                                // 0xf10c5
    // Does nothing and returns -1 while there are frames left to decode, or without data.
    int Start(const uint8_t *data, uint32_t bytes, int frames); // 0xf0cf5
    // Decodes up to so many frames and moves *out past them. Returns how many there were. Two floats in front of *out
    // must be writable (DecodeXaBlocks).
    int Decode(float **out, int frames);                        // 0xf0d21, which leaves *out to its callers
    History GetHistory() const;                                 // 0xf0e1c
    void SetHistory(const History *history);                    // 0xf0e45

    struct State {
        int count; // frames left to decode, in whole blocks
        History history;
        const uint8_t *in;
        float *out;
    };

private:
    using BlockDecoder = void(__cdecl *)(State *state);

    void DecodeBlocks(int frames, float *out);

    BlockDecoder decodeBlocks_;
    int leftover_ = 0;       // frames of block_ not handed out
    int remaining_ = 0;      // frames
    uint32_t bytes_ = 0;     // of the data; no reader
    const float *leftoverFrames_;
    float unused14_[4];      // room for what DecodeXaBlocks writes in front of the block
    float block_[kXaBlockFrames];
    State state_;
};
static_assert(sizeof(XaDecoder) == 0xa8);

void DecodeRawXaBlock(XaDecoder::State *state);           // 0xf0e5d
void __cdecl DecodeXaBlocks(XaDecoder::State *state);     // 0xf0fd0
void __cdecl DecodeXaBlocksSse(XaDecoder::State *state);  // 0xf0edb

// ---- MicroTalk: the speech codec of src/audio/MicroTalkDecoder.h, whose own copy of it makes integers ----

class MicroTalkStream {
public:
    static constexpr int kFrameSamples = 432, kSubframeSamples = kFrameSamples / 4;
    static constexpr int kOrder = 12; // of the filter
    static constexpr int kHistorySamples = 324;

    // What goes on from one stretch of data to the next.
    struct Carry {
        uint32_t bits;
        int available;   // samples decoded but not handed out
        int readsHeader; // the next stretch begins with the codec's settings
    };

    // Reads bits from the lowest one of a byte up.
    struct BitReader {
        const uint8_t *data; // the byte after those in bits
        uint32_t bits;
        int count;           // 8 or more between two reads

        uint32_t Read(int length); // 0xefe0f
        void Skip(int length);     // 0xefe47
    };

    MicroTalkStream();                                          // 0xf0a7c
    int Start(const uint8_t *data, uint32_t bytes, int frames); // 0xf0ab7: like XaDecoder::Start
    int Decode(float **out, int frames);                        // 0xf0b74: the same
    Carry GetCarry() const;                                     // 0xf0b18
    void SetCarry(const Carry *carry);                          // 0xf0b49
    // Whether each frame has a byte in front that says if raw samples come before the coded ones.
    void SetHasRawSamples(int hasRawSamples);                   // 0xf0b67

    void ReadHeader(const uint8_t *data, int readsSettings);    // 0xf0708
    void DecodeFrame();                                         // 0xf07cf
    void Synthesize(int offset, int blocks);                    // 0xf0030: blocks of 12 samples of the frame, in place

private:
    void ReadSubframe(int index, bool multipulse);
    void ReadRawSamples();

    static constexpr uint8_t kRawMarker = 0xee;

    BitReader reader_;
    uint32_t halfRate_;          // only every second pulse is in the stream
    int multipulseThreshold_;
    float gains_[64];
    float reflection_[kOrder];
    float filterHistory_[kOrder];
    float history_[kHistorySamples]; // the samples before the frame, for the pitch
    float samples_[kFrameSamples];
    int available_ = 0;
    const uint8_t *frameStart_;
    float *out_;
    int16_t rawCount_ = 0;
    int16_t rawOffset_ = 0;
    int remaining_ = 0;      // frames
    uint32_t bytes_ = 0;     // of the data; no reader
    int readsHeader_ = 0;
    int rawPending_ = 0;     // the next frame has raw samples
    int hasRawSamples_ = 1;
};
static_assert(sizeof(MicroTalkStream) == 0xd68);

// 0xefe7a: writes every stride-th of a subframe's pulses.
void ReadExcitation(MicroTalkStream::BitReader *reader, bool multipulse, float *out, int stride);
// 0xeffa4: the coefficients that predict a sample from those before it.
void ReflectionToPrediction(const float *reflection, float *prediction); // [kOrder] each

// ---- the nodes ----
// Those with a position give it to the mixer, in frames from the start of the sound. A sound that comes in packets has
// none.

struct PcmOnceNode : MixNode {
    const uint8_t *samples;
    uint32_t position;
    uint32_t frameCount;
    int is16Bit;
};
struct PcmLoopNode : MixNode {
    const uint8_t *samples;
    uint32_t position;
    int loopStart;
    uint32_t loopEnd; // the last frame of the loop
    int is16Bit;
};
struct PcmPacketsNode : MixNode {
    const uint8_t *samples;
    int frames; // of the packet
    int position;
    int player;
    int undelivered; // frames made since the player was last told
    uint8_t is16Bit;
    uint8_t channel;

    int Decode(float **out, int count);
    bool NextPacket();
};
static_assert(sizeof(PcmOnceNode) == 0x2c && sizeof(PcmLoopNode) == 0x30 && sizeof(PcmPacketsNode) == 0x34);

struct XaOnceNode : MixNode {
    XaDecoder *decoder;
    const uint8_t *samples;
    int frameCount;
    int position;
};
struct XaLoopNode : MixNode {
    XaDecoder *decoder;
    int position;
    int loopStart;
    int loopEnd; // the last frame of the loop
    const uint8_t *loopSamples; // the loop, encoded on its own, in revision 2 and later
    int revision;
    // Revision 1 and before: the loop starts and ends anywhere in the one run of blocks.
    struct {
        const uint8_t *samples;
        uint32_t frameCount;
        int historyKept;
        int started;
        int loopStart;
        int loopEnd;
        XaDecoder::History history; // before the block the loop starts in
    } inPlace;
};
struct XaPacketsNode : MixNode {
    XaDecoder *decoder;
    const uint8_t *samples;
    int frames;
    int position;
    int revision;
    int player;
    int undelivered;
    uint8_t channel;

    int Decode(float **out, int count);
    bool NextPacket();
};
static_assert(sizeof(XaOnceNode) == 0x2c && sizeof(XaLoopNode) == 0x54 && sizeof(XaPacketsNode) == 0x3c);

struct MicroTalkOnceNode : MixNode {
    uint32_t frameCount;
    uint32_t position;
    int revision;
    MicroTalkStream *decoder;
};
struct MicroTalkLoopNode : MixNode {
    MicroTalkStream *decoder;
    int position;
    int loopStart;
    int loopEnd; // the last frame of the loop
    const uint8_t *loopSamples;
};
struct MicroTalkPacketsNode : MixNode {
    const uint8_t *samples;
    int frames;
    int player;
    int undelivered;
    int16_t position;
    int revision;
    MicroTalkStream *decoder;
    uint8_t channel;

    int Decode(float **out, int count);
    bool NextPacket();
};
static_assert(sizeof(MicroTalkOnceNode) == 0x2c && sizeof(MicroTalkLoopNode) == 0x30);
static_assert(sizeof(MicroTalkPacketsNode) == 0x3c);

void __cdecl InitializePcmOnce(MixNode *node, DecoderParams *params);          // 0xef708
void __cdecl InitializePcmLoop(MixNode *node, DecoderParams *params);          // 0xef64b
void __cdecl InitializePcmPackets(MixNode *node, DecoderParams *params);       // 0xef599
void __cdecl InitializeXaOnce(MixNode *node, DecoderParams *params);           // 0xef476
void __cdecl InitializeXaLoop(MixNode *node, DecoderParams *params);           // 0xef384
void __cdecl InitializeXaPackets(MixNode *node, DecoderParams *params);        // 0xef182
void __cdecl InitializeMicroTalkOnce(MixNode *node, DecoderParams *params);    // 0xeefd5
void __cdecl InitializeMicroTalkLoop(MixNode *node, DecoderParams *params);    // 0xeecdc
void __cdecl InitializeMicroTalkPackets(MixNode *node, DecoderParams *params); // 0xeef04

int __cdecl ProcessPcmOnce(MixNode *node, int frames, float *scratch, float *out, int port);          // 0xef67c
int __cdecl ProcessPcmLoop(MixNode *node, int frames, float *scratch, float *out, int port);          // 0xef5e0
int __cdecl ProcessPcmPackets(MixNode *node, int frames, float *scratch, float *out, int port);       // 0xef4d6
int __cdecl ProcessXaOnce(MixNode *node, int frames, float *scratch, float *out, int port);           // 0xef417
int __cdecl ProcessXaLoop(MixNode *node, int frames, float *scratch, float *out, int port);           // 0xef1ef
int __cdecl ProcessXaPackets(MixNode *node, int frames, float *scratch, float *out, int port);        // 0xef078
int __cdecl ProcessMicroTalkOnce(MixNode *node, int frames, float *scratch, float *out, int port);    // 0xeef72
int __cdecl ProcessMicroTalkLoop(MixNode *node, int frames, float *scratch, float *out, int port);    // 0xeec47
int __cdecl ProcessMicroTalkPackets(MixNode *node, int frames, float *scratch, float *out, int port); // 0xeed74

// ---- what the files of the encodings share ----

// 0xeec3f, or 0xef46e for XaOnceNode
template <class Node> int __cdecl PositionOf(const MixNode *node)
{
    return int(static_cast<const Node *>(node)->position);
}

// 0xeecc9, 0xeeef1 for MicroTalkPacketsNode and 0xeefc2 for MicroTalkOnceNode
template <class Node> void __cdecl FreeDecoder(MixNode *node) { DecoderFree()(static_cast<Node *>(node)->decoder); }

template <class Decoder> Decoder *NewDecoder()
{
    void *const memory = DecoderAllocate()(sizeof(Decoder));
    return memory ? new (memory) Decoder : nullptr;
}

// The packet player whose sound the mixer channel plays.
inline int PlayerOf(const DecoderParams &params) { return FindPacketPlayer(LeadingVoice(params.channel)); }

// Makes a packet node's samples, from as many packets as it takes; silence follows the last one there is. Returns the
// frames that come from packets, which the player is told about at the next call.
template <class Node> int DecodePackets(Node &node, int frames, float *out)
{
    if (node.undelivered != 0) {
        PacketFramesPlayed(node.player, node.channel, node.undelivered);
        node.undelivered = 0;
    }
    while (frames > 0) {
        const int made = node.Decode(&out, frames);
        node.undelivered += made;
        frames -= made;
        if (frames > 0 && !node.NextPacket()) {
            if (node.undelivered != 0) ClearMemory(out, frames * int(sizeof(float)));
            break;
        }
    }
    return node.undelivered;
}

} // namespace isnd
