#pragma once
// Virtual padding slots for faces that declare only the slots a caller uses: N unnamed virtuals after Base's slots put
// the next declared method at its original vtable index.
namespace padslots {

// Defined (empty) padding slots, for interfaces the game's code only ever calls through.
template <class Base, int N> struct PadAfter : PadAfter<Base, N - 1> {
    virtual void pad(PadAfter *) {}
};
template <class Base> struct PadAfter<Base, 0> : Base {};

// Pure padding slots, for interfaces an implementing class must fill.
template <class Base, int N> struct PurePadAfter : PurePadAfter<Base, N - 1> {
    virtual void pad(PurePadAfter *) = 0;
};
template <class Base> struct PurePadAfter<Base, 0> : Base {};

} // namespace padslots
