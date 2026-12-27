// The panels of a sim editor's dialog (src/ui/CASComponentList.h).
#include "ui/CASComponentList.h"

#include "ifaces/cIGZWin.h"

#include <algorithm>

CASComponentList::Component *CASComponentList::Get(int32_t index) const
{
    return index >= 0 && index < GetCount() ? mComponents[static_cast<size_t>(index)].Get() : nullptr;
}

void CASComponentList::Select(int32_t index)
{
    for (int32_t i = 0; i < GetCount(); ++i) {
        Component *const component = Get(i);
        const bool open = component->IsActive();
        if (i == index && !open) component->Open();
        if (i != index && open) component->Close();
    }
}

void CASComponentList::SelectWindow(uint32_t id)
{
    for (const auto &component : mComponents) {
        const bool chosen = component->GetWindow()->GetID() == id;
        if (chosen) component->GetWindow()->SetVisible(1);
        else component->GetWindow()->Hide();
        const bool open = component->IsActive();
        if (chosen && !open) component->Open();
        if (!chosen && open) component->Close();
    }
}

int32_t CASComponentList::Add(Component *component)
{
    if (!component) return -1;
    const auto same = std::find_if(mComponents.begin(), mComponents.end(), [component](const auto &other) {
        return other->GetWindow()->GetID() == component->GetWindow()->GetID();
    });
    if (same != mComponents.end()) return static_cast<int32_t>(same - mComponents.begin());
    mComponents.emplace_back(component);
    return GetCount() - 1;
}

CASComponentList::Component *CASComponentList::GetActive() const
{
    const auto active =
        std::find_if(mComponents.begin(), mComponents.end(), [](const auto &component) { return component->IsActive(); });
    return active != mComponents.end() ? active->Get() : nullptr;
}

int32_t CASComponentList::GetActiveIndex() const
{
    const auto active =
        std::find_if(mComponents.begin(), mComponents.end(), [](const auto &component) { return component->IsActive(); });
    return active != mComponents.end() ? static_cast<int32_t>(active - mComponents.begin()) : -1;
}

CASComponentList::Component *CASComponentList::Find(uint32_t windowId) const
{
    const auto found = std::find_if(mComponents.begin(), mComponents.end(), [windowId](const auto &component) {
        return component->GetWindow()->GetID() == windowId;
    });
    return found != mComponents.end() ? found->Get() : nullptr;
}

uint32_t CASComponentList::GetWindowId(int32_t index) const
{
    Component *const component = Get(index);
    return component ? component->GetWindow()->GetID() : 0;
}

void CASComponentList::Init(cITSUISimEditor *editor)
{
    for (const auto &component : mComponents) component->Init(editor);
}

CASComponentList::Component *__fastcall CASComponentListAdapters::Get(Self *self, void *, int32_t index)
{
    return self->Get(index);
}

CASComponentList::Component *__fastcall CASComponentListAdapters::GetActive(Self *self) { return self->GetActive(); }

int32_t __fastcall CASComponentListAdapters::Add(Self *self, void *, Self::Component *component)
{
    return self->Add(component);
}

void __fastcall CASComponentListAdapters::Init(Self *self, void *, cITSUISimEditor *editor)
{
    self->Init(editor);
}
