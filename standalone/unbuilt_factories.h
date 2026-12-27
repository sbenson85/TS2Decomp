#pragma once
// The classes a program without the game's image was asked for and can't make (unbuilt_factories.cpp).

namespace unbuilt {

// How many classes were asked for so far.
unsigned RequestedCount();

// To stderr: each class asked for, and how often its factory ran (a director two others share is asked twice for a class
// nobody has). Printed at exit too; a program that ends without exit handlers (a crash)
// calls it itself. Prints once, and nothing when no class was asked for.
void PrintRequested();

} // namespace unbuilt
