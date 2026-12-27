// The execution trace (SimTraceLog.h): the text written while trees run.
#include "areas.h"
#include "sim_world.h"

#include "ifaces/TraceSinkStub.h"
#include "simantics/SimTraceLog.h"

namespace golden {
namespace {

class TraceText final : public Refusing<ifaces::TraceSinkStub, TraceText> {
public:
    void WriteText(const char *text) override { mText += text; }
    void WriteInt(uint32_t value) override { mText += std::to_string(static_cast<int32_t>(value)); }
    void WriteWord(uint32_t value) override { mText += std::to_string(static_cast<uint16_t>(value)); }
    void Destroy(uint32_t flags) override { mClosed += static_cast<int>(flags); }

    std::string mText;
    int mClosed = 0;
};

// The log is one global object: switched on for a test, and put back.
class Trace {
public:
    Trace()
    {
        Log() = {};
        Log().mEnabled = Log().mActive = 1;
        Log().mSink = &mSink;
        Log().mDepth = -1; // as an interaction check starts it
    }
    ~Trace() { Log() = {}; }
    Trace(const Trace &) = delete;
    Trace &operator=(const Trace &) = delete;

    static SimTraceLog &Log() { return *SimTraceLog::Get(); }
    std::string Take() { return std::exchange(mSink.mText, {}); }
    TraceText mSink;
};

void NestedTrees(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject(), &other = world.AddObject();
    world.AddTree(0x1000, 0, 0,
                  {
                      Expression(Temp(0), kExprAssign, Literal(1), 1),
                      golden::Call(0x1001, {}, 2, 3),
                      Expression(Temp(0), kExprEqual, Literal(1), kTrue, kTrue),
                      Expression(Temp(0), kExprEqual, Literal(2), kTrue, kFalse),
                  },
                  "outer");
    world.AddTree(0x1001, 0, 0, {Expression(Temp(0), kExprGreater, Literal(5), kTrue, kFalse)}, "inner");
    Trace trace;
    t.Equal("the run", world.Call(self, 0x1000, {}, other.mId), "false");
    // The first tree is pushed before it is given its stack object.
    t.Equal("the trace", trace.Take(),
            "Gosub tree id\t4096\ttree Name\touter\twith stack obj\t0\n"
            "Node\t0\tresult\ttrue\n"
            "\tGosub tree id\t4097\ttree Name\tinner\twith stack obj\t2\n"
            "\tNode\t0\tresult\tfalse\n"
            "\tExit Node False\n"
            "Node\t3\tresult\tfalse\n"
            "Exit Node False\n");
    t.Equal("back where it started", Trace::Log().mDepth, -1);
}

void FailingTree(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    world.AddTree(0x1000, 1, 0, {golden::Idle(0, kTrue)}, "patient");
    Trace trace;
    world.Call(self, 0x1000, {0});
    t.Equal("without a wait", trace.Take(),
            "Gosub tree id\t4096\ttree Name\tpatient\twith stack obj\t0\n"
            "Node\t0\tresult\ttrue\n"
            "Exit Node True\n");
    Trace::Log().mDepth = 1;
    Trace::Log().LogErrored();
    t.Equal("an error, one level in", trace.Take(), "\tTree Errored Out.\n");
}

void InteractionChecks(Test &t)
{
    Trace trace;
    Trace::Log().mDepth = 4;
    Trace::Log().LogInteractionCheckStart(0, 12, "a test chair", 3);
    t.Equal("the heading", trace.Take(),
            "\nNew Interaction checkTree.\nIndex\t3\tinside of Stack Object ID\t12\tStack Object Name\ta test "
            "chair\n\n");
    t.Equal("trees start at the margin", Trace::Log().mDepth, -1);
    Trace::Log().LogInteractionCheckComplete();
    t.Equal("the end", trace.Take(), "\nInteraction Check Tree Complete.\n");
    Trace::Log().CloseSink();
    t.Equal("the file is closed", trace.mSink.mClosed, 1);
    t.True("the log has none now", Trace::Log().mSink == nullptr);
    t.Equal("nor is it active", Trace::Log().IsActive(), false);
}

void Switches(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    world.AddTree(0x1000, 0, 0, {Expression(Temp(0), kExprEqual, Literal(0), kTrue)});
    Trace trace;
    SimTraceLog &log = Trace::Log();
    log.mActive = 0;
    world.Call(self, 0x1000);
    t.Equal("not active", trace.Take(), "");
    log.mActive = 1;
    log.mEnabled = 0;
    world.Call(self, 0x1000);
    t.Equal("not enabled", trace.Take(), "");
    log.mEnabled = 1;
    log.mSink = nullptr;
    t.Equal("no file: the tree runs all the same", world.Call(self, 0x1000), "true");
    log.mSink = &trace.mSink;
    log.mDepth = -1;
    world.Call(self, 0x1000);
    t.True("on again", !trace.Take().empty());
}

} // namespace

Area TraceTests()
{
    return {"The execution trace", {
        {"nested trees are indented", &NestedTrees},
        {"a tree that waits, and an error", &FailingTree},
        {"the frame of an interaction check", &InteractionChecks},
        {"the switches of the log", &Switches},
    }};
}

} // namespace golden
