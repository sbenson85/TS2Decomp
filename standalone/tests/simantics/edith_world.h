#pragma once
// The world of the language that describes nodes (cEdithLanguage): one kind of object whose trees it reads, and the
// string sets that name things. Every name in them is made up here.
#include "sim_world.h"

#include "ifaces/cIGZPersistResourceManagerStub.h"
#include "ts/cEdithLanguage.h"
#include "ts/cEdithLanguageFormattersL0.h"
#include "ts/cTSString.h"
#include "ts/cTSStringSet.h"
#include "ts/cTSTreeConstants.h"
#include "ts/cTSTreeProperties.h"

#include <tuple>

namespace golden {

// The string sets: texts by group, set and entry.
class StringTables final : public Refusing<ifaces::cIGZPersistResourceManagerStub, StringTables> {
public:
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint8_t GetResource(const void *key, uint32_t iid, void **out, int32_t, uint32_t) override
    {
        const auto &asked = *static_cast<const cGZPersistResourceKey *>(key);
        const auto found = mTexts.find({asked.type, asked.group, asked.instance});
        return found != mTexts.end() && found->second->QueryInterface(iid, out);
    }
    void Set(uint32_t type, uint32_t group, uint32_t set, uint32_t entry, const char *text)
    {
        mTexts[{type, group, set << 16 | entry}] = Hold(new cRZString(text));
    }

private:
    std::map<std::tuple<uint32_t, uint32_t, uint32_t>, Counted<cRZString>> mTexts;
};

// The service that says which language is spoken: English.
struct LanguageSlots7 : RefusedSlots<cIGZUnknown, 4> {
    virtual uint32_t GetLanguage() = 0; // slot 7
};
class SpokenLanguage final : public LanguageSlots7 {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetLanguage() override { return 1; }
};

class EdithWorld : public SimWorld {
public:
    static constexpr uint32_t kSetsGroup = 0x7fe59fd0, kGlobalObjectsGroup = 0x7fd46cd0;
    static constexpr uint32_t kToy = 0x500;         // the object whose trees are described
    static constexpr uint16_t kTree = 0x1000;       // the tree the nodes are in
    static constexpr uint16_t kHelperTree = 0x1005; // another one, called "helper"

    EdithWorld() : mLanguage(Hold(cEdithLanguage::Create())), mSharedFile(kSharedGroup, "Shared")
    {
        mSharedFile.AddRef();
        GetCOMDirector()->AddCls(kNameTableClass, reinterpret_cast<void *>(&cTSStringSet::Create));
        mFramework.mStrings = &mStrings;
        mFramework.mLanguageService = &mSpokenLanguage;
        mToyBehavior = MakeBehavior(*mLanguage, kOwnGroup, kSharedGroup);
        SimSelector &toy = AddDefinition(kToy, "the toy");
        toy.mBehavior = mToyBehavior.get();
        toy.mSharedFile = &mSharedFile;
        mLanguage->SetObject(As<cITSObjectSelector>(&toy));
        AddTree(kHelperTree, 0, 0, {Operands(0x31)}, "helper");
    }
    ~EdithWorld()
    {
        mLanguage->SetDescribedObject(0);
        mLanguage->SetDescribedStackObject(0);
    }

    // Names a value of a string set, whose entries count from 1.
    void Name(uint32_t set, uint32_t value, const char *text, uint32_t group = kSetsGroup)
    {
        mStrings.Set(cTSString::kStringTableType, group, set, value + 1, text);
    }
    // The names that most descriptions have in them.
    void NameOwnersAndPrimitives()
    {
        for (const auto &[owner, text] : {std::pair{3, "my"}, {4, "its"}, {8, "temp"}, {9, "argument"}, {10, "its id"},
                                          {14, "my need"}, {25, "register"}, {26, "constant"}})
            Name(0x84, owner, text);
        for (const auto &[opcode, text] : {std::pair{0x08, "Roll"}, {0x0b, "Measure"}, {0x1f, "Step"}, {0x7e, "Script"}})
            Name(0x8b, opcode, text);
        Name(0x8d, 8, "looks");
        Name(0x8d, 11, "number");
    }

    // The node, as one of kTree. It lives until the next call.
    cITSBehaviorNode *Put(const Node &node, int16_t format = static_cast<int16_t>(0x8007))
    {
        cTSBehaviorTree &tree = AddTree(kTree, 4, 4, {node}, "caller");
        tree.SetFormatVersion(format);
        return static_cast<cITSBehaviorNode *>(tree.GetNode(0));
    }
    // What the whole node does.
    std::string Describe(const Node &node)
    {
        cRZString text;
        mLanguage->DescribeNode(mToyBehavior.get(), kTree, Put(node), &text);
        return text.ToChar();
    }
    // What its operands mean.
    std::string DescribeOperands(const Node &node, int16_t format = static_cast<int16_t>(0x8007))
    {
        cRZString text;
        mLanguage->DescribeOperands(Put(node, format), &text, kTree);
        return text.ToChar();
    }
    // A variable, after the word "a ".
    std::string DescribeVariable(uint32_t owner, int index, bool hideOwner = false)
    {
        cRZString text("a ");
        mLanguage->DescribeOperand(mToyBehavior.get(), owner, static_cast<uint16_t>(index), &text, kTree, hideOwner);
        return text.ToChar();
    }

    // The names of a tree's parameters and locals.
    cTSTreeProperties &NameVariables(uint16_t tree, const std::vector<const char *> &params,
                                     const std::vector<const char *> &locals = {})
    {
        auto names = Hold(cTSTreeProperties::Create());
        cTSTreeProperties &made = *names;
        for (const auto &[scope, texts] : {std::pair{0, &params}, {1, &locals}}) {
            for (size_t i = 0; i < texts->size(); ++i) {
                cRZString text((*texts)[i]);
                made.SetName(scope, static_cast<int16_t>(i), &text);
            }
        }
        mSystem.mResources[{kVariableNames, tree}] =
            Counted<cIGZUnknown>(static_cast<cITSTreeProperties *>(names.release()));
        return made;
    }
    // A table of constants with their values.
    void AddConstants(uint16_t id, const char *name, const std::vector<std::pair<const char *, int16_t>> &constants)
    {
        auto table = Hold(cTSTreeConstants::Create());
        const cRZString text(name);
        table->SetName(&text);
        for (const auto &[constantName, value] : constants) {
            cITSTreeConstant *const constant = table->GetConstant(table->AddConstant());
            constant->SetName(constantName);
            constant->SetValue(value);
        }
        mSystem.mResources[{cTSTreeConstants::kClassId, id}] =
            Counted<cIGZUnknown>(static_cast<cITSTreeConstants *>(table.release()));
    }

    static constexpr uint32_t kVariableNames = 0x54505250, kNameTableClass = 0xdb4cb0f9;

    StringTables mStrings;
    Counted<cEdithLanguage> mLanguage;
    Counted<cTSBehavior> mToyBehavior;

private:
    SpokenLanguage mSpokenLanguage;
    bhavrun::BhavFileRef mSharedFile;
};

} // namespace golden
