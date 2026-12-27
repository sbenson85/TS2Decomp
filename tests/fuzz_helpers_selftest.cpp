// Self-tests of tests/fuzz_helpers.h: the environment's seeds, the narrow answers, the scenario witnesses, and the sequence
// runner (it must find a planted difference, name its seed and step, and shorten the sequence). No original code runs here.
#include "fuzz_helpers.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {

void Expect(difftest::Context &ctx, bool ok, const char *what, const std::string &detail = "")
{
    ++ctx.cases;
    if (!ok) ctx.Fail("%s %.300s", what, detail.c_str());
}

// The environment's three variables, set for a scope and put back: the run may have its own.
class Environment {
public:
    Environment(const char *offset, const char *scale, const char *only)
    {
        const char *values[] = {offset, scale, only};
        for (size_t i = 0; i < std::size(kNames); ++i) {
            char text[64];
            const DWORD length = GetEnvironmentVariableA(kNames[i], text, sizeof text);
            if (length && length < sizeof text) saved_[i] = text;
            SetEnvironmentVariableA(kNames[i], values[i]);
        }
    }
    ~Environment()
    {
        for (size_t i = 0; i < std::size(kNames); ++i)
            SetEnvironmentVariableA(kNames[i], saved_[i] ? saved_[i]->c_str() : nullptr);
    }
    Environment(const Environment &) = delete;
    Environment &operator=(const Environment &) = delete;

private:
    static constexpr const char *kNames[] = {"TS2_SEED_OFFSET", "TS2_FUZZ_SCALE", "TS2_FUZZ_ONLY"};
    std::optional<std::string> saved_[3];
};

std::vector<uint32_t> All(const fuzz::Seeds &seeds)
{
    std::vector<uint32_t> out;
    for (const uint32_t seed : seeds) out.push_back(seed);
    return out;
}

// A stack of numbers. The faulty one, once 7 was pushed, pops 100 too much whenever it holds three numbers or more.
struct Op {
    enum Kind { Push, Pop, Sum } kind;
    uint32_t value;
};
struct Stack {
    bool faulty;
    std::vector<uint32_t> numbers;
    bool poisoned = false;
};
Op DrawOp(std::mt19937 &rng, uint32_t) { return {Op::Kind(rng() % 3), rng() % 10}; }
std::string OpText(const Op &op)
{
    return op.kind == Op::Push ? "Push " + std::to_string(op.value) : op.kind == Op::Pop ? "Pop" : "Sum";
}
uint32_t Apply(Stack &s, const Op &op)
{
    uint32_t sum = 0;
    switch (op.kind) {
    case Op::Push:
        s.numbers.push_back(op.value);
        s.poisoned |= op.value == 7;
        return uint32_t(s.numbers.size());
    case Op::Pop:
        if (s.numbers.empty()) return 0;
        sum = s.numbers.back() + (s.faulty && s.poisoned && s.numbers.size() >= 3 ? 100 : 0);
        s.numbers.pop_back();
        return sum;
    case Op::Sum:
        for (const uint32_t number : s.numbers) sum += number;
        return sum;
    }
    return 0;
}

} // namespace

DIFF_TEST(FuzzHelpers_Seeds, 0)
{
    {
        const Environment plain(nullptr, nullptr, nullptr);
        Expect(ctx, fuzz::SeedOffset() == 0 && fuzz::SeedCount(3) == 3, "the defaults are not 0 and 1");
        Expect(ctx, All(fuzz::Seeds(3)) == std::vector<uint32_t>{0, 1, 2} && All(fuzz::Seeds(2, 10)) == std::vector<uint32_t>{10, 11},
               "the default seeds");
        Expect(ctx, All(fuzz::Seeds(2, 0xffffffffu)) == std::vector<uint32_t>{0xffffffffu, 0}, "seeds past the last one");
    }
    {
        const Environment moved("100", "2", nullptr);
        Expect(ctx, All(fuzz::Seeds(2, 10)) == std::vector<uint32_t>{110, 111, 112, 113}, "moved and multiplied seeds");
    }
    {
        const Environment single("100", "5", "0x2a");
        const fuzz::Seeds seeds(50);
        Expect(ctx, All(seeds) == std::vector<uint32_t>{42} && seeds.size() == 1, "TS2_FUZZ_ONLY is not the seed itself");
    }
    const Environment nothing(nullptr, "0", nullptr);
    Expect(ctx, fuzz::SeedCount(3) == 3, "a scale of 0 runs nothing");
    const Environment huge(nullptr, "0xffffffff", nullptr);
    Expect(ctx, fuzz::SeedCount(3) == 0xffffffffu, "the count wrapped round");
    for (const char *wrong : {"", "abc", "12x", "-1", " 1", "4294967296"})
        Expect(ctx, !fuzz::detail::Number(wrong), "taken for a number:", wrong);
}

DIFF_TEST(FuzzHelpers_DirtyAnswers, 0)
{
    static_assert(fuzz::DirtyBool(true) == 0xab01u && fuzz::DirtyBool(false) == 0xab00u);
    static_assert(fuzz::DirtyBool(false, 0x122) == 0x22ab00u && fuzz::DirtyByte(0xfe, 3) == 0x3abfeu);
    // What it is for: a caller that reads all of eax takes "no" for "yes", one that reads al does not.
    using WholeFn = uint32_t (*)();
    using BoolFn = bool (*)();
    const WholeFn answer = [] { return fuzz::DirtyBool(false, 9); };
    volatile WholeFn slot = answer; // (volatile: called, not folded)
    const WholeFn called = slot;
    Expect(ctx, called() != 0, "eax is clean");
    Expect(ctx, !reinterpret_cast<BoolFn>(called)(), "al is not the answer");
}

DIFF_TEST(FuzzHelpers_Witnesses, 0)
{
    difftest::Context probe{ctx.image};
    Expect(ctx, fuzz::RequireOccurred(probe, "it", 1) && fuzz::RequireOccurred(probe, "it", 5, 5) &&
                    fuzz::RequireBothRan(probe, "it", 1, 9) && probe.failures.empty(),
           "a scenario that took place fails");
    Expect(ctx, !fuzz::RequireOccurred(probe, "a child was adopted", 0) && probe.failures.size() == 1 &&
                    probe.failures[0].find("a child was adopted") != std::string::npos,
           "a scenario that never took place passes");
    Expect(ctx, !fuzz::RequireOccurred(probe, "it", 4, 5) && probe.failures.size() == 2, "too few pass");
    Expect(ctx, !fuzz::RequireBothRan(probe, "it", 0, 3) && !fuzz::RequireBothRan(probe, "it", 3, 0) &&
                    !fuzz::RequireBothRan(probe, "it", 0, 0) && probe.failures.size() == 5,
           "one side that did nothing passes");
}

DIFF_TEST(FuzzHelpers_Sequence, 0)
{
    int alive = 0, mostAlive = 0;
    uint64_t pops = 0;
    // A world that cannot be moved or copied, as the fixtures' are.
    struct World : Stack {
        int &alive;
        World(bool isFaulty, int &count, int &most) : Stack{isFaulty}, alive(count) { most = (std::max)(most, ++alive); }
        World(const World &) = delete;
        ~World() { --alive; }
    };
    const auto run = [&](difftest::Context &to, bool faulty, const fuzz::SequenceOptions &options) {
        return fuzz::RunSequence(
            to, "stack", options,
            [&](fuzz::Side side, uint32_t) { return World(faulty && side == fuzz::Side::Ours, alive, mostAlive); }, DrawOp,
            [&](World &world, const Op &op) {
                pops += op.kind == Op::Pop && !world.numbers.empty();
                return Apply(world, op);
            },
            OpText);
    };

    // Two equal sides pass, one world at a time, with every step run (under whatever seeds the environment asks for).
    const fuzz::SequenceOptions options{.seeds = 50, .steps = 30};
    const fuzz::SequenceResult same = run(ctx, false, options);
    Expect(ctx, bool(same) && same.seedsRun == fuzz::Seeds(options.seeds).size() && same.stepsRun == same.seedsRun * options.steps,
           "equal sides");
    Expect(ctx, alive == 0 && mostAlive == 1, "the sides' worlds overlap");
    fuzz::RequireOccurred(ctx, "a number popped", pops);

    // A planted difference is found, named and shortened: at least three numbers, one of them the 7, and the Pop.
    for (const char *offset : {"0", "100", "5000"}) {
        const Environment moved(offset, nullptr, nullptr);
        difftest::Context probe{ctx.image};
        const fuzz::SequenceResult bad = run(probe, true, options);
        Expect(ctx, bad.failed && !probe.failures.empty(), "a planted difference is not found");
        if (!bad.failed) continue;
        const std::string first = probe.failures[0], second = probe.failures.back();
        Expect(ctx, first.find("seed " + std::to_string(bad.seed) + " step " + std::to_string(bad.step) + " ") != std::string::npos &&
                        first.find("TS2_FUZZ_ONLY=" + std::to_string(bad.seed)) != std::string::npos,
               "the seed and step are not named:", first);
        Expect(ctx, bad.shortest.size() == 4 && second.find("Push 7") != std::string::npos && second.ends_with("Pop"),
               "not the shortest sequence:", second);

        // The seed it names repeats it.
        const Environment again(offset, nullptr, std::to_string(bad.seed).c_str());
        difftest::Context repeat{ctx.image};
        const fuzz::SequenceResult once = run(repeat, true, options);
        Expect(ctx, once.failed && once.seedsRun == 1 && once.step == bad.step && once.shortest == bad.shortest, "not repeated");
    }

    // Without shrinking the sequence is what led there; a run of nothing is a failure.
    difftest::Context probe{ctx.image};
    const Environment plain(nullptr, nullptr, nullptr);
    const fuzz::SequenceResult whole = run(probe, true, {.seeds = 50, .steps = 30, .shrinkRuns = 0});
    Expect(ctx, whole.failed && whole.shortest.size() == whole.step + 1, "shrunk although not asked");
    Expect(ctx, run(probe, false, {.seeds = 0}).failed && run(probe, false, {.steps = 0}).failed, "a run of nothing passes");
}
