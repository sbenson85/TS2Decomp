#include "gz/cBaseParser.h"

namespace nGZCommandParser {

// The constructors' addresses for the hook table (and ConstructBaseParser).
#pragma comment(linker, "/alternatename:_AN_cBaseParser_Constructor=??0cBaseParser@nGZCommandParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_ParserNamespace_Constructor=??0ParserNamespace@nGZCommandParser@@QAE@XZ")

namespace {

template <typename Node, typename Table> void ConstructTable(Table &table)
{
    table.maxLoad = 0;
    table.head = nullptr;
    table.size = 0;
    // The sentinel is raw memory (a VariableNode's string is never constructed): only its links are set.
    table.head = static_cast<Node *>(::operator new(sizeof(Node)));
    table.head->next = table.head;
    table.head->prev = table.head;
    table.mask = 7;
    table.bucketCount = 8;
    table.maxLoad = 1.0f;
    // On the empty vector the library's _Assign_grow allocates exactly 16 words, as assign does.
    table.buckets.assign(16, table.head);
}

} // namespace

VariableTable::VariableTable() { ConstructTable<VariableNode>(*this); }

VariableTable::~VariableTable()
{
    ClearNodes(&head, head);
    ::operator delete(head, sizeof(VariableNode));
}

ParserNamespace::ParserNamespace() : mUseCount(0) {}

cFileSource *cBaseParser::NewFileSource()
{
    return new cFileSource;
}

cIParserSource *cBaseParser::NewSource()
{
    cFileSource *source = NewFileSource();
    if (source) source->AddRef();
    return source;
}

cBaseParser::cBaseParser()
{
    // The condition of the text outside any if: level 0, active.
    Condition outside{};
    outside.active = 1;
    mConditions.push_back(outside);
}

} // namespace nGZCommandParser
