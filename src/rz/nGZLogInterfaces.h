#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdarg>
#include <cstdint>
#include <string>

// nGZLog's pure interfaces (RVAs 1.18.0.187), split out of nGZLog.h so callers that only talk to the log through its
// faces need not pull in the concrete classes. nGZLog.h includes this header.
class cIGZOStream;
class cIGZString;
class cRZString;

namespace nGZLog {

// ---- The record, formatter and filter interfaces ------------------------------------------------------------------
// None of the three has a destructor slot: the objects are deleted through their cRZUnknown face (at +4).

// cIGZLogRecord (iid 0xcca124a1, base table 0xeb458c): one record as the formatters and filters read it.
class cIGZLogRecord : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcca124a1;
    virtual int32_t Level() = 0;         // slot 3
    virtual const char *Message() = 0;   // slot 4
    virtual const char *Group() = 0;     // slot 5
    virtual int32_t Time() = 0;          // slot 6: milliseconds on the service's time stamp
    virtual int32_t Frame() = 0;         // slot 7
    virtual int32_t CpuTime() = 0;       // slot 8
    virtual int32_t ExtraNumber() = 0;   // slot 9: the formatter's 'C'
    virtual int32_t SinceLast() = 0;     // slot 10: the time since the output's last record
    virtual int32_t Number() = 0;        // slot 11
    virtual const char *File() = 0;      // slot 12
    virtual int32_t Line() = 0;          // slot 13
};

// cIGZLogFormatter (iid 0xcca124b6, base table 0xeb45c8): turns a record into text.
class cIGZLogFormatter : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcca124b6;
    virtual void SetFormat(int32_t level, const char *preset) = 0;  // slot 3
    virtual cRZString *Format(cIGZLogRecord *record) = 0;          // slot 4: the composed text
    virtual void Write(cIGZOStream *stream) = 0;                   // slot 5: the configuration text
    virtual std::string *SetName(const char *name) = 0;            // slot 6
    virtual const char *Name() = 0;                                // slot 7
    virtual cIGZLogFormatter *Clone() = 0;                         // slot 8
};

// cIGZLogFilter (iid 0x2ca92615): whether an output takes a record.
class cIGZLogFilter : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2ca92615;
    virtual bool AcceptFirst(cIGZLogRecord *record) = 0;           // slot 3
    virtual bool Accept(cIGZLogRecord *record) = 0;                // slot 4
    virtual void Write(cIGZOStream *stream) = 0;                   // slot 5: the configuration text
    virtual std::string *SetName(const char *name) = 0;            // slot 6
    virtual const char *Name() = 0;                                // slot 7
    virtual cIGZLogFilter *Clone() = 0;                            // slot 8
};

// cIGZLogFilterGroupLevels (iid 0xaca92697, base table 0xeb45f0): a filter with a level per group.
class cIGZLogFilterGroupLevels : public cIGZLogFilter {
public:
    static constexpr uint32_t kIid = 0xaca92697;
    virtual void SetGroupLevel(const char *group, int32_t level) = 0; // slot 9
    virtual int32_t GroupLevel(const char *group) = 0;                // slot 10
};

// nGZLog's output back-end interface (iid 0x49b84afb; the base table 0xeb4b48 is the full interface, slot 5 pure). The
// service keeps its outputs by this face; the write path asks AcceptFirst / Accept and then calls Output.
class cIOutputBackEnd : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x49b84afb;
    virtual bool AcceptFirst(cIGZLogRecord *record) = 0;           // slot 3
    virtual bool Accept(cIGZLogRecord *record) = 0;                // slot 4
    virtual void Output(cIGZLogRecord *record) = 0;                // slot 5: writes one record
    virtual cIGZLogFormatter *Formatter() = 0;                     // slot 6
    virtual void SetFormatter(cIGZLogFormatter *formatter) = 0;    // slot 7; eax-ignored: the callers (0xc9cdd7, 0xc9e6c7) reload eax at once
    virtual cIGZLogFilter *Filter() = 0;                           // slot 8
    virtual void SetFilter(cIGZLogFilter *filter) = 0;             // slot 9; eax-ignored: the callers (0xc9cddf, 0xc9e659) reload eax at once
    virtual std::string *SetName(const char *name) = 0;            // slot 10
    virtual const char *Name() = 0;                                // slot 11
    virtual void SetEnabled(uint8_t enabled) = 0;                  // slot 12
    virtual uint8_t Enabled() = 0;                                 // slot 13
    virtual void SetSynchronous(uint8_t synchronous) = 0;          // slot 14
    virtual uint8_t Synchronous() = 0;                             // slot 15
    virtual void SetFlushInterval(int32_t interval) = 0;           // slot 16
    virtual int32_t FlushInterval() = 0;                           // slot 17
    virtual bool FlushDue() = 0;                                   // slot 18: counts a record
    virtual void WriteConfig(cIGZOStream *stream) = 0;             // slot 19: the configuration text
    virtual int32_t GroupLevel(const char *group) = 0;             // slot 20
    virtual void Flush() = 0;                                      // slot 21
    virtual uint32_t LastTime() = 0;                               // slot 22: the time of the last record given
    virtual void SetLastTime(uint32_t time) = 0;                   // slot 23
    virtual ~cIOutputBackEnd() noexcept(false) = default;          // slot 24 (the deleting destructor)
};

using NameCallback = void(__stdcall *)(void *arg, const char *name);

// nGZLog::cIService (iid 0x09b69c46): the log service's own interface, slots 3-29 of the game's vtable 0xeb4674. The
// bodies are cService's; each slot's comment is at its override there.
class cIService : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x09b69c46;

    virtual const char *LevelName(int32_t level) = 0;                                       // 3
    virtual int32_t ParseLevelName(const char *text) = 0;                                   // 4
    virtual void AddAlias(const char *key, const char *value) = 0;                          // 5
    virtual void AddFormatter(const char *name) = 0;                                        // 6
    virtual void SetFormatterFormat(const char *name, uint32_t index, const char *format) = 0; // 7
    virtual void SetLevelLimit(uint32_t level) = 0;                                         // 8: the level Log accepts up to
    virtual uint8_t SetFilterGroupLevel(const char *pattern, const char *group, int32_t level) = 0; // 9
    virtual void AddFilter(const char *name) = 0;                                           // 10
    virtual uint8_t AddOutput(const char *name, cIOutputBackEnd *output) = 0;               // 11
    virtual uint8_t QueryOutput(const char *name, void **ppv) = 0;                          // 12
    virtual bool RemoveOutput(const char *name) = 0;                                        // 13
    virtual uint32_t ClearOutputs() = 0;                                                    // 14
    virtual void SetOutputEnabled(const char *name, uint32_t enabled) = 0;                  // 15
    virtual void SetOutputFilter(const char *name, const char *filter) = 0;                 // 16
    virtual void SetOutputFormatter(const char *name, const char *formatter) = 0;           // 17
    virtual void SetOutputFlushInterval(const char *name, uint32_t interval) = 0;           // 18
    virtual void SetOutputSynchronous(const char *name, uint32_t synchronous) = 0;          // 19
    virtual uint8_t SetOutputGroupLevel(const char *pattern, const char *group, int32_t level) = 0; // 20
    virtual uint8_t AddStreamOutput(const char *name, cIGZOStream *stream) = 0;             // 21
    virtual uint8_t AddFileOutput(const char *name, const char *path, uint8_t append, uint8_t deferOpen) = 0; // 22
    virtual void TimestampedName(cIGZString *name) = 0;                                     // 23
    virtual void WriteConfig(cIGZOStream *stream) = 0;                                      // 24
    virtual void EnumerateNames(void *arg, NameCallback callback) = 0;                      // 25
    virtual void SetFrame(uint32_t frame) = 0;                                              // 26: the frame records carry
    virtual uint8_t Log(const char *group, int32_t level) = 0;                              // 27
    virtual void Write(const char *file, uint32_t line, const char *group, int32_t level, const char *format,
                       va_list args) = 0;                                                   // 28
    virtual uint32_t FlushOutputs() = 0;                                                    // 29
};

} // namespace nGZLog
