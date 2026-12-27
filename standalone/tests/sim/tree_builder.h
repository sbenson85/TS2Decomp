#pragma once
// Behavior trees written as lists of nodes.
#include "tests/core/tree_bytes.h"

#include "rz/cRZString.h"
#include "simantics/PrimExpression.h"
#include "simantics/SimAnticsParams.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace golden {

constexpr uint16_t kTrue = 0xfffd, kFalse = 0xfffe; // the targets that end a tree

// The operand owners the tests use, with their numbers in the files.
enum Owner : uint8_t {
    kMyAttribute = 3,
    kStackObjectAttribute = 4,
    kLiteral = 7,
    kTemp = 8,
    kParam = 9,
    kStackObjectId = 10,
    kLocal = 25,
};

struct Operand {
    Owner owner;
    int16_t id;
};
inline Operand Literal(int value) { return {kLiteral, static_cast<int16_t>(value)}; }
inline Operand Temp(int index) { return {kTemp, static_cast<int16_t>(index)}; }
inline Operand Param(int index) { return {kParam, static_cast<int16_t>(index)}; }
inline Operand Local(int index) { return {kLocal, static_cast<int16_t>(index)}; }
inline Operand MyAttribute(int index) { return {kMyAttribute, static_cast<int16_t>(index)}; }
inline Operand StackObjectAttribute(int index) { return {kStackObjectAttribute, static_cast<int16_t>(index)}; }
inline Operand StackObjectId() { return {kStackObjectId, 0}; }

struct Node {
    uint16_t opcode;
    XPrimParam param;
    uint16_t onTrue, onFalse;
};

inline void PutWord(XPrimParam &param, size_t offset, int value)
{
    const auto word = static_cast<int16_t>(value);
    std::memcpy(&param.mData[offset], &word, sizeof word);
}

inline Node Expression(Operand lhs, ExpressionOperator op, Operand rhs, uint16_t onTrue, uint16_t onFalse = kFalse)
{
    Node node{2, {}, onTrue, onFalse};
    PutWord(node.param, 0, lhs.id);
    PutWord(node.param, 2, rhs.id);
    node.param.mData[5] = op;
    node.param.mData[6] = lhs.owner;
    node.param.mData[7] = rhs.owner;
    return node;
}

// Waits as many ticks as the parameter says, counting the parameter down.
inline Node Idle(int parameter, uint16_t onTrue)
{
    Node node{0, {}, onTrue, kFalse};
    PutWord(node.param, 0, parameter);
    return node;
}

// Makes the next object, after the stack object, whose attribute has the value the stack object.
inline Node SetToNextWithAttribute(int attribute, int value, uint16_t onTrue, uint16_t onFalse)
{
    Node node{0x1f, {}, onTrue, onFalse};
    node.param.mData[4] = 0; // among all the objects
    node.param.mData[8] = 2; // the attribute decides
    PutWord(node.param, 9, attribute);
    PutWord(node.param, 11, value);
    return node;
}

// Calls another tree with arguments read from operands.
inline Node Call(uint16_t tree, std::vector<Operand> operands, uint16_t onTrue, uint16_t onFalse)
{
    Node node{tree, {}, onTrue, onFalse};
    operands.resize(4, Literal(0));
    for (size_t i = 0; i < operands.size(); ++i) {
        node.param.mData[i * 3] = operands[i].owner;
        PutWord(node.param, i * 3 + 1, operands[i].id);
    }
    node.param.mData[12] = 1;
    return node;
}

inline TreePointer MakeTree(const char *name, uint8_t params, uint8_t locals, const std::vector<Node> &nodes)
{
    TreePointer tree = NewTree();
    const cRZString text(name);
    tree->SetName(text.AsInterface());
    tree->SetArgCount(params);
    tree->SetLocalCount(locals);
    for (const Node &node : nodes) tree->AddNode(node.opcode, node.onTrue, node.onFalse, &node.param);
    return tree;
}

} // namespace golden
