// EA iSND mixer: playing a stream faster or slower at the same pitch. The tempo is a length: at 2 a sound takes twice
// as long. The source is taken in blocks of StreamNode::blockFrames samples. A block is played as it is, or some of it
// (about half a block, the offset) is played twice when the offset is positive and left out when it is negative,
// whichever keeps the node nearer to the length wanted. A cross-fade covers the seam.
#include "audio/EaSoundMixerInternal.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace isnd {

namespace {

void CopySamples(float *to, const float *from, int count)
{
    std::memcpy(to, from, size_t(count) * sizeof(float));
}

} // namespace

// 0xed8e2: count samples that go over from one place in the source to |offset| samples further on, or for a positive
// offset from there back. The source is in two parts, count samples in the first.
void CrossFade(int offset, const float *from, const float *to, float *out, int count)
{
    double weight = offset > 0 ? 1.0 : 0.0; // of the later samples
    const double step = (offset > 0 ? -1.0 : 1.0) / count;
    const int shift = std::abs(offset);
    const auto mix = [&weight, step](float early, float late) {
        const float mixed = float((1.0 - weight) * early + weight * late);
        weight += step;
        return mixed;
    };
    for (int i = shift; i < count; ++i) *out++ = mix(from[i - shift], from[i]);
    for (int i = 0; i < shift; ++i) *out++ = mix(from[count - shift + i], to[i]);
}

// 0xed973: the offset for the next block, 0 to play it as it is. The stream has a hint for every step, by how much the
// best offset is more than half a block; position is how much too short what was made so far is.
int NextOffset(const uint8_t **deltas, float *position, int blockFrames, float tempo)
{
    const int jump = blockFrames / 2 + **deltas;
    double stay;
    float move;
    if (tempo < 1.0f) {
        const float used = float(double(tempo) * blockFrames);
        stay = double(blockFrames) + *position - used;
        move = float(double(2 * blockFrames - jump) + *position - (double(used) + used));
    } else {
        const double used = double(tempo) * blockFrames;
        stay = double(blockFrames) + *position - used;
        move = float(double(jump + blockFrames) + *position - float(used));
    }
    if (std::fabs(stay) < std::fabs(move)) {
        ++*deltas;
        *position = float(stay);
        return 0;
    }
    *position = move;
    *deltas += tempo < 1.0f ? 2 : 1;
    return tempo < 1.0f ? -jump : jump;
}

// 0xeda69: makes the next ready samples, using up one block of the source or, with some left out, two.
void LoadBlock(StreamNode *node, int offset, const float **in)
{
    const int count = node->blockFrames;
    const float *first = *in, *second = *in + count;
    if (node->keptFrames > 0) {
        first = node->kept;
        second = *in;
    }
    if (offset < 0) {
        CrossFade(offset, first, second, node->ready, count);
        CopySamples(node->ready + count, second - offset, count + offset);
        node->framesLeft -= 2 * count;
        node->readyFrames = 2 * count + offset;
        *in = second + count;
    } else {
        if (offset == 0) {
            CopySamples(node->ready, first, count);
        } else {
            CopySamples(node->ready, first, offset);
            CrossFade(offset, first, second, node->ready + offset, count);
        }
        node->framesLeft -= count;
        node->readyFrames = count + offset;
        *in = second;
    }
    node->keptFrames = 0;
    node->readyPosition = 0;
}

// 0xedb53: hands out what is ready, up to the frames that are left to make.
int TakeReady(StreamNode *node, float **out, int *frames)
{
    const int count = std::min(*frames, node->readyFrames);
    CopySamples(*out, node->ready + node->readyPosition, count);
    node->readyPosition += count;
    node->readyFrames -= count;
    *frames -= count;
    *out += count;
    return count;
}

// 0xedb96: how many samples of the source Stretch will read for so many frames.
int InputNeeded(const StreamNode *node, int frames)
{
    if (frames <= node->readyFrames) return 0;
    const int count = node->blockFrames;
    const uint8_t *deltas = node->deltas;
    float position = node->position;
    int missing = frames - node->readyFrames, left = node->framesLeft, needed = 0, offset = 0;
    while (missing > 0 && left >= count) {
        offset = left < 2 * count ? 0 : NextOffset(&deltas, &position, count, node->tempo);
        const int read = offset < 0 ? 2 * count : count;
        needed += read;
        left -= read;
        missing = std::max(missing - (read + offset), 0);
    }
    if (offset > 0) needed += count; // the block after a repeat is read with it, and kept
    if (missing > 0) needed += std::min(missing, left);
    return std::max(needed - node->keptFrames, 0);
}

// 0xedc4e: returns how many samples it made, less than asked for at the end of the sound.
int Stretch(StreamNode *node, int frames, const float *in, float *out)
{
    int made = TakeReady(node, &out, &frames);
    if (frames <= 0) return made;
    const int count = node->blockFrames;
    int offset = 0;
    while (frames > 0 && node->framesLeft >= count) {
        offset = node->framesLeft < 2 * count ? 0 : NextOffset(&node->deltas, &node->position, count, node->tempo);
        LoadBlock(node, offset, &in);
        made += TakeReady(node, &out, &frames);
    }
    if (offset > 0) {
        CopySamples(node->kept, in, count);
        node->keptFrames = count;
        in += count;
    }
    if (frames > 0) { // less than a block is left
        const int rest = std::min(frames, node->framesLeft);
        CopySamples(out, in, rest);
        node->framesLeft -= rest;
        made += rest;
    }
    return made;
}

// 0xedd31: returns 0 while the player's packets don't have the samples it needs.
int __cdecl ProcessStream(MixNode *base, int frames, float *scratch, float *out, int /*port*/)
{
    constexpr int kFramesAfterEnd = 200; // asked of the source once the sound is over, which should have none
    constexpr int kSpareBytes = 8;       // in front of the samples: a decoder may write there
    StreamNode *const node = static_cast<StreamNode *>(base);
    MixNode *const source = node->next;
    if (node->framesLeft == 0) return source->process(source, kFramesAfterEnd, out, scratch, node->port);

    const int needed = InputNeeded(node, frames);
    if (node->packetPlayer >= 0 && needed > QueuedFrames(node->packetPlayer)) return 0;
    float *in = scratch;
    if (needed > 0) {
        if (needed * int(sizeof(float)) > node->bufferBytes) {
            // DEVIATION(ub-fix): 0xedd31 doesn't count the spare bytes, so with needed % 64 == 63 the last sample would lie
            // 4 bytes past the block's end.
            constexpr int kSpareSamples = kSpareBytes / int(sizeof(float));
            void *buffer = node->buffer;
            GrowArray(&buffer, &node->bufferCapacity, ((needed + kSpareSamples) & ~63) + 64, sizeof(float));
            node->buffer = static_cast<uint8_t *>(buffer);
            in = reinterpret_cast<float *>(node->buffer + kSpareBytes);
        }
        const int made = source->process(source, needed, out, in, node->port);
        if (made <= 0) return made;
    }
    const int made = Stretch(node, frames, in, out);
    if (made < frames) ClearMemory(out + made, (frames - made) * int(sizeof(float)));
    return frames;
}

// 0xede0b
void __cdecl FreeStream(MixNode *base)
{
    StreamNode *const node = static_cast<StreamNode *>(base);
    if (!node->buffer) return;
    HeapFree(node->buffer);
    node->buffer = nullptr;
    node->bufferCapacity = 0;
}

} // namespace isnd
