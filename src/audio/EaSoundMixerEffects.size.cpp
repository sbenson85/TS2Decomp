// EA iSND mixer: the effect buses. An effect is a graph of nodes built from a preset the game supplies; each bus runs
// a list of them on what its voices send to it.
#include "audio/EaSoundMixerInternal.h"

#include <algorithm>

namespace isnd {

namespace {

// The fields of a node record: the type, the speakers it feeds, then 16-bit big-endian parameters.
constexpr int kRecordSpeakers = 1;

void FreeBlock(void *block)
{
    if (block) HeapFree(block);
}

// A record's parameter as 24.8 fixed point.
int FixedParam(const uint8_t *record, int offset) { return ReadBigEndian(record + offset, 2) * 256; }
int Param(const uint8_t *record, int offset) { return ReadBigEndian(record + offset, 2); }

void InitializeFromRecord(MixNode *node, const uint8_t *record, int rate)
{
    const int fixedRate = rate * 256;
    switch (record[0]) {
    case kNodeBusInput: InitializeBusInput(static_cast<BusInputNode *>(node)); break;
    case kNodeOnePole: {
        const OnePoleParams params = {FixedParam(record, 4), fixedRate, Param(record, 6)};
        InitializeOnePole(static_cast<OnePoleNode *>(node));
        SetOnePole(static_cast<OnePoleNode *>(node), &params);
        break;
    }
    case kNodeFirLowpass: {
        const FirCutoffParams params = {FixedParam(record, 2), fixedRate};
        InitializeFirLowpass(static_cast<FirNode *>(node));
        SetFirLowpass(static_cast<FirNode *>(node), &params);
        break;
    }
    case kNodeFirHighpass: {
        const FirCutoffParams params = {FixedParam(record, 2), fixedRate};
        InitializeFir(static_cast<FirNode *>(node));
        SetFirHighpass(static_cast<FirNode *>(node), &params);
        break;
    }
    case kNodeFirBandpass: {
        const FirBandParams params = {FixedParam(record, 4), FixedParam(record, 6), fixedRate};
        InitializeFir(static_cast<FirNode *>(node));
        SetFirBandpass(static_cast<FirNode *>(node), &params);
        break;
    }
    case kNodeResonator: {
        const ResonatorParams params = {FixedParam(record, 2), fixedRate, FixedParam(record, 4), Param(record, 6)};
        InitializeResonator(static_cast<ResonatorNode *>(node));
        SetResonator(static_cast<ResonatorNode *>(node), &params);
        break;
    }
    case kNodeGain: {
        const GainParams params = {Param(record, 2)};
        InitializeGain(static_cast<GainNode *>(node));
        SetGain(static_cast<GainNode *>(node), &params);
        break;
    }
    case kNodeAllpass: {
        const AllpassParams params = {Param(record, 2), fixedRate, FixedParam(record, 4)};
        InitializeAllpass(static_cast<AllpassNode *>(node));
        SetAllpass(static_cast<AllpassNode *>(node), &params);
        break;
    }
    case kNodeSum: InitializeSum(static_cast<SumNode *>(node)); break;
    case kNodeSplit: InitializeSplit(static_cast<SplitNode *>(node)); break;
    default: break;
    }
}

const uint8_t *SkipNodeRecords(const uint8_t *record, int count)
{
    for (; count > 0; --count) record += kEffectRecordSizes[*record];
    return record;
}

} // namespace

// 0xeccad
int ReadBigEndian(const uint8_t *bytes, int size)
{
    int value = 0;
    for (int i = 0; i < size; ++i) value = value << 8 | bytes[i];
    switch (size) {
    case 1: return int8_t(value);
    case 2: return int16_t(value);
    case 3: return value > 0x7fffff ? value - 0x1000000 : value;
    default: return value;
    }
}

// ---- buses ----

// 0xeabd6
void InitializeEffects()
{
    const int buses = EffectBusCount();
    const int bytes = buses * int(sizeof(float *) + sizeof(int) + sizeof(float));
    BusBuffers() = static_cast<float **>(HeapAllocate(bytes));
    BusActive() = reinterpret_cast<int *>(BusBuffers() + buses);
    BusTails() = reinterpret_cast<float *>(BusActive() + buses);
    ClearMemory(BusBuffers(), bytes);
    BusEffects() = static_cast<Effect **>(HeapAllocate(buses * int(sizeof(Effect *))));
    ClearMemory(BusEffects(), buses * int(sizeof(Effect *)));
    EffectsReady() = 1;
}

// 0xeac40: ORIGINAL-BUG: 0xeac40 leaves the nodes of effects still loaded, and the buses' sample buffers, in the heap;
// the whole work buffer is given up right after.
void ShutDownEffects()
{
    if (!EffectsReady()) return;
    HeapFree(BusBuffers());
    for (int bus = 0; bus < EffectBusCount(); ++bus) {
        for (Effect *effect = BusEffects()[bus]; effect;) {
            Effect *const next = effect->next;
            HeapFree(effect);
            effect = next;
        }
    }
    HeapFree(BusEffects());
    EffectsReady() = 0;
}

// 0xeb0d3
Effect *CreateBusEffect(const EffectBus *bus, const EffectPreset *preset)
{
    EnterCritical();
    Effect *const effect = CreateEffect(CurrentSettings().options.sampleRate, int(bus->index), preset);
    LeaveCritical();
    return effect;
}

// 0xeb0ff
int RemoveBusEffect(const EffectBus *bus)
{
    EnterCritical();
    const int status = RemoveEffect(int(bus->index), bus->effect);
    LeaveCritical();
    return status;
}

// 0xeb151
int ApplyBusLevel(const EffectBus *bus, int speaker)
{
    if (bus->device != 0) return kErrorBadDevice;
    if (speaker == -1) {
        for (int output = 0; output < kMaxChannels; ++output) SetEffectLevel(output, bus->level[output], bus->effect);
    } else {
        SetEffectLevel(OutputForSpeaker(speaker), bus->level[speaker], bus->effect);
    }
    return 0;
}

// 0xeafb7
void InstallMixTap() { MixTap() = &SendToMixTap; }

// ---- effects ----

// 0xeac9b: adds an effect to the front of the bus's list. A preset without a graph for this many outputs is used with
// the graph for the next lower number that has one.
Effect *CreateEffect(int rate, int bus, const EffectPreset *preset)
{
    if (!BusEffects()[bus]) BusBuffers()[bus] = static_cast<float *>(HeapAllocate(kBlockBytes));
    Effect *const effect = static_cast<Effect *>(HeapAllocate(sizeof(Effect)));
    if (!effect) return nullptr;
    effect->next = BusEffects()[bus];
    BusEffects()[bus] = effect;
    effect->preset = *preset;

    int layout = CurrentMixer().outputs;
    while (ReadBigEndian(effect->preset.nodeCounts[layout - 1], 4) == 0) --layout;
    effect->layout = layout;
    effect->layoutCopy = layout;

    // Past the graphs for fewer outputs.
    const uint8_t *records = reinterpret_cast<const uint8_t *>(preset + 1);
    for (int i = 0; i < layout - 1; ++i) {
        records = SkipNodeRecords(records, ReadBigEndian(effect->preset.nodeCounts[i], 4));
        records += ReadBigEndian(effect->preset.connectionCounts[i], 4) * int(sizeof(EffectConnection));
    }
    NodeRecords() = records;
    records = SkipNodeRecords(records, ReadBigEndian(effect->preset.nodeCounts[layout - 1], 4));
    ConnectionRecords() = reinterpret_cast<const EffectConnection *>(records);

    BuildEffect(rate, preset, bus, effect);
    EffectProcessor() = &RunEffects;
    BusActive()[bus] = 1;
    return effect;
}

// 0xeadfe
int RemoveEffect(int bus, Effect *effect)
{
    DestroyEffectNodes(bus, effect);
    for (Effect **link = &BusEffects()[bus]; *link; link = &(*link)->next) {
        if (*link != effect) continue;
        *link = effect->next;
        HeapFree(effect);
        break;
    }
    if (!BusEffects()[bus]) {
        BusActive()[bus] = 0;
        FreeBlock(BusBuffers()[bus]);
        BusBuffers()[bus] = nullptr;
    }
    return 0;
}

// 0xeaea0
void SetEffectLevel(int output, float level, Effect *effect)
{
    effect->targetGains[output] = level;
    effect->gainsDirty = 1;
}

// 0xea424
int EffectPort(int layout, int outputs, int speaker) { return kEffectPorts[layout - 1][outputs - 1][speaker - 1]; }

// 0xecd85: joins an output (1 or 2) of one node to a free input (1 or 2) of another; -1 when that is taken.
int ConnectNodes(MixNode *from, MixNode *to, int output, int input)
{
    if (output != 1 && output != 2) return -1;
    if (input != 1 && input != 2) return -1;
    if (to->inputs[input - 1]) return -1;
    from->outputs[output - 1] = to;
    to->inputs[input - 1] = from;
    to->port = uint8_t(output);
    return 0;
}

// 0xea7a7
void BuildEffect(int rate, const EffectPreset * /*preset*/, int bus, Effect *effect)
{
    constexpr int kPortBytes = (kMaxChannels + 1) * int(sizeof(MixNode *));
    effect->ports = static_cast<MixNode **>(HeapAllocate(kPortBytes));
    ClearMemory(effect->ports, kPortBytes);
    const int layout = effect->layout, outputs = CurrentMixer().outputs;
    const int nodeCount = ReadBigEndian(effect->preset.nodeCounts[layout - 1], 4);
    effect->nodes = static_cast<MixNode **>(HeapAllocate(nodeCount * int(sizeof(MixNode *))));

    const uint8_t *record = NodeRecords();
    for (int i = 0; i < nodeCount; ++i, record += kEffectRecordSizes[record[0]]) {
        const int size = kEffectNodeSizes[record[0]];
        MixNode *const node = static_cast<MixNode *>(HeapAllocate(size));
        effect->nodes[i] = node;
        ClearMemory(node, size);
        InitializeFromRecord(node, record, rate);
        const int speakers = record[kRecordSpeakers];
        if (speakers == 0) continue;
        if (record[0] == kNodeSplit) { // one speaker for each output
            effect->ports[EffectPort(layout, outputs, speakers & 0xf)] = node;
            effect->ports[EffectPort(layout, outputs, speakers >> 4)] = node;
        } else {
            effect->ports[EffectPort(layout, outputs, speakers)] = node;
        }
    }

    const EffectConnection *connection = ConnectionRecords();
    const int connectionCount = ReadBigEndian(effect->preset.connectionCounts[layout - 1], 4);
    for (int i = 0; i < connectionCount; ++i, ++connection)
        ConnectNodes(effect->nodes[ReadBigEndian(connection->from, 4)], effect->nodes[ReadBigEndian(connection->to, 4)],
                     connection->output, connection->input);

    IdleBlocks() = kIdleBlocksAtRest;
    ClearMemory(BusBuffers()[bus], kBlockBytes);
    effect->busInput = 0;
    for (record = NodeRecords(); record[0] != kNodeBusInput; record += kEffectRecordSizes[record[0]])
        ++effect->busInput;
    for (int output = 0; output < kMaxChannels; ++output) {
        effect->gains[output] = 1.0f;
        effect->targetGains[output] = 1.0f;
    }
    effect->gainsDirty = 0;
}

// 0xea6c9
void DestroyEffectNodes(int bus, Effect *effect)
{
    if (!BusActive()[bus]) return;
    const int nodeCount = ReadBigEndian(effect->preset.nodeCounts[effect->layout - 1], 4);
    for (int i = 0; i < nodeCount; ++i) {
        MixNode *const node = effect->nodes[i];
        if (node->destroy) {
            node->destroy(node);
            node->destroy = nullptr;
        }
        HeapFree(node);
        effect->nodes[i] = nullptr;
    }
    FreeBlock(effect->nodes);
    effect->nodes = nullptr;
    std::fill_n(effect->ports, kMaxChannels, nullptr);
    FreeBlock(effect->ports);
    effect->ports = nullptr;
    ClearMemory(BusBuffers()[bus], kBlockBytes);
}

} // namespace isnd
