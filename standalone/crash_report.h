#pragma once
// What an image-free program prints when it crashes (crash_report.cpp). It installs itself as the process's unhandled-exception
// filter; a program whose main code catches everything first calls it from there.
struct _EXCEPTION_POINTERS;

namespace crashreport {

void Print(const _EXCEPTION_POINTERS *info);

} // namespace crashreport
