// The tests of Quick-fire staff: the port's All Staff panel rows and list handler (src/game/ui/ui_allStaffPanel.cpp), the
// boots (src/game/ui/QuickFireStaff.cpp) and the game's own list control (src/game/ui/InterfaceListControl2.cpp), with
// the mod off and on. The windows, the drawing and the staff are fakes here.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <vector>

#include "InterfaceFont.h"
#include "InterfaceScrollBar.h"
#include "InterfaceWindow.h"
#include "QuickFireStaff.h"
#include "ThingReceivers.h"
#include "UI_Base.h"
#include "World.h"
#include "analyser.h"
#include "mods.h"
#include "platform/arena.h"
#include "platform/msl.h"
#include "ui_DrawObject.h"
#include "ui_controls.h"
#include "ui_main.h"

namespace tpw::mods {
void SwitchOn_quick_fire_staff(Hooks& hooks);   // quick_fire_staff.cpp; the launcher's catalog declares it too
}

InterfaceWindow* AllStaffLCFormat();
void AllStaffLCPostFormat(InterfaceWindow* window);
int32_t AllStaffPanelLCHandler(InterfaceWindow* window, int32_t message, int32_t a, int32_t b);

namespace {

int gFailures = 0;

void Check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++gFailures;
}

constexpr int kBootId = 0x6f10;
constexpr uint32_t kBootArtwork = 0x16d7940bu;   // the staff status panel's fire button
constexpr int kStride = 16;                      // a worker's address is kStride times its number, from the arena's base

alignas(16) uint8_t gWorkers[kStride * 4096];
std::vector<int> gSacked;                        // the staff fired, in order
std::vector<int> gSackedWithCount;               // how many rows the list had when each was
std::vector<std::vector<int32_t>> gDefaults;     // the messages that reached the panel's default handler
std::map<const InterfaceWindow*, int32_t> gValues;
std::map<const InterfaceWindow*, std::u16string> gTexts;
std::map<const InterfaceWindow*, int> gShown;
int gLiveStrings = 0;
int32_t gHint = -1;                              // the help text number the bottom hint shows
int gHintAsked = 0;
bool gArtworkMissing = false;
bool gOtherArtwork = false;
InterfaceListControl2* gList = nullptr;
alignas(16) uint8_t gArtwork[1024];
alignas(16) uint8_t gFont[1024];

}  // namespace

// ---- the arena: windows from the heap, staff from gWorkers
namespace tpw {
uint8_t* gArenaBase = gWorkers;
void* ArenaAlloc(std::size_t size) { return std::calloc(1, size); }
bool InArena(const void*) { return true; }
void ArenaFree(void* block) { std::free(block); }
}  // namespace tpw

// ---- the staff
void CStaff::SackMe() {
    gSacked.push_back(static_cast<int>((reinterpret_cast<uint8_t*>(this) - gWorkers) / kStride));
    gSackedWithCount.push_back(gList->mItemCount);
}

// ---- the strings of the list's text cells
uint32_t wcslen(const char16_t* text) {
    uint32_t length = 0;
    while (text[length] != 0) ++length;
    return length;
}
int32_t wcsncmp(const char16_t* a, const char16_t* b, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) {
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
        if (a[i] == 0) break;
    }
    return 0;
}
LCString::LCString(const char16_t* text) {
    const uint32_t length = wcslen(text);
    char16_t* copy = new char16_t[length + 1];
    std::memcpy(copy, text, (length + 1) * sizeof(char16_t));
    mRep = new LCStringRep{static_cast<int32_t>(length), static_cast<int32_t>(length), 1, copy};
    ++gLiveStrings;
}
void LCString::assign(const char16_t*, uint32_t) {}
namespace online_callee {
void WStringDtor(void* self, int16_t) {
    LCString* string = static_cast<LCString*>(self);
    delete[] string->mRep->mData;
    delete string->mRep;
    delete string;
    --gLiveStrings;
}
}  // namespace online_callee

// ---- the windows: a tree with rectangles, values and texts
int32_t gUIAutoRedraw;
int16_t gUIRealScreenHeight = 0x600;
InterfaceWindow::InterfaceWindow(InterfaceWindow* parent, int32_t attributes, int32_t id, int16_t left, int16_t top, int16_t right,
                                 int16_t bottom) {
    mParent = parent;
    mChild = nullptr;
    mNext = nullptr;
    mAttributes = attributes;
    mId = id;
    mRect.Set(left, top, right, bottom);
    mClientRect.Set(left, top, right, bottom);
    if (parent == nullptr) return;
    InterfaceWindow** link = &parent->mChild;
    while (*link != nullptr) link = &(*link)->mNext;
    *link = this;
}
InterfaceWindow::~InterfaceWindow() {}
void InterfaceWindow::DrawFunction() {}
void InterfaceWindow::CalcClientArea() {}
int32_t InterfaceWindow::WhatAmI() { return 1; }
void InterfaceWindow::ClientDraw() {}
int16_t InterfaceWindow::Enable(int16_t) { return 0; }
int32_t InterfaceWindow::operator-(InterfaceWindow&) { return 0; }
int32_t InterfaceWindow::SetValue(int32_t value) {
    gValues[this] = value;
    return 1;
}
int32_t InterfaceWindow::GetValue() { return gValues[this]; }
int32_t InterfaceWindow::SetText(char16_t* text) {
    gTexts[this] = text;
    return 1;
}
char16_t* InterfaceWindow::GetText() { return nullptr; }
int32_t InterfaceWindow::GetHelpText() { return mHelpText; }
void InterfaceWindow::SetTextOffset(int32_t, int32_t) {}
InterfaceWindow* InterfaceWindow::CreateObject(int32_t, int32_t attributes, int32_t id, int16_t left, int16_t top, int16_t right,
                                               int16_t bottom) {
    return new InterfaceWindow(this, attributes, id, left, top, right, bottom);
}
int32_t InterfaceWindow::GetDims(int16_t* width, int16_t* height, int16_t) {
    mRect.GetDims(width, height);
    return 1;
}
int32_t InterfaceWindow::SetPosition(int32_t left, int32_t top, int32_t right, int32_t bottom) {
    mRect.Set(static_cast<int16_t>(left), static_cast<int16_t>(top), static_cast<int16_t>(right), static_cast<int16_t>(bottom));
    mClientRect.Set(mRect.mLeft, mRect.mTop, mRect.mRight, mRect.mBottom);
    return 1;
}
int32_t InterfaceWindow::SetClientRect(CoolRect* rect) {
    mClientRect.Set(rect->mLeft, rect->mTop, rect->mRight, rect->mBottom);
    return 1;
}
void InterfaceWindow::setZ(int16_t z) { mZ = z; }
void InterfaceWindow::SetDrawObject(InterfaceDrawObject* object) { mDrawObject = object; }
void InterfaceWindow::SetClientDrawObject(InterfaceDrawObject* object) { mClientDrawObject = object; }
void InterfaceWindow::SetFont(InterfaceFont*) {}
void InterfaceWindow::SetClientDrawText(char16_t*) {}
void InterfaceWindow::SetFontJust(int32_t, int32_t) {}
InterfaceWindow* InterfaceWindow::GetChild(int32_t) { return mChild; }
InterfaceWindow* InterfaceWindow::GetNext() { return mNext; }
InterfaceWindow* InterfaceWindow::GetWindow(int32_t id) {
    for (InterfaceWindow* child = mChild; child != nullptr; child = child->mNext) {
        if (child->mId == id) return child;
    }
    return nullptr;
}
int16_t InterfaceWindow::GetVisibility() { return 1; }
int32_t InterfaceWindow::Show(int16_t on) {
    gShown[this] = on;
    return 1;
}
int32_t InterfaceWindow::CallDefaultWindowHandler(int32_t message, int32_t a, int32_t b) {
    // The frames and the questions for the help text are not counted; the second is answered as the game's default does.
    if (message == 0x1e) return 77;
    if (message == 0xc) {
        gUIHelpTextResult = GetHelpText();
        return static_cast<int32_t>(reinterpret_cast<intptr_t>(&gUIHelpTextResult));
    }
    gDefaults.push_back({message, a, b});
    return 77;
}
int32_t UI_PostMessage(InterfaceWindow*, int32_t, int32_t, int32_t) { return 0; }

// ---- the bottom hint: as the game's (CUIHelpWindow, ui_tooltip.cpp), it asks the window when the pointer enters it and when
// it is told to work the text out again, and at no other time
int16_t gUIPointerX = -1;
int16_t gUIPointerY = -1;
int32_t gUIHelpTextResult = -1;
InterfaceHelpText::InterfaceHelpText() : mEnabled(1), mWindow(nullptr) {}
InterfaceHelpText::~InterfaceHelpText() {}
void InterfaceHelpText::ShowHelpText() {
    const int32_t answer = AllStaffPanelLCHandler(mWindow, 0xc, 0, 0);
    if (answer != static_cast<int32_t>(reinterpret_cast<intptr_t>(&gUIHelpTextResult))) gUIHelpTextResult = -2;
    gHint = gUIHelpTextResult;
    ++gHintAsked;
}
void InterfaceHelpText::HideHelpText() {}
void InterfaceHelpText::Enable() {}
void InterfaceHelpText::Disable() {}
void InterfaceHelpText::Show() {}
void InterfaceHelpText::Hide() {}
void InterfaceHelpText::Update() { ShowHelpText(); }
void InterfaceHelpText::OnMouseMoved(int16_t, int16_t) {}
void InterfaceHelpText::OnMouseMovedIn(InterfaceWindow* window) {
    mWindow = window;
    ShowHelpText();
}
void InterfaceHelpText::OnMouseMovedOut() { mWindow = nullptr; }
void InterfaceHelpText::OnMouseDown() {}
void InterfaceHelpText::OnFrame() {}
void InterfaceHelpText::OnHideOrDelete(InterfaceWindow*) {}
void InterfaceHelpText::Init() {}
void InterfaceHelpText::DeInit() {}
InterfaceHelpText gUIDefaultHelpText;
InterfaceHelpText* gUIHelpText = &gUIDefaultHelpText;
int32_t UI_SendMessage(InterfaceWindow*, int32_t, int32_t, int32_t) { return 0; }

InterfaceListControl2::InterfaceListControl2(InterfaceWindow* p, int32_t a, int32_t id, int16_t l, int16_t t, int16_t r, int16_t b)
    : InterfaceWindow(p, a, id, l, t, r, b) {}
InterfaceListControl2::~InterfaceListControl2() {}
void InterfaceListControl2::CalcClientArea() {}
void InterfaceListControl2::ClientDraw() {}
int32_t InterfaceListControl2::WhatAmI() { return 7; }

InterfaceScrollBar::InterfaceScrollBar(InterfaceWindow* p, int32_t a, int32_t id, int16_t l, int16_t t, int16_t r, int16_t b)
    : InterfaceWindow(p, a, id, l, t, r, b) {}
InterfaceScrollBar::~InterfaceScrollBar() {}
void InterfaceScrollBar::DrawFunction() {}
void InterfaceScrollBar::CalcClientArea() {}
int32_t InterfaceScrollBar::WhatAmI() { return 3; }
void InterfaceScrollBar::ClientDraw() {}
int16_t InterfaceScrollBar::Enable(int16_t a) { return InterfaceWindow::Enable(a); }
int32_t InterfaceScrollBar::SetValue(int32_t a) { return InterfaceWindow::SetValue(a); }
int32_t InterfaceScrollBar::GetValue() { return InterfaceWindow::GetValue(); }
void InterfaceScrollBar::SetMinMax(int32_t, int32_t) {}
void InterfaceScrollBar::SetPageValue(int32_t) {}

// ---- the panel's other callees. The draw objects' classes have long chains of bases that nothing here uses, so their
// constructors are plain functions under the names of the real ones.
#define TPW_TEXT_(x) #x
#define TPW_TEXT(x) TPW_TEXT_(x)
#define TPW_NAMED(name) __asm__(TPW_TEXT(__USER_LABEL_PREFIX__) name)
extern "C" {
void FakeTextSpriteCtor(void* self, void* data) TPW_NAMED("_ZN25InterfaceTextObjectSpriteC1EPv");
void FakeCashTextCtor(void* self, void* data) TPW_NAMED("_ZN23InterfaceCashTextObjectC1EPv");
void FakeGradientCtor(void* self, void* mesh) TPW_NAMED("_ZN28InterfaceDrawEngineHGradientC1EPv");
void FakeTextSpriteCtor(void*, void*) {}
void FakeCashTextCtor(void*, void*) {}
void FakeGradientCtor(void*, void*) {}
}
InterfaceDrawObject* DrawObjectLibrary::FindDrawObject(uint32_t hash) {
    gOtherArtwork |= hash != kBootArtwork;
    return gArtworkMissing ? nullptr : reinterpret_cast<InterfaceDrawObject*>(gArtwork);
}
InterfaceFont* GetFontTableEntry(uint32_t) { return reinterpret_cast<InterfaceFont*>(gFont); }
int32_t InterfaceFont::GetHeight() { return 20; }
void UIMain_IndentClient(InterfaceWindow*, int16_t, int16_t) {}
const char16_t* UIMain_GetString(int32_t) { return u""; }
InterfaceWindow* gStaffPanel;
CWorld* gGameWorld;
void FillAllStaffList(StaffType, int32_t) {}
CParkAnalyser* CWorld::GetParkAnalyser() { return nullptr; }
int32_t CParkAnalyser::AverageHappinessOfStaffType(CThing::ThingModel) const { return 0; }

namespace {

constexpr int kRows = 8;
constexpr int kRowHeight = 26;   // 20 * 0x600 / 0x600 + 6

struct Panel {
    InterfaceWindow* parent;
    InterfaceListControl2* list;
    InterfaceScrollBar* bar;
};

// The panel's list as CreateAllStaffPanel makes it: five columns, sorted by name or by another text, eight rows.
Panel MakePanel() {
    Panel panel;
    panel.parent = new InterfaceWindow(nullptr, 0, 0x320, 0, 0, 2000, 1000);
    panel.list = new InterfaceListControl2(panel.parent, 0x11, 0x321, 100, 50, 1100, 50 + kRows * kRowHeight);
    InterfaceListControl2* list = panel.list;
    list->mCurrentEntry = -1;
    list->mFirstEntry = -1;
    list->mColumns = new CoolRect[5];
    list->mColumnCount = 5;
    for (int16_t i = 0; i < 5; ++i) {
        list->mColumns[i].Set(static_cast<int16_t>(100 + 200 * i), 0, static_cast<int16_t>(300 + 200 * i), 1);
        list->SetColumnType(i, i < 2 ? kLCText : kLCNumber);
    }
    list->mListRect.Set(100, 50, 1100, 50 + kRows * kRowHeight);
    panel.bar = new InterfaceScrollBar(list, 1, 1, 1100, 50, 1120, 50 + kRows * kRowHeight);
    list->SetColumnFormatsAll(AllStaffLCFormat, AllStaffLCPostFormat);
    gList = list;
    gSacked.clear();
    gSackedWithCount.clear();
    gDefaults.clear();
    return panel;
}

std::u16string NameOf(int worker) {
    char text[16];
    std::snprintf(text, sizeof text, "W%04d", worker);
    std::u16string name;
    for (const char* c = text; *c != 0; ++c) name.push_back(static_cast<char16_t>(*c));
    return name;
}

void Add(InterfaceListControl2* list, int worker) {
    const std::u16string name = NameOf(worker);
    UI_LCAdd item[5];
    for (UI_LCAdd& cell : item) cell.mRaw = 0;
    item[0].mText = name.c_str();
    item[1].mText = u"working";
    item[2].mInt = worker;
    list->AddItem(item, worker * kStride, -1, 1);
}

// The staff in the list's order, by the list's own reading of it.
std::vector<int> Listed(InterfaceListControl2* list) {
    std::vector<int> staff;
    for (int32_t i = 0; i < list->mItemCount; ++i) {
        int32_t data = -1;
        staff.push_back(list->GetData(i, &data) != 0 ? data / kStride : -1);
    }
    return staff;
}

// The rows on the screen say what the list holds, and the current entry and the top are inside it.
bool Consistent(const Panel& panel) {
    InterfaceListControl2* list = panel.list;
    const std::vector<int> staff = Listed(list);
    const int count = static_cast<int>(staff.size());
    const int highest = count > kRows ? count - kRows : 0;
    if (list->mTopEntry < 0 || list->mTopEntry > highest) return false;
    if (list->mCurrentEntry < -1 || list->mCurrentEntry >= count) return false;
    if (count > kRows && gValues[panel.bar] != list->mTopEntry) return false;
    if (gLiveStrings != 2 * count) return false;
    if (count == 0 && list->mFirstEntry != -1) return false;
    for (int row = 0; row < kRows; ++row) {
        const int position = list->mTopEntry + row;
        InterfaceWindow* window = list->mItemWindows[row];
        if (gShown[window] != (position < count ? 1 : 0)) return false;
        if (position < count && gTexts[window] != NameOf(staff[position])) return false;
    }
    return true;
}

int32_t At(int x, int y) { return static_cast<int32_t>(static_cast<uint32_t>(x) << 16 | (static_cast<uint32_t>(y) & 0xffff)); }
int32_t Boot(int row) { return At(286, 50 + kRowHeight * row + kRowHeight / 2); }
int32_t Name(int row) { return At(150, 50 + kRowHeight * row + kRowHeight / 2); }

int32_t Click(const Panel& panel, int32_t message, int32_t button, int32_t where) {
    return AllStaffPanelLCHandler(panel.list, message, button, where);
}

void Switch(bool on) {
    tpw::mods::Hooks hooks;
    if (on) tpw::mods::SwitchOn_quick_fire_staff(hooks);
    tpw::mods::Apply(hooks);
}

void DrainStrings(const Panel& panel) { panel.list->RemoveAllItems(); }

void TestOff() {
    Switch(false);
    Panel panel = MakePanel();
    for (int worker = 1; worker <= 3; ++worker) Add(panel.list, worker);
    bool boots = false;
    for (int row = 0; row < kRows; ++row) boots |= panel.list->mItemWindows[row]->GetWindow(kBootId) != nullptr;
    Check(!boots, "off: no row has a boot");
    Check(panel.list->mItemWindows[0]->mClientRect.mRight == 300, "off: the name has its whole column");
    const int32_t answer = Click(panel, 0x11006, 0, Boot(1));
    Click(panel, 0x11007, 0, Boot(1));
    Check(answer == 77 && gDefaults == std::vector<std::vector<int32_t>>({{0x11006, 0, Boot(1)}, {0x11007, 0, Boot(1)}}),
          "off: clicks where the boot would be go to the list as in the original");
    Check(gSacked.empty() && Listed(panel.list) == std::vector<int>({1, 2, 3}), "off: nobody is fired");
    DrainStrings(panel);
}

void TestLayout() {
    Switch(true);
    Panel panel = MakePanel();
    bool good = true;
    for (int row = 0; row < kRows; ++row) {
        InterfaceWindow* window = panel.list->mItemWindows[row];
        InterfaceWindow* boot = window->GetWindow(kBootId);
        good = good && boot != nullptr && boot->mNext == nullptr && boot->mRect.mLeft >= window->mRect.mLeft &&
               boot->mRect.mRight <= window->mRect.mRight && boot->mRect.mTop >= window->mRect.mTop &&
               boot->mRect.mBottom <= window->mRect.mBottom && boot->mZ > window->mZ &&
               boot->mRect.mRight - boot->mRect.mLeft == boot->mRect.mBottom - boot->mRect.mTop &&
               window->mClientRect.mRight <= boot->mRect.mLeft && boot->mDrawObject != nullptr;
    }
    Check(good, "on: every row has a square boot inside it, after its columns, and the name ends before it");
    Add(panel.list, 5);
    InterfaceWindow* column = panel.list->mItemWindows[0]->GetChild(0);
    Check(gTexts[column] == u"working" && gValues[column->GetNext()] == 5, "on: the other columns show what they did");
    DrainStrings(panel);

    gArtworkMissing = true;
    panel = MakePanel();
    Add(panel.list, 1);
    Check(panel.list->mItemWindows[0]->GetWindow(kBootId) == nullptr && Click(panel, 0x11006, 0, Boot(0)) == 77 && gSacked.empty(),
          "on: with no picture for it there is no boot, and a click is the original's");
    gArtworkMissing = false;
    DrainStrings(panel);
}

void TestClicks() {
    Switch(true);
    Panel panel = MakePanel();
    for (int worker : {4, 2, 5, 1, 3}) Add(panel.list, worker);
    Check(Listed(panel.list) == std::vector<int>({1, 2, 3, 4, 5}), "on: the list is sorted by name");
    Check(Click(panel, 0x11006, 0, Boot(2)) == 0 && gSacked == std::vector<int>({3}) && gDefaults.empty(),
          "on: a click on the third boot fires the third worker and nothing else hears it");
    Check(Listed(panel.list) == std::vector<int>({1, 2, 4, 5}) && Consistent(panel), "on: that worker's row goes, the rest stay in order");
    Check(gSackedWithCount == std::vector<int>({4}), "on: the row goes before the worker does");
    Check(Click(panel, 0x11007, 0, Boot(2)) == 0 && gSacked.size() == 1 && gDefaults.empty(),
          "on: the second press of a double click fires nobody and opens nothing");
    Click(panel, 0x11006, 1, Boot(0));
    Click(panel, 0x11006, 2, Boot(0));
    Check(gSacked.size() == 1 && gDefaults.empty(), "on: the right and middle buttons do nothing on a boot");
    Check(Click(panel, 0x11006, 0, Name(1)) == 77 && Click(panel, 0x11007, 0, Name(1)) == 77 && Click(panel, 0x11006, 1, Name(1)) == 77 &&
              gDefaults.size() == 3 && gSacked.size() == 1,
          "on: clicks on the rest of a row are the original's");
    gDefaults.clear();
    Check(Click(panel, 0x11006, 0, Boot(6)) == 77 && gSacked.size() == 1, "on: a click where a row is empty is the original's");
    Check(Click(panel, 0x1000d, 0, Boot(0)) == 77 && Click(panel, 0x12, 0, Boot(0)) == 77 && gSacked.size() == 1,
          "on: other messages are the original's");
    DrainStrings(panel);
}

// The selection stays on its worker when one above it is fired.
void TestSelection() {
    Switch(true);
    Panel panel = MakePanel();
    for (int worker = 1; worker <= 12; ++worker) Add(panel.list, worker);
    panel.list->ChangeCurEntry(5);
    Click(panel, 0x11006, 0, Boot(2));
    Check(panel.list->mCurrentEntry == 4 && Listed(panel.list)[4] == 6 && Consistent(panel), "on: the selected worker stays selected when one above is fired");
    Click(panel, 0x11006, 0, Boot(6));
    Check(panel.list->mCurrentEntry == 4 && Listed(panel.list)[4] == 6 && Consistent(panel), "on: and when one below is");
    DrainStrings(panel);
}

// Tab after tab, each emptied by its boots and filled again.
void TestEmptying() {
    Switch(true);
    Panel panel = MakePanel();
    bool good = true;
    for (int job = 0; job < 5 && good; ++job) {
        for (int i = 0; i < 3; ++i) Add(panel.list, 10 * job + 3 - i);
        good = good && Consistent(panel);
        for (int i = 0; i < 3 && good; ++i) {
            Click(panel, 0x11006, 0, Boot(0));
            good = good && gSacked.back() == 10 * job + 1 + i && Consistent(panel);
        }
        good = good && panel.list->mItemCount == 0 && panel.list->mFirstEntry == -1 && panel.list->mCurrentEntry == -1;
    }
    Check(good && gSacked.size() == 15, "on: a job's last worker can be fired and the list used again");
    if (good) {
        Click(panel, 0x11006, 0, Boot(0));
        Check(gSacked.size() == 15, "on: an empty list fires nobody");
    }
}

// A long list, scrolled, fired from every row until it is empty.
void TestScrolled() {
    Switch(true);
    Panel panel = MakePanel();
    for (int worker = 1; worker <= 200; ++worker) Add(panel.list, worker);
    panel.list->mTopEntry = 192;
    panel.bar->SetValue(192);
    panel.list->ChangeCurEntry(7);
    panel.list->UpdateDisplay();
    Check(Consistent(panel) && panel.list->mCurrentEntry == 199, "on: a list of 200 stands at its end");
    std::vector<int> left = Listed(panel.list);
    bool good = true;
    unsigned seed = 1;
    int steps = 0;
    while (!left.empty() && good) {
        seed = seed * 1103515245u + 12345u;
        const int shown = static_cast<int>(left.size()) - panel.list->mTopEntry;
        const int row = static_cast<int>((seed >> 16) % static_cast<unsigned>(shown < kRows ? shown : kRows));
        const int position = panel.list->mTopEntry + row;
        const int expected = left[position];
        int kept = panel.list->mCurrentEntry >= 0 ? left[panel.list->mCurrentEntry] : -1;
        Click(panel, 0x11006, 0, Boot(row));
        left.erase(left.begin() + position);
        ++steps;
        good = static_cast<int>(gSacked.size()) == steps && gSacked.back() == expected && Listed(panel.list) == left && Consistent(panel);
        // A selected worker who was not fired and is still in sight stays selected.
        if (good && kept != expected && panel.list->mCurrentEntry >= 0 && kept >= 0) good = left[panel.list->mCurrentEntry] == kept;
    }
    Check(good && steps == 200, "on: 200 fired from a scrolled list, the right one each time (" + std::to_string(steps) + ")");
    if (good) {
        for (int worker = 300; worker > 290; --worker) Add(panel.list, worker);
        Check(Consistent(panel) && Listed(panel.list).front() == 291, "on: and the list fills again in order");
        DrainStrings(panel);
    }
}

// The pointer moves to a place on the list and a frame passes, as UI_DevicePointerMove and the frame's walk do it.
void Frame(const Panel& panel) { AllStaffPanelLCHandler(panel.list, 0x1e, 0, 0); }
int32_t PointAt(const Panel& panel, int32_t where) {
    gUIPointerX = static_cast<int16_t>(where >> 16);
    gUIPointerY = static_cast<int16_t>(where);
    if (gUIHelpText->mWindow != panel.list) {
        AllStaffPanelLCHandler(panel.list, 0x10001, where, 0);
        gUIHelpText->OnMouseMovedIn(panel.list);   // the default handler's part of 0x10001
    } else {
        AllStaffPanelLCHandler(panel.list, 0x10003, where, 0);
    }
    Frame(panel);
    return gHint;
}

constexpr int32_t kListHint = 0x123;   // the list's own help text number, whatever it is
constexpr int32_t kFireHint = 0x59;    // the staff status panel's fire button's

void TestHint() {
    Switch(false);
    Panel panel = MakePanel();
    panel.list->mHelpText = kListHint;
    Add(panel.list, 1);
    gUIHelpText->OnMouseMovedOut();
    gHintAsked = 0;
    Check(PointAt(panel, Name(0)) == kListHint && PointAt(panel, Boot(0)) == kListHint && gHintAsked == 1,
          "off: the hint is the list's everywhere, asked for once");
    DrainStrings(panel);

    Switch(true);
    panel = MakePanel();
    panel.list->mHelpText = kListHint;
    for (int worker = 1; worker <= 3; ++worker) Add(panel.list, worker);
    gUIHelpText->OnMouseMovedOut();
    Check(PointAt(panel, Boot(1)) == kFireHint, "on: the pointer comes onto the list on a boot: the fire button's hint");
    Check(PointAt(panel, Name(1)) == kListHint, "on: from the boot to the name: the list's hint");
    Check(PointAt(panel, Boot(2)) == kFireHint, "on: from the name to a boot: the fire button's hint");
    gHintAsked = 0;
    for (int i = 0; i < 5; ++i) Frame(panel);
    PointAt(panel, Boot(1));
    Check(gHint == kFireHint && gHintAsked == 0, "on: a pointer that rests, or goes to the next boot, does not ask again");
    PointAt(panel, Boot(2));
    Click(panel, 0x11006, 0, Boot(2));
    Frame(panel);
    Check(gSacked == std::vector<int>({3}) && gHint == kListHint, "on: the last row's worker is fired and its boot goes: the list's hint");
    PointAt(panel, Boot(0));
    Click(panel, 0x11006, 0, Boot(0));
    Frame(panel);
    Check(gHint == kFireHint, "on: another worker's boot comes under the pointer: still the fire button's hint");
    PointAt(panel, Boot(5));
    Check(gHint == kListHint, "on: where a row is empty: the list's hint");
    gUIHelpText->OnMouseMovedOut();
    gHintAsked = 0;
    gUIPointerY = static_cast<int16_t>(Boot(0));
    Frame(panel);
    Check(gHintAsked == 0, "on: with the pointer in another window the list asks for nothing");
    DrainStrings(panel);
}

}  // namespace

int main() {
    TestOff();
    TestLayout();
    TestClicks();
    TestSelection();
    TestEmptying();
    TestScrolled();
    TestHint();
    Switch(false);
    Check(!gOtherArtwork, "on: the boot is the staff status panel's fire button");
    Check(!gModQuickFireStaff, "off again: the flag is clear");
    std::printf(gFailures == 0 ? "all passed\n" : "%d failed\n", gFailures);
    return gFailures == 0 ? 0 : 1;
}
