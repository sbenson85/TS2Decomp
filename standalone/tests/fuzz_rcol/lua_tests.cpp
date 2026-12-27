// Compiled Lua 5.0 chunks with wrong bodies. A chunk is made here with string.dump, then cut or changed; it is only
// loaded, never run. golden_fuzz covers source text and chunk headers.
#include "areas.h"

#include "gz/cGZLua5.h"
#include "gz/cIGZLua5Thread.h"

#include <string>
#include <vector>

namespace golden {
namespace {

using namespace rcol;

class Interpreter {
public:
    Interpreter()
    {
        void *made = nullptr;
        cGZLua5::Create(cIGZLua5::kIid, &made);
        mLua = static_cast<cIGZLua5 *>(made);
        mLua->Open(cIGZLua5::kOpenString | cIGZLua5::kOpenMath);
    }
    ~Interpreter()
    {
        mLua->Close();
        mLua->Release();
    }
    Interpreter(const Interpreter &) = delete;
    Interpreter &operator=(const Interpreter &) = delete;
    cIGZLua5Thread &Main() const { return *mLua->GetMainThread(); }
    bool Loads(const Bytes &chunk) const
    {
        const int32_t status = Main().LoadBuffer(reinterpret_cast<const char *>(chunk.data()),
                                                 static_cast<uint32_t>(chunk.size()), "fuzz");
        Main().SetTop(0);
        return status == 0;
    }
    bool Works() const
    {
        const int32_t status = Main().DoString("probe = 6 * 7 if probe ~= 42 then nothing() end");
        Main().SetTop(0);
        return status == 0;
    }
    // A function with locals, an upvalue, constants of both kinds and a function inside it, compiled.
    Bytes Compiled() const
    {
        Main().DoString("chunk = string.dump(function(a, b) local s = 'golden' local n = 2.5 "
                        "local function f() return s end if a then return f, b + n end return s end)");
        Main().GetGlobal("chunk");
        const char *const text = Main().ToString(-1);
        const uint32_t size = Main().StrLen(-1);
        const Bytes chunk = text ? Bytes(text, text + size) : Bytes{};
        Main().SetTop(0);
        return chunk;
    }

private:
    cIGZLua5 *mLua = nullptr;
};

// Where the counts and the instructions of a chunk are.
struct Function {
    size_t stackSize = 0, lines = 0, locals = 0, upvalues = 0, constants = 0, firstConstant = 0, functions = 0, code = 0;
};
struct Layout {
    std::vector<Function> all; // the outer function first
    size_t end = 0;

    explicit Layout(const Bytes &chunk)
    {
        if (chunk.size() > 14) end = Walk(chunk, 14 + chunk[13]);
    }

private:
    static size_t Text(const Bytes &chunk, size_t at) { return at + 4 + Get32(chunk, at); }
    size_t Walk(const Bytes &chunk, size_t at)
    {
        const size_t index = all.size();
        all.emplace_back();
        Function f;
        at = Text(chunk, at) + 4; // source, line
        f.stackSize = at + 3;
        at += 4;
        f.lines = at;
        at += 4 + 4 * size_t{Get32(chunk, at)};
        f.locals = at;
        uint32_t count = Get32(chunk, at);
        for (at += 4; count > 0; --count) at = Text(chunk, at) + 8;
        f.upvalues = at;
        count = Get32(chunk, at);
        for (at += 4; count > 0; --count) at = Text(chunk, at);
        f.constants = at;
        count = Get32(chunk, at);
        at += 4;
        f.firstConstant = at;
        for (; count > 0 && at < chunk.size(); --count) {
            const uint8_t type = chunk[at++];
            at = type == 3 ? at + chunk[13] : type == 4 ? Text(chunk, at) : at;
        }
        f.functions = at;
        count = Get32(chunk, at);
        for (at += 4; count > 0; --count) at = Walk(chunk, at);
        f.code = at;
        all[index] = f;
        return at + 4 + 4 * size_t{Get32(chunk, at)};
    }
};

Bytes Poked(Bytes bytes, size_t at, uint32_t value)
{
    Put32(bytes, at, value);
    return bytes;
}

void Sound(Test &t)
{
    const Interpreter lua;
    const Bytes chunk = lua.Compiled();
    const Layout layout(chunk);
    t.True("a chunk was made", chunk.size() > 100);
    t.Equal("functions in it", layout.all.size(), 2u);
    t.Equal("the walk ends at the end", layout.end, chunk.size());
    t.True("it loads", lua.Loads(chunk));
}

void Cuts(Test &t)
{
    const Interpreter lua;
    const Bytes chunk = lua.Compiled();
    size_t taken = 0, cuts = 0;
    for (size_t n = 1; n < chunk.size(); ++n, ++cuts) taken += lua.Loads(Cut(chunk, n));
    t.Equal("cut chunks that load", taken, 0u);
    t.True("every length was tried", cuts > 100);
    t.True("still works", lua.Works());
}

void BadCounts(Test &t)
{
    const Interpreter lua;
    const Bytes chunk = lua.Compiled();
    const Layout layout(chunk);
    if (!t.Equal("functions in the chunk", layout.all.size(), 2u)) return;
    for (size_t i = 0; i < layout.all.size(); ++i) {
        const Function &f = layout.all[i];
        const std::pair<const char *, size_t> counts[] = {{"lines", f.lines},         {"locals", f.locals},
                                                          {"upvalues", f.upvalues},   {"constants", f.constants},
                                                          {"functions", f.functions}, {"instructions", f.code}};
        for (const auto &[name, at] : counts) {
            std::string taken;
            // Not a count whose array size wraps 32 bits (0x40000000): Lua 5.0 allocates the wrapped size and writes past
            // it (261227v).
            for (const uint32_t v : {0xffffffffu, 0x80000000u, 0x7fffffffu, 0x100000u, Get32(chunk, at) + 1000})
                if (lua.Loads(Poked(chunk, at, v))) taken += std::to_string(v) + " ";
            t.Equal(std::string(i ? "inner " : "outer ") + name + " counts taken", taken, "");
        }
    }
    t.True("still works", lua.Works());
}

void BadConstants(Test &t)
{
    const Interpreter lua;
    const Bytes chunk = lua.Compiled();
    const Layout layout(chunk);
    if (!t.Equal("functions in the chunk", layout.all.size(), 2u)) return;
    const size_t at = layout.all[0].firstConstant;
    for (const int type : {1, 2, 5, 6, 7, 0xff}) {
        Bytes bad = chunk;
        bad.at(at) = static_cast<uint8_t>(type);
        t.True("constant type " + std::to_string(type) + " refused", !lua.Loads(bad));
    }
    t.True("still works", lua.Works());
}

void BadInstructions(Test &t)
{
    const Interpreter lua;
    const Bytes chunk = lua.Compiled();
    const Layout layout(chunk);
    if (!t.Equal("functions in the chunk", layout.all.size(), 2u)) return;
    for (size_t i = 0; i < layout.all.size(); ++i) {
        const std::string name = i ? "inner: " : "outer: ";
        const size_t code = layout.all[i].code;
        const uint32_t count = Get32(chunk, code);
        const size_t last = code + 4 * count; // instruction n is at code + 4 + 4n
        t.True(name + "no return at the end", !lua.Loads(Poked(chunk, last, 0)));
        t.True(name + "an opcode there is none of at the end", !lua.Loads(Poked(chunk, last, 0x3f)));
        // The last instruction cut off, with the count saying so.
        Bytes shorter = Poked(chunk, code, count - 1);
        shorter.erase(shorter.begin() + last, shorter.begin() + last + 4);
        t.True(name + "one instruction too few", !lua.Loads(shorter));
        // A move into register 255.
        t.True(name + "a register past the stack", !lua.Loads(Poked(chunk, code + 4, 0xff000000u)));
        Bytes tight = chunk;
        tight.at(layout.all[i].stackSize) = 255;
        t.True(name + "a stack larger than allowed", !lua.Loads(tight));
    }
    t.True("still works", lua.Works());
}

// Damage to the strings and the line table leaves a chunk that may or may not load; either way there is an answer. The
// counts are spared (see above).
void DamagedData(Test &t)
{
    const Interpreter lua;
    const Bytes chunk = lua.Compiled();
    const Layout layout(chunk);
    if (!t.Equal("functions in the chunk", layout.all.size(), 2u)) return;
    const size_t first = layout.all[0].lines, last = layout.all[0].functions;
    fuzz::Random random(0x261227);
    size_t loaded = 0, refused = 0;
    for (int i = 0; i < 300; ++i) {
        Bytes changed = chunk;
        const size_t at = first + random.Below(static_cast<uint32_t>(last - first));
        const Function &f = layout.all[0];
        bool count = false;
        for (const size_t start : {f.lines, f.locals, f.upvalues, f.constants}) count |= at >= start && at < start + 4;
        const uint8_t change = static_cast<uint8_t>(1 + random.Below(255));
        if (count) continue;
        changed[at] ^= change;
        lua.Loads(changed) ? ++loaded : ++refused;
    }
    t.Equal("loaded", loaded, 207u);
    t.Equal("refused", refused, 59u);
    t.True("still works", lua.Works());
    t.True("the sound chunk still loads", lua.Loads(chunk));
}

} // namespace

Area LuaChunkFuzz()
{
    return {"Lua compiled chunks",
            {{"Lua chunk: a sound one", Sound},
             {"Lua chunk: cut at every byte", Cuts},
             {"Lua chunk: counts out of range", BadCounts},
             {"Lua chunk: constant types", BadConstants},
             {"Lua chunk: instructions the checker refuses", BadInstructions},
             {"Lua chunk: damaged tables and strings", DamagedData}}};
}

} // namespace golden
