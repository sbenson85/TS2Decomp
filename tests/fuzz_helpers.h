#pragma once
// fuzz helpers: seeds a run can move and multiply, answers with dirty upper bytes, proof that a scenario happened, and
// random operation sequences run on both sides. docs/ui-testing.md ("Honest fakes") and docs/lane/test/pitfalls.md say when.
//
//   for (uint32_t seed : fuzz::Seeds(3000)) { std::mt19937 rng(seed); ... }
//   fuzz::RequireOccurred(ctx, "a child was adopted", adopted);
//
// The environment moves the seeds without a rebuild (each number decimal or 0x hex; anything else stops the runner):
//   TS2_SEED_OFFSET=100   every seed range starts 100 later (default 0)
//   TS2_FUZZ_SCALE=5      five times as many seeds (default 1)
//   TS2_FUZZ_ONLY=1234    only this seed, the one a failure names
#include "difftest.h"

#include <Windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <random>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace fuzz {

// ---- seeds ----------------------------------------------------------------------------------------------------------

namespace detail {
inline std::optional<uint32_t> Number(const char *text)
{
    char *end = nullptr;
    const unsigned long long value = std::strtoull(text, &end, 0);
    if (*text < '0' || *text > '9' || *end || value > 0xffffffffu) return std::nullopt;
    return uint32_t(value);
}
// A number from the environment, or nothing when it is not set. A typo must not quietly run the default seeds.
inline std::optional<uint32_t> Environment(const char *name)
{
    char text[32] = {};
    const DWORD length = GetEnvironmentVariableA(name, text, sizeof text);
    if (!length) return std::nullopt;
    const std::optional<uint32_t> value = length < sizeof text ? Number(text) : std::nullopt;
    if (!value) {
        std::fprintf(stderr, "fuzz: the environment's %s is not a number\n", name);
        std::abort();
    }
    return value;
}
} // namespace detail

inline uint32_t SeedOffset() { return detail::Environment("TS2_SEED_OFFSET").value_or(0); }
// `base` seeds, times TS2_FUZZ_SCALE (never fewer than `base`: a scale of 0 would pass by testing nothing).
inline uint32_t SeedCount(uint32_t base)
{
    const uint32_t scale = detail::Environment("TS2_FUZZ_SCALE").value_or(1);
    const uint64_t count = uint64_t(base) * (scale ? scale : 1);
    return count > 0xffffffffu ? 0xffffffffu : uint32_t(count);
}

// The seeds of a test: first .. first + base - 1, moved, multiplied or narrowed to one by the environment.
class Seeds {
public:
    explicit Seeds(uint32_t base, uint32_t first = 0) : first_(first + SeedOffset()), count_(SeedCount(base))
    {
        if (const auto only = detail::Environment("TS2_FUZZ_ONLY")) first_ = *only, count_ = 1;
    }
    struct Iterator {
        uint32_t first, index;
        uint32_t operator*() const { return first + index; }
        Iterator &operator++() { return ++index, *this; }
        bool operator!=(const Iterator &other) const { return index != other.index; }
    };
    Iterator begin() const { return {first_, 0}; }
    Iterator end() const { return {first_, count_}; }
    uint32_t size() const { return count_; }

private:
    uint32_t first_, count_;
};

// ---- narrow answers ---------------------------------------------------------------------------------------------------

// What a function returning bool or uint8_t leaves in eax: the answer in al, and in the bytes above whatever was there.
// A fake that answers a clean 0 or 1 hides a caller that tests all of eax. Only for slots known to answer in al
// (the interface's declaration in src/, or a db/methods fact, and the body agrees); never for a 32-bit answer.
// Deterministic, so that both sides get the same word; `salt` (a slot number, a seed) varies it.
constexpr uint32_t DirtyByte(uint8_t value, uint32_t salt = 0) { return 0xab00u | (salt & 0xffu) << 16 | value; }
constexpr uint32_t DirtyBool(bool value, uint32_t salt = 0) { return DirtyByte(value ? 1 : 0, salt); }

// ---- scenario witnesses -----------------------------------------------------------------------------------------------

// Two sides that both did nothing agree. These fail a test whose scenario never took place; count what the scenario is
// for (a message heard, a child adopted, a row parsed), not calls made on the way. True when it did take place.
inline bool RequireOccurred(difftest::Context &ctx, const char *label, uint64_t count, uint64_t atLeast = 1)
{
    if (count >= atLeast) return true;
    ctx.Fail("vacuous: \"%s\" occurred %llu times, expected at least %llu: the scenario does not reach what it tests", label,
             static_cast<unsigned long long>(count), static_cast<unsigned long long>(atLeast));
    return false;
}
// The same for something counted on each side.
inline bool RequireBothRan(difftest::Context &ctx, const char *label, uint64_t original, uint64_t ours)
{
    if (original && ours) return true;
    ctx.Fail("vacuous: \"%s\" ran %llu times in the original and %llu in ours: it must run in both", label,
             static_cast<unsigned long long>(original), static_cast<unsigned long long>(ours));
    return false;
}

// ---- random operation sequences --------------------------------------------------------------------------------------

enum class Side { Original, Ours };

struct SequenceOptions {
    uint32_t seeds = 200; // moved and multiplied by the environment (Seeds)
    uint32_t steps = 40;  // operations per seed
    uint32_t firstSeed = 0;
    uint32_t shrinkRuns = 200; // how often a failing sequence may be run again to shorten it (0: not at all)
};
struct SequenceResult {
    uint64_t seedsRun = 0, stepsRun = 0; // steps: per side
    bool failed = false;
    uint32_t seed = 0, step = 0;       // the first mismatch, in the sequence as it was drawn
    std::vector<uint32_t> shortest;    // the steps (their numbers) that are enough to fail
    explicit operator bool() const { return !failed; }
};

namespace detail {
inline std::string Show(const std::string &value) { return value; }
inline std::string Show(const char *value) { return value; }
template <class T> std::string Show(const T &value)
{
    if constexpr (std::is_integral_v<T> || std::is_enum_v<T>) {
        char text[24];
        std::snprintf(text, sizeof text, "%#llx", static_cast<unsigned long long>(value));
        return text;
    } else if constexpr (requires { value.begin(); value.end(); }) {
        std::string text = "{";
        for (const auto &each : value) text += (text.size() > 1 ? ", " : "") + Show(each);
        return text + "}";
    } else {
        return "(no text)";
    }
}
} // namespace detail

// Runs random sequences of operations on the original and on ours, and compares what each operation gave.
//
//   make(Side, seed)     the world of one side; destroyed before the other side's is made, so the fakes may be shared
//   draw(rng, step)      an operation, a plain value. Drawn once and run on both sides
//   apply(world, op)     runs it and returns what is to be compared: anything with ==, best a std::string or words
//   describe(op)         its text for the failure
//
// The first mismatch ends the run. It names the seed and the step, and the shortest sequence that still differs, found by
// leaving steps out; TS2_FUZZ_ONLY=<seed> repeats it. An operation must therefore be legal in any state (take an index
// modulo the live count inside apply, and do nothing on an empty world), or shortening makes sequences no game would.
// Count in apply how often the interesting thing happened and RequireOccurred it afterwards.
template <class Make, class Draw, class Apply, class Describe>
SequenceResult RunSequence(difftest::Context &ctx, const char *what, const SequenceOptions &options, Make &&make, Draw &&draw,
                           Apply &&apply, Describe &&describe)
{
    using Op = std::decay_t<decltype(draw(std::declval<std::mt19937 &>(), 0u))>;
    using World = std::decay_t<decltype(make(Side::Original, 0u))>;
    using Seen = std::decay_t<decltype(apply(std::declval<World &>(), std::declval<const Op &>()))>;
    SequenceResult result;
    if (!RequireOccurred(ctx, what, uint64_t(options.seeds) * options.steps)) return result.failed = true, result;

    std::vector<Seen> seen[2];
    // Runs the chosen steps on both sides: the index of the first that differs, or their number.
    const auto firstDifference = [&](const std::vector<Op> &ops, const std::vector<uint32_t> &steps, uint32_t seed) {
        for (const Side side : {Side::Original, Side::Ours}) {
            char mark[96]; // where the test is, should a side crash
            std::snprintf(mark, sizeof mark, "%.60s seed %u: %s", what, seed, side == Side::Original ? "the original" : "ours");
            ctx.Mark(mark);
            std::vector<Seen> &out = seen[side == Side::Ours];
            out.clear();
            World world = make(side, seed);
            for (const uint32_t step : steps) out.push_back(apply(world, ops[step]));
        }
        size_t i = 0;
        while (i < steps.size() && seen[0][i] == seen[1][i]) ++i;
        return i;
    };

    for (const uint32_t seed : Seeds(options.seeds, options.firstSeed)) {
        std::mt19937 rng(seed);
        std::vector<Op> ops;
        std::vector<uint32_t> steps;
        for (uint32_t step = 0; step < options.steps; ++step) ops.push_back(draw(rng, step)), steps.push_back(step);
        ++ctx.cases, ++result.seedsRun, result.stepsRun += steps.size();
        size_t bad = firstDifference(ops, steps, seed);
        if (bad == steps.size()) continue;

        result.failed = true, result.seed = seed, result.step = uint32_t(bad);
        ctx.Fail("%s: seed %u step %u of %u differs: %.120s: original %.150s | ours %.150s (TS2_FUZZ_ONLY=%u repeats it)", what,
                 seed, result.step, options.steps, describe(ops[bad]).c_str(), detail::Show(seen[0][bad]).c_str(),
                 detail::Show(seen[1][bad]).c_str(), seed);
        // Nothing after the difference matters. Then leave out ever smaller stretches, as long as the rest still differs.
        steps.resize(bad + 1);
        uint32_t runs = 0;
        for (size_t stretch = steps.size() / 2; stretch && runs < options.shrinkRuns;) {
            bool shorter = false;
            for (size_t at = 0; at + stretch <= steps.size() && runs < options.shrinkRuns;) {
                std::vector<uint32_t> fewer = steps;
                fewer.erase(fewer.begin() + ptrdiff_t(at), fewer.begin() + ptrdiff_t(at + stretch));
                ++runs;
                bad = firstDifference(ops, fewer, seed);
                if (bad == fewer.size()) {
                    at += stretch;
                    continue;
                }
                fewer.resize(bad + 1);
                steps = std::move(fewer);
                shorter = true;
            }
            if (!shorter || stretch > steps.size()) stretch /= 2;
        }
        result.shortest = steps;
        std::string text;
        for (const uint32_t step : steps) text += (text.empty() ? "" : "; ") + std::to_string(step) + " " + describe(ops[step]);
        ctx.Fail("  %u of its steps are enough: %.420s", unsigned(steps.size()), text.c_str());
        return result;
    }
    return result;
}

} // namespace fuzz
