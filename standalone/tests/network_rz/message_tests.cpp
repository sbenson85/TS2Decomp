// The framework's messages (cRZMessage2Standard, its network form and their stream) and the two message servers, driven
// without a framework: each tick is called by the test.
#include "areas.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "rz/cRZMessage2NetStandard.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace golden {
namespace {

// A counted object that says when it goes.
class Counted : public cIGZUnknown {
public:
    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid != 1) return false;
        *out = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return static_cast<uint32_t>(++mReferences); }
    uint32_t Release() override { return static_cast<uint32_t>(--mReferences); }
    int mReferences = 0;
};

// A stream in memory, both ways.
class Stream : public cIGZOStream, public cIGZIStream {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    std::string Hex() const
    {
        std::string out;
        for (const uint8_t byte : mBytes) {
            out += "0123456789abcdef"[byte >> 4];
            out += "0123456789abcdef"[byte & 15];
        }
        return out;
    }
    std::vector<uint8_t> mBytes;
    size_t mRead = 0;

    uint32_t Flush() override { return 1; }
    uint32_t SetSint8(int8_t v) override { return Put(&v, 1); }
    uint32_t SetUint8(uint8_t v) override { return Put(&v, 1); }
    uint32_t SetSint16(int16_t v) override { return Put(&v, 2); }
    uint32_t SetUint16(uint16_t v) override { return Put(&v, 2); }
    uint32_t SetSint32(int32_t v) override { return Put(&v, 4); }
    uint32_t SetUint32(uint32_t v) override { return Put(&v, 4); }
    uint32_t SetSint64(int64_t v) override { return Put(&v, 8); }
    uint32_t SetUint64(uint64_t v) override { return Put(&v, 8); }
    uint32_t SetFloat32(float v) override { return Put(&v, 4); }
    uint32_t SetFloat64(double v) override { return Put(&v, 8); }
    uint8_t SetRZCharStr(const char *) override { return 0; }
    uint32_t SetGZStr(const cIGZString *text) override
    {
        const uint32_t length = text->Strlen();
        Put(&length, 4);
        return Put(text->Data(), length);
    }
    uint32_t SetGZSerializable(cIGZSerializable *) override { return 0; }
    uint32_t SetVoid(const void *data, uint32_t size) override { return Put(data, size); }

    uint32_t Skip(uint32_t count) override { return mRead += count, 1; }
    bool GetSint8(int8_t *v) override { return Take(v, 1); }
    bool GetUint8(uint8_t *v) override { return Take(v, 1); }
    bool GetSint16(int16_t *v) override { return Take(v, 2); }
    bool GetUint16(uint16_t *v) override { return Take(v, 2); }
    bool GetSint32(int32_t *v) override { return Take(v, 4); }
    bool GetUint32(uint32_t *v) override { return Take(v, 4); }
    bool GetSint64(int64_t *v) override { return Take(v, 8); }
    bool GetUint64(uint64_t *v) override { return Take(v, 8); }
    bool GetFloat32(float *v) override { return Take(v, 4); }
    bool GetFloat64(double *v) override { return Take(v, 8); }
    uint8_t GetRZCharStr(char *, uint32_t) override { return 0; }
    uint8_t GetGZStr(cIGZString *text) override
    {
        uint32_t length = 0;
        if (!Take(&length, 4) || length > mBytes.size() - mRead) return 0;
        text->FromChar(reinterpret_cast<const char *>(mBytes.data() + mRead), length);
        mRead += length;
        return 1;
    }
    uint32_t GetGZSerializable(cIGZSerializable *) override { return 0; }
    uint32_t GetVoid(void *data, uint32_t size) override { return Take(data, size); }

    uint32_t GetError() override { return 0; }
    void *SetOwner(cIGZVariant *) override { return nullptr; }
    cIGZVariant *GetOwner() override { return nullptr; }
    bool SetByteOrder(uint32_t) override { return true; }
    bool Reset() override { return true; }

private:
    uint32_t Put(const void *data, size_t size)
    {
        const auto *bytes = static_cast<const uint8_t *>(data);
        mBytes.insert(mBytes.end(), bytes, bytes + size);
        return 1;
    }
    bool Take(void *data, size_t size)
    {
        if (size > mBytes.size() - mRead) return false;
        std::memcpy(data, mBytes.data() + mRead, size);
        mRead += size;
        return true;
    }
};

ifaces::cIGZOStream *Out(Stream &stream) { return As<ifaces::cIGZOStream>(static_cast<void *>(static_cast<cIGZOStream *>(&stream))); }
ifaces::cIGZIStream *In(Stream &stream) { return As<ifaces::cIGZIStream>(static_cast<void *>(static_cast<cIGZIStream *>(&stream))); }

std::string Flags(const cRZMessage2Standard &message) { return std::to_string(message.mFlags); }

void DataWords(Test &t)
{
    cRZMessage2Standard message;
    t.Equal("empty", Flags(message), "0");
    t.True("no data", !message.HasData1() && !message.HasData2() && !message.HasData3() && !message.HasData4());
    message.SetData1(11);
    message.SetData2(22);
    message.SetData3(33);
    message.SetData4(44);
    t.Equal("flags", Flags(message), "30");
    t.Equal("words",
            std::to_string(message.GetData1()) + " " + std::to_string(message.GetData2()) + " " +
                std::to_string(message.GetData3()) + " " + std::to_string(message.GetData4()),
            "11 22 33 44");
    int here = 0;
    message.SetVoid3(&here);
    t.True("pointer face", message.GetVoid3() == &here);
    message.SetData3(0);
    t.True("zero is still set", message.HasData3());
    t.Equal("the others are kept", message.GetData4(), 44u);
    message.SetVoid1(nullptr);
    t.True("a null pointer is set too", message.HasData1());
    t.Equal("as zero", message.GetData1(), 0u);
}

void Types(Test &t)
{
    cRZMessage2Standard low, high;
    low.SetType(5);
    high.SetType(0x80000001);
    t.Equal("flag", Flags(low), "1");
    t.True("less, unsigned", low.IsLess(&high));
    t.True("not greater", !high.IsLess(&low));
    t.True("unequal", !low.IsEqual(&high));
    high.SetType(5);
    t.True("equal", low.IsEqual(&high));
    low.SetType(0);
    t.Equal("zero clears the flag", Flags(low), "0");
}

void OwnedPayloads(Test &t)
{
    Counted object, extra, other;
    {
        cRZMessage2Standard message;
        message.SetIGZUnknown(&object);
        message.SetExtra(&extra);
        message.SetIGZUnknown(&object);
        t.Equal("one reference for the same object", object.mReferences, 1);
        t.True("object", message.GetIGZUnknown() == &object);
        t.Equal("flags", Flags(message), std::to_string(0x80 | 0x20));
        message.SetIGZUnknown(&other);
        t.Equal("the old one released", object.mReferences, 0);
        t.Equal("the new one held", other.mReferences, 1);
        message.SetIGZUnknown(nullptr);
        t.True("null clears the flag", !message.HasIGZUnknown());
        t.Equal("released", other.mReferences, 0);
        void *out = nullptr;
        t.True("extra asked", message.GetExtra(1, &out));
        t.Equal("counted by the query", extra.mReferences, 2);
        extra.Release();
    }
    t.Equal("released with the message", extra.mReferences, 0);
}

void Strings(Test &t)
{
    cRZString text("payload");
    text.AddRef();
    {
        cRZMessage2Standard message;
        void *out = nullptr;
        t.True("none yet", !message.GetString(cRZString::kGZIID_cIGZString, &out));
        message.SetString(text.AsInterface());
        t.Equal("held", text.mRefCount, 2u);
        t.True("asked", message.GetString(cRZString::kGZIID_cIGZString, &out));
        t.Equal("the same string", std::string(static_cast<cIGZString *>(out)->ToChar()), "payload");
        static_cast<cIGZString *>(out)->Release();
    }
    t.Equal("let go", text.mRefCount, 1u);
}

void Counting(Test &t)
{
    cRZMessage2Standard *const message = cRZMessage2Standard::Create();
    message->SetType(0x1234);
    void *out = nullptr;
    t.True("unknown", message->QueryInterface(1, &out));
    t.True("standard", message->QueryInterface(cIGZMessage2Standard::kIid, &out));
    t.True("message", message->QueryInterface(cIGZMessage2::kIid, &out));
    t.True("other", !message->QueryInterface(0x999, &out));
    t.Equal("three references", message->mRefCount, 3u);
    t.Equal("release", message->Release(), 2u);
    void *clone = nullptr;
    t.True("clone", message->Create(cIGZMessage2::kIid, &clone));
    auto *const made = static_cast<cRZMessage2Standard *>(clone);
    t.Equal("takes the type", made->mType, 0x1234u);
    t.Equal("counted once", made->mRefCount, 1u);
    t.True("no clone for another face", !message->Create(0x999, &clone));
    made->Release();
    message->Release();
    t.Equal("last release deletes", message->Release(), 0u);
}

void NetFaces(Test &t)
{
    cRZMessage2NetStandard message;
    void *net = nullptr, *serial = nullptr, *plain = nullptr;
    t.True("net face", message.QueryInterface(cIGZMessage2NetStandard::kIid, &net));
    t.True("stream face", message.QueryInterface(cRZMessage2NetStandard::kSerializableIid, &serial));
    t.True("message face", message.QueryInterface(cIGZMessage2Standard::kIid, &plain));
    t.True("net face is this", net == static_cast<cIGZMessage2NetStandard *>(&message));
    t.True("serializable", serial == static_cast<cIGZSerializable *>(&message));
    t.True("the same as AsSerializable", message.AsSerializable() == serial);
    t.Equal("class id", message.GetGZCLSID(), cRZMessage2NetStandard::kClassId);
    message.SetUnidentifiedByte(9);
    t.Equal("byte", message.GetUnidentifiedByte(), uint8_t{9});
    message.mRefCount = 0; // a message on the stack is not deleted through Release
}

void WireFormat(Test &t)
{
    cRZMessage2NetStandard sent;
    sent.SetType(0x11223344);
    sent.SetData1(1);
    sent.SetData3(3);
    sent.SetData4(4);
    cRZString text("hi");
    text.AddRef();
    sent.SetString(text.AsInterface());
    Stream stream;
    t.True("written", sent.Write(Out(stream)));
    // flags, type, data 1 and 3, the string, data 4
    t.Equal("bytes", stream.Hex(), "5b443322110100000003000000020000006869" "04000000");
    sent.SetString(nullptr);

    cRZMessage2NetStandard received;
    t.True("read", received.Read(In(stream)));
    t.Equal("flags", Flags(received), "91");
    t.Equal("type", received.mType, 0x11223344u);
    t.Equal("data",
            std::to_string(received.mData[0]) + std::to_string(received.mData[1]) + std::to_string(received.mData[2]) +
                std::to_string(received.mData[3]),
            "1034");
    void *out = nullptr;
    t.True("string", received.GetString(cRZString::kGZIID_cIGZString, &out));
    t.Equal("text", std::string(static_cast<cIGZString *>(out)->ToChar()), "hi");
    static_cast<cIGZString *>(out)->Release();
}

void WireExtremes(Test &t)
{
    cRZMessage2NetStandard empty;
    Stream stream;
    empty.Write(Out(stream));
    t.Equal("an empty message", stream.Hex(), "0000000000");

    Counted object;
    cRZMessage2NetStandard sent;
    sent.SetIGZUnknown(&object);
    sent.SetData2(0xffffffff);
    Stream second;
    sent.Write(Out(second));
    // The object's bit goes out although the object does not.
    t.Equal("bytes", second.Hex(), "8400000000ffffffff");
    cRZMessage2NetStandard received;
    received.Read(In(second));
    t.True("claims an object", received.HasIGZUnknown());
    t.True("has none", received.GetIGZUnknown() == nullptr);
    sent.SetIGZUnknown(nullptr);
    t.Equal("released", object.mReferences, 0);

    Stream cut;
    cRZMessage2NetStandard partial;
    t.True("an empty stream still answers", partial.Read(In(cut)));
    t.Equal("nothing read", Flags(partial), "0");
}

// ---- the second server ----

class Target2 : public cIGZMessageTarget2 {
public:
    Target2(std::string name, std::string &log) : mName(std::move(name)), mLog(log) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return static_cast<uint32_t>(++mReferences); }
    uint32_t Release() override { return static_cast<uint32_t>(--mReferences); }
    bool DoMessage(void *message) override
    {
        auto *const sent = static_cast<cIGZMessage2 *>(message);
        mLog += mName + std::to_string(sent->GetType()) + " ";
        if (mThen) {
            const auto then = std::move(mThen);
            mThen = nullptr;
            then();
        }
        return true;
    }
    std::string mName;
    std::string &mLog;
    int mReferences = 0;
    std::function<void()> mThen; // run once, inside the next delivery
};

// A message the test owns: it holds one reference itself.
struct Message {
    explicit Message(uint32_t type) : value(cRZMessage2Standard::Create())
    {
        value->AddRef();
        value->SetType(type);
    }
    ~Message() { value->Release(); }
    uint32_t References() const { return value->mRefCount; }
    cRZMessage2Standard *value;
};

std::string Take(std::string &log)
{
    std::string all;
    all.swap(log);
    return all;
}

void SendsByType(Test &t)
{
    std::string log;
    Target2 a("a", log), b("b", log), all("*", log);
    Message one(1), two(2), three(3);
    {
        cGZMessageServer2 server;
        server.AddNotification(&all, 0);
        server.AddNotification(&a, 1);
        server.AddNotification(&b, 1);
        server.AddNotification(&b, 2);
        server.AddNotification(&a, 1);
        t.Equal("registered once", a.mReferences, 1);
        t.True("sent", server.MessageSend(one.value));
        t.Equal("its type, then the catch-all", Take(log), "a1 b1 *1 ");
        server.MessageSend(two.value);
        server.MessageSend(three.value);
        t.Equal("by type", Take(log), "b2 *2 *3 ");
        server.RemoveNotification(&a, 1);
        t.Equal("released", a.mReferences, 0);
        server.RemoveNotification(&a, 99);
        server.MessageSend(one.value);
        t.Equal("without a", Take(log), "b1 *1 ");
    }
    t.Equal("the server lets go of b", b.mReferences, 0);
    t.Equal("and of the catch-all", all.mReferences, 0);
}

void ChangesDuringSend(Test &t)
{
    std::string log;
    Target2 a("a", log), b("b", log), c("c", log);
    Message one(1);
    cGZMessageServer2 server;
    server.AddNotification(&a, 1);
    server.AddNotification(&b, 1);
    a.mThen = [&] {
        server.RemoveNotification(&a, 1);
        server.RemoveNotification(&b, 1);
        server.AddNotification(&c, 1);
    };
    server.MessageSend(one.value);
    t.Equal("the targets collected before are all called", Take(log), "a1 b1 ");
    server.MessageSend(one.value);
    t.Equal("the changes are in for the next", Take(log), "c1 ");
    t.Equal("a let go", a.mReferences, 0);
    t.Equal("b let go", b.mReferences, 0);
    t.Equal("c held once", c.mReferences, 1);
    c.mThen = [&] { server.MessageSend(one.value); };
    server.MessageSend(one.value);
    t.Equal("a send inside a send", Take(log), "c1 c1 ");
}

void PostsAndTicks(Test &t)
{
    std::string log;
    Target2 a("a", log);
    Message one(1), two(2), urgent(3);
    cGZMessageServer2 server;
    server.AddNotification(&a, 0);
    server.MessagePost(one.value, false);
    server.MessagePost(two.value, false);
    server.MessagePost(urgent.value, true);
    t.Equal("queued", server.GetMessageQueueSize(), 3u);
    t.Equal("counted while queued", one.References(), 2u);
    t.Equal("not yet delivered", log, "");
    server.OnTick(0);
    t.Equal("urgent first", Take(log), "a3 a1 a2 ");
    t.Equal("empty", server.GetMessageQueueSize(), 0u);
    t.Equal("let go", one.References(), 1u);

    a.mThen = [&] { server.MessagePost(two.value, false); };
    server.MessagePost(one.value, false);
    server.OnTick(0);
    t.Equal("a post made in a tick is sent in it", Take(log), "a1 a2 ");

    server.SetAlwaysClearQueueOnTick(false);
    a.mThen = [&] { server.MessagePost(two.value, false); };
    server.MessagePost(one.value, false);
    server.OnTick(0);
    t.Equal("or waits", Take(log), "a1 ");
    t.Equal("one left", server.GetMessageQueueSize(), 1u);
    server.OnTick(0);
    t.Equal("next tick", Take(log), "a2 ");
}

void GeneralPosts(Test &t)
{
    std::string log;
    Target2 a("a", log), b("b", log);
    Message one(1), two(2);
    cGZMessageServer2 server;
    server.GeneralMessagePostToTarget(one.value, &a);
    server.GeneralMessagePostToTarget(two.value, &b);
    t.Equal("the post holds its target", a.mReferences, 1);
    t.Equal("and its message", one.References(), 2u);
    a.mThen = [&] { server.GeneralMessagePostToTarget(two.value, &a); };
    server.OnTick(0);
    t.Equal("one round", Take(log), "a1 b2 ");
    server.OnTick(0);
    t.Equal("the handler's post waits for the next", Take(log), "a2 ");
    server.OnTick(0);
    t.Equal("nothing more", Take(log), "");

    server.GeneralMessagePostToTarget(one.value, &a);
    server.GeneralMessagePostToTarget(two.value, &b);
    server.GeneralMessagePostToTarget(two.value, &b);
    server.CancelGeneralMessagePostsToTarget(&a);
    server.OnTick(0);
    t.Equal("cancelled", Take(log), "b2 b2 ");
    t.Equal("released", a.mReferences, 0);
    t.Equal("message let go", one.References(), 1u);
}

void CreatesMessages(Test &t)
{
    cGZMessageServer2 server;
    void *out = nullptr;
    t.True("unknown class", !server.CreateMessage(1, cIGZMessage2Standard::kIid, &out));
    t.True("standard", server.CreateMessage(cGZMessageServer2::kStandardMessageClsid, cIGZMessage2Standard::kIid, &out));
    auto *const message = static_cast<cRZMessage2Standard *>(out);
    t.Equal("one reference", message->mRefCount, 1u);
    t.Equal("no type", message->mType, 0u);
    message->Release();
    void *face = nullptr;
    server.AddRef(); // a server on the stack is not deleted through Release
    t.True("the server's face", server.QueryInterface(cIGZMessageServer2::kIid, &face));
    t.True("is the server", face == static_cast<cIGZMessageServer2 *>(&server));
    server.Release();
}

// ---- the first server ----

class Target1 : public cIGZMessageTarget {
public:
    Target1(std::string name, std::string &log) : mName(std::move(name)), mLog(log) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return static_cast<uint32_t>(++mReferences); }
    uint32_t Release() override { return static_cast<uint32_t>(--mReferences); }
    bool DoMessage(cGZMessage *message) override
    {
        mLog += mName + std::to_string(message->mId) + ":" + std::to_string(message->mData1) + " ";
        if (mThen) {
            const auto then = std::move(mThen);
            mThen = nullptr;
            then();
        }
        return true;
    }
    std::string mName;
    std::string &mLog;
    int mReferences = 0;
    std::function<void()> mThen;
};

cGZMessage Old(uint32_t id, uint32_t data)
{
    cGZMessage message = {};
    message.mId = id;
    message.mData1 = data;
    return message;
}

void FirstServerSends(Test &t)
{
    std::string log;
    Target1 a("a", log), b("b", log);
    cGZMessage one = Old(1, 10), none = Old(0, 0);
    cGZMessageServer server;
    server.AddNotification(&a, 0);
    server.AddNotification(&a, 1);
    server.AddNotification(&b, 1);
    server.AddNotification(&b, 1);
    server.MessageSend(&one);
    t.Equal("by id", Take(log), "a1:10 b1:10 ");
    server.MessageSend(&none);
    t.Equal("id 0 reaches no one", Take(log), "");
    a.mThen = [&] { server.RemoveNotification(&b, 1); };
    server.MessageSend(&one);
    t.Equal("b still gets this one", Take(log), "a1:10 b1:10 ");
    server.MessageSend(&one);
    t.Equal("not the next", Take(log), "a1:10 ");
    t.Equal("b released", b.mReferences, 0);
    server.RemoveNotification(&a, 1);
    server.RemoveNotification(&a, 0);
    t.Equal("a released", a.mReferences, 0);
}

void FirstServerQueue(Test &t)
{
    std::string log;
    Target1 a("a", log), b("b", log);
    cGZMessageServer server;
    server.AddNotification(&a, 5);
    cGZMessage first = Old(5, 1), second = Old(5, 2);
    server.MessagePost(&first, false);
    server.MessagePost(&second, true);
    first.mData1 = 99; // the queue holds copies
    t.Equal("queued", server.GetMessageQueueSize(), 2u);
    server.OnTick(0);
    t.Equal("urgent first, as posted", Take(log), "a5:2 a5:1 ");
    server.GeneralMessagePostToTarget(&second, &b);
    server.GeneralMessagePostToTarget(&second, &a);
    server.GeneralMessagePostToTarget(&second, &b);
    t.Equal("general posts hold no reference", b.mReferences, 0);
    server.CancelGeneralMessagePostsToTarget(&a);
    server.OnTick(0);
    t.Equal("to one target", Take(log), "b5:2 b5:2 ");
    server.RemoveNotification(&a, 5);
    t.Equal("released", a.mReferences, 0);
}

} // namespace

Area MessageTests()
{
    return {"messages and message servers",
            {{"data words", DataWords},
             {"message types", Types},
             {"owned payloads", OwnedPayloads},
             {"string payload", Strings},
             {"reference counting and copies", Counting},
             {"network message faces", NetFaces},
             {"wire format", WireFormat},
             {"wire edge cases", WireExtremes},
             {"delivery by type", SendsByType},
             {"changes during delivery", ChangesDuringSend},
             {"posted messages", PostsAndTicks},
             {"general posts", GeneralPosts},
             {"message creation", CreatesMessages},
             {"first server delivery", FirstServerSends},
             {"first server queues", FirstServerQueue}}};
}

} // namespace golden
