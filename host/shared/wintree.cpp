#include "wintree.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace wintree {
namespace {

using GetParentFn = void *(__thiscall *)(void *);
using GetIntFn = uint32_t(__thiscall *)(void *);
using EnumCallback = bool(__cdecl *)(void *parent, uint32_t id, void *child, void *data);
using EnumChildrenFn = bool(__thiscall *)(void *, uint32_t, EnumCallback, void *);
using GetAreaFn = void(__thiscall *)(void *, int32_t *);
using IsFlagSetFn = bool(__thiscall *)(void *, uint32_t);

template <typename Fn> Fn Slot(void *object, int slot) { return reinterpret_cast<Fn>((*static_cast<void ***>(object))[slot]); }

struct Info {
    uint32_t id = 0, children = 0;
    int32_t area[4] = {};
    bool visible = false, enabled = false;
};

// The slot calls, each guarded: a fault (a slot the facts got wrong, a window freed meanwhile) fails the probe.
bool ReadInfo(void *window, Info *info)
{
    __try {
        info->id = Slot<GetIntFn>(window, kGetId)(window);
        info->children = Slot<GetIntFn>(window, kGetChildCount)(window);
        Slot<GetAreaFn>(window, kGetArea)(window, info->area);
        info->visible = Slot<IsFlagSetFn>(window, kIsFlagSet)(window, 1);
        info->enabled = Slot<IsFlagSetFn>(window, kIsFlagSet)(window, 2);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool __cdecl Collect(void *, uint32_t, void *child, void *data)
{
    static_cast<std::vector<void *> *>(data)->push_back(child);
    return true;
}

bool ReadChildren(void *window, std::vector<void *> *children)
{
    __try {
        Slot<EnumChildrenFn>(window, kEnumChildren)(window, kEnumAll, &Collect, children);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ReadParent(void *window, void **parent)
{
    __try {
        *parent = Slot<GetParentFn>(window, kGetParent)(window);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void Walk(void *window, int depth, const Probe &probe, std::string &out, uint32_t &count)
{
    out.append(static_cast<size_t>(depth) * 2, ' ');
    if (!window || !probe.isWindow(window)) {
        out += "? (not a window)\n";
        return;
    }
    if (count >= kMaxWindows) {
        out += "... (more than the dump's limit)\n";
        return;
    }
    ++count;
    out += probe.className(window);
    Info info;
    if (!ReadInfo(window, &info)) {
        out += " (fault)\n";
        return;
    }
    char text[160];
    std::snprintf(text, sizeof(text), " id=%08x area=%d,%d,%d,%d %s %s children=%u", info.id, info.area[0], info.area[1],
                  info.area[2], info.area[3], info.visible ? "vis" : "hid", info.enabled ? "ena" : "dis", info.children);
    out += text;
    if (probe.caption) {
        const std::string caption = probe.caption(window);
        if (!caption.empty()) {
            out += " text=\"";
            for (size_t i = 0; i < caption.size() && i < kMaxCaption; ++i) {
                const unsigned char c = static_cast<unsigned char>(caption[i]);
                if (c < 0x20 || c > 0x7e || c == '"' || c == '\\') {
                    std::snprintf(text, sizeof(text), "\\x%02x", c);
                    out += text;
                } else {
                    out += static_cast<char>(c);
                }
            }
            out += '"';
        }
    }
    std::vector<void *> children;
    if (info.children == 0) {
        out += '\n';
        return;
    }
    if (!ReadChildren(window, &children)) {
        out += " (fault listing children)\n";
        return;
    }
    if (children.size() != info.children) {
        std::snprintf(text, sizeof(text), " (listed %u)", static_cast<unsigned>(children.size()));
        out += text;
    }
    out += '\n';
    if (depth + 1 >= kMaxDepth) {
        out.append(static_cast<size_t>(depth + 1) * 2, ' ');
        out += "... (deeper than the dump's limit)\n";
        return;
    }
    for (void *child : children) Walk(child, depth + 1, probe, out, count);
}

} // namespace

void *Root(void *window, const Probe &probe)
{
    if (!window || !probe.isWindow(window)) return nullptr;
    for (int i = 0; i < kMaxDepth; ++i) {
        void *parent = nullptr;
        if (!ReadParent(window, &parent) || !parent || parent == window || !probe.isWindow(parent)) return window;
        window = parent;
    }
    return window;
}

uint32_t Dump(void *root, const Probe &probe, std::string &out)
{
    uint32_t count = 0;
    Walk(root, 0, probe, out, count);
    return count;
}

namespace {

bool ReadIdVisible(void *window, uint32_t *id, bool *visible)
{
    __try {
        *id = Slot<GetIntFn>(window, kGetId)(window);
        *visible = Slot<IsFlagSetFn>(window, kIsFlagSet)(window, 1);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool PathFrom(void *window, const Probe &probe, const uint32_t *ids, size_t count, int depth)
{
    if (count == 0) return true;
    if (depth >= kMaxDepth) return false;
    std::vector<void *> children;
    if (!ReadChildren(window, &children)) return false;
    for (void *child : children) {
        if (!child || !probe.isWindow(child)) continue;
        uint32_t id = 0;
        bool visible = false;
        if (!ReadIdVisible(child, &id, &visible) || id != ids[0] || !visible) continue;
        if (PathFrom(child, probe, ids + 1, count - 1, depth + 1)) return true;
    }
    return false;
}

} // namespace

bool VisiblePath(void *root, const Probe &probe, const uint32_t *ids, size_t count)
{
    if (!root || !probe.isWindow(root)) return false;
    return PathFrom(root, probe, ids, count, 0);
}

namespace {

// Resolves `object`'s vtable and MSVC x86 CompleteObjectLocator inside either module; all pointers in the RTTI graph
// must stay within that owning module. Only reads, guarded.
bool ReadLocator(const void *object, const Modules &modules, const Module **outMod, const uint32_t **outLocator,
                 const char **outName)
{
    if (!object) return false;
    __try {
        const auto *vtable = *static_cast<const uint32_t *const *>(object);
        const Module *mod = nullptr;
        if (modules.image.Contains(vtable, 0x1000)) mod = &modules.image;
        else if (modules.ours.Contains(vtable, 0x1000)) mod = &modules.ours;
        else return false;
        const auto *locator = reinterpret_cast<const uint32_t *>(vtable[-1]);
        if (!mod->Contains(locator) || locator[0] != 0) return false; // signature 0 (x86)
        const auto *type = reinterpret_cast<const char *>(locator[3]);
        if (!mod->Contains(type)) return false;
        const char *name = type + 8;
        if (std::strncmp(name, ".?AV", 4) != 0 && std::strncmp(name, ".?AU", 4) != 0) return false;
        if (outMod) *outMod = mod;
        if (outLocator) *outLocator = locator;
        if (outName) *outName = name;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

} // namespace

Module ModuleAt(const void *base)
{
    Module m;
    if (!base) return m;
    __try {
        const uintptr_t addr = reinterpret_cast<uintptr_t>(base);
        const auto *dos = static_cast<const IMAGE_DOS_HEADER *>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) return m;
        const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(addr + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE) return m;
        m.base = addr;
        m.size = nt->OptionalHeader.SizeOfImage;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        m = {};
    }
    return m;
}

bool IsWindow(const void *object, const Modules &modules)
{
    const Module *mod = nullptr;
    const uint32_t *locator = nullptr;
    if (!ReadLocator(object, modules, &mod, &locator, nullptr)) return false;
    __try {
        const auto *hierarchy = reinterpret_cast<const uint32_t *>(locator[4]);
        if (!mod->Contains(hierarchy)) return false;
        const uint32_t count = hierarchy[2];
        const auto *bases = reinterpret_cast<const uint32_t *>(hierarchy[3]);
        if (count > 64 || !mod->Contains(bases)) return false;
        for (uint32_t i = 0; i < count; ++i) {
            const auto *base = reinterpret_cast<const uint32_t *>(bases[i]);
            if (!mod->Contains(base) || !mod->Contains(reinterpret_cast<const void *>(base[0]))) continue;
            if (std::strcmp(reinterpret_cast<const char *>(base[0]) + 8, ".?AVcIGZWin@@") != 0) continue;
            if (base[2] == locator[1] && static_cast<int32_t>(base[3]) == -1) return true;
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

std::string ClassName(const void *object, const Modules &modules)
{
    const char *name = nullptr;
    if (!ReadLocator(object, modules, nullptr, nullptr, &name)) return "?";
    std::string s = name + 4;
    const size_t end = s.find("@@");
    return end == std::string::npos ? s : s.substr(0, end);
}

void *FaceOf(void *object, const char *decorated, const Modules &modules)
{
    const Module *mod = nullptr;
    const uint32_t *locator = nullptr;
    if (!decorated || !ReadLocator(object, modules, &mod, &locator, nullptr)) return nullptr;
    __try {
        if (locator[2] != 0) return nullptr;
        auto *complete = static_cast<uint8_t *>(object) - locator[1];
        const auto *hierarchy = reinterpret_cast<const uint32_t *>(locator[4]);
        if (!mod->Contains(hierarchy)) return nullptr;
        const uint32_t count = hierarchy[2];
        const auto *bases = reinterpret_cast<const uint32_t *>(hierarchy[3]);
        if (count > 64 || !mod->Contains(bases)) return nullptr;
        for (uint32_t i = 0; i < count; ++i) {
            const auto *base = reinterpret_cast<const uint32_t *>(bases[i]);
            if (!mod->Contains(base) || !mod->Contains(reinterpret_cast<const void *>(base[0]))) continue;
            if (std::strcmp(reinterpret_cast<const char *>(base[0]) + 8, decorated) != 0) continue;
            if (static_cast<int32_t>(base[3]) != -1) return nullptr;
            return complete + base[2];
        }
        return nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

} // namespace wintree
