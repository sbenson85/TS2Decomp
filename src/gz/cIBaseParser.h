#pragma once
// nGZCommandParser::cIBaseParser: the command parser's interface (cBaseParser's face at +0x1b8, the image's 0xe7db4c;
// its own pure table 0xdb574c). It derives virtually from cIGZUnknown, so its object carries a vbptr at +4 and
// QueryInterface / AddRef / Release are not in its table: 51 slots, in the image's order. RVAs are 1.18.0.187.
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZString;
class cIGZOStream;

namespace nGZCommandParser {

class EvalFunctionTable;
class cIBlockCommand;

class cIBaseParser : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x95035f4;

    virtual bool Initialise(uint8_t caseSensitive) = 0;                 // 0
    virtual bool Shutdown() = 0;                                        // 1
    virtual void SetVersionRange(int32_t lowest, int32_t highest) = 0;  // 2
    virtual void SetContextState(void *state) = 0;                      // 3
    virtual void RegisterCommand(void *command) = 0;                    // 4 a cICommand
    virtual bool UnregisterCommand(const char *name) = 0;               // 5
    virtual bool UnregisterCommandObject(void *command) = 0;            // 6
    virtual void RegisterMetaCommand(void *command) = 0;                // 7 an expression function
    virtual void RestartViaReset() = 0;                                 // 8
    virtual void Reset() = 0;                                           // 9
    virtual void ResetBlocks() = 0;                                     // 10
    virtual void NoOp() = 0;                                            // 11
    virtual void RunFile(const char *path, uint32_t flags) = 0;         // 12
    virtual void RunFiles(const char *pattern, uint32_t flags) = 0;     // 13
    virtual void RunText(char *text, uint32_t size, const char *fileName) = 0; // 14
    virtual void RunLine(const char *text) = 0;                         // 15
    virtual void PushOpenBlock(cIBlockCommand *block) = 0;              // 16
    virtual void PushMetaBlock(void *block) = 0;                        // 17
    virtual void PopMetaBlock() = 0;                                    // 18
    virtual void RunExpandedText(const char *name, const char *text) = 0; // 19
    virtual void PushNamespace(const char *name) = 0;                   // 20
    virtual void PopNamespace() = 0;                                    // 21
    virtual void PurgeNamespace(const char *name) = 0;                  // 22
    virtual EvalFunctionTable *GetFunctions() = 0;                      // 23
    virtual void SetOutput(cIGZOStream *output) = 0;                    // 24 (counted)
    virtual void SetHandler(void *handler) = 0;                         // 25 (counted)
    virtual void SetSource(void *source) = 0;                           // 26 a cIParserSource (counted)
    virtual const char *FindVariable(const char *name) = 0;             // 27
    virtual const char *GetNamespacePath() = 0;                         // 28
    virtual void ExpandVariables(cIGZString *text, bool parenthesize) = 0; // 29
    virtual bool EvalBool(const char *text) = 0;                        // 30
    virtual float EvalFloat(const char *text) = 0;                      // 31
    virtual int32_t EvalInt(const char *text) = 0;                      // 32
    virtual uint32_t EvalUint(const char *text) = 0;                    // 33
    virtual float *EvalVector2(float *out, const char *text, uint32_t minimum) = 0; // 34
    virtual float *EvalVector3(float *out, const char *text, uint32_t minimum) = 0; // 35
    virtual float *EvalVector4(float *out, const char *text, uint32_t minimum) = 0; // 36
    virtual float *EvalColorRGBA(float *out, const char *text) = 0;     // 37
    virtual float *EvalColorARGB(float *out, const char *text) = 0;     // 38
    virtual float *EvalColorRGB(float *out, const char *text) = 0;      // 39
    virtual uint32_t CommandCount() = 0;                                // 40
    virtual void *CommandAt(uint32_t index) = 0;                        // 41
    virtual uint8_t IsInitialised() = 0;                                // 42
    virtual uint8_t IsCaseSensitive() = 0;                              // 43
    virtual const char *GetText() = 0;                                  // 44
    virtual int32_t GetVersion() = 0;                                   // 45
    virtual const char *GetFileName() = 0;                              // 46
    virtual uint32_t GetLine() = 0;                                     // 47
    virtual bool HasDefinition(const char *name) = 0;                   // 48
    virtual bool HasCommand(const char *name) = 0;                      // 49
    virtual void *GetSource() = 0;                                      // 50
};

} // namespace nGZCommandParser
