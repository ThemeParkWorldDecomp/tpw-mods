// The tests of the Cheat menu: the port's game window and panel messages (Engine_GameWinMsg and UIMain_DefaultPanelMsg,
// src/game/ui/ui_main.cpp) and the menu (src/game/ui/CheatMenu.cpp), with the mod off and on. The windows, the park, the
// mouse, the key tables and the cheats themselves are fakes here.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <set>
#include <string>
#include <vector>

#include "AdvisorQueue.h"
#include "Cheat.h"
#include "CheatMenu.h"
#include "FS_Online.h"
#include "InterfaceWindow.h"
#include "LLCellSystem.h"
#include "MainWindowCallback.h"
#include "MapCell.h"
#include "Mouse.h"
#include "TPCamera.h"
#include "TPEngine.h"
#include "TPSettings.h"
#include "TbGraphicFile.h"
#include "TbITable.h"
#include "Text.h"
#include "ThingReceivers.h"
#include "UI_Base.h"
#include "World.h"
#include "analyser.h"
#include "intrface.h"
#include "keyboard.h"
#include "mods.h"
#include "platform/arena.h"
#include "ui_DrawObject.h"
#include "ui_controls.h"
#include "ui_main.h"
#include "ui_tooltip.h"

namespace tpw::mods {
void SwitchOn_cheat_menu(Hooks& hooks);   // cheat_menu.cpp; the launcher's catalog declares it too
}

namespace {

int gFailures = 0;

void Check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++gFailures;
}

constexpr int32_t kMenu = 0x70200, kSwitch = kMenu + 2, kNote = kMenu + 3, kClose = kMenu + 4;
constexpr int32_t kTab = kMenu + 10, kCheat = kMenu + 30, kPrompt = kMenu + 80, kPromptText = kMenu + 81;
constexpr int32_t kDown = 0x1000a, kUp = 0x1000b, kPress = 0x10005, kRelease = 0x10004, kFrame = 0x1e;
constexpr int32_t kF10 = 121, kEscape = 27;
enum Tab { kMoney, kPeople, kPark, kWeather, kTickets, kEvents };

// What reached the game's own code: the key tables, the mouse and the cheats.
std::vector<std::string> gEvents;
void Event(const std::string& what) { gEvents.push_back(what); }
std::string Events() {
    std::string all;
    for (const std::string& event : gEvents) all += (all.empty() ? "" : " ") + event;
    gEvents.clear();
    return all;
}

std::map<const InterfaceWindow*, std::string> gTexts;
std::map<const InterfaceWindow*, int32_t> gColours;   // the colour a window's text is drawn in, 0xrrggbb
struct Post { InterfaceWindow* window; int32_t message, a, b; };
std::vector<Post> gPosts;
int gLive;               // how many windows there are, the game's own not counted

int32_t gMainMenuUp;
bool gCheating;
int32_t gAnswer = 1;     // what the cheats answer
int32_t gCheatArgument;  // the last argument a cheat was given
int32_t gVisitors, gGateStatus;
int32_t gHistory;
int32_t gCellUnderPointer;
std::string gHint;       // the game's line at the bottom of the screen
const char* const* gJobs;   // the game's names of the staff: one, then many, of each job
int32_t gLetter = 65, gLine = 18;   // the font: a letter's width in tenths of a pixel, a line's height in pixels
CThing* gThingUnderPointer;
std::set<int32_t> gPaths, gEntrances;   // cells by index
RideInfo* gRideInfo;
CThingArrayEntry gFree[2048];
alignas(16) uint8_t gAnalyserBytes[sizeof(CParkAnalyser)];
alignas(16) uint8_t gThingBytes[0x400];
alignas(16) uint8_t gFont[1024];
alignas(16) uint8_t gArtwork[1024];

std::string Narrow(const char16_t* text) {
    std::string all;
    for (; text != nullptr && *text != 0; ++text) all += static_cast<char>(*text);
    return all;
}

int32_t Tell(InterfaceWindow* window, int32_t message, int32_t a, int32_t b) {
    return window->mCallback == nullptr ? window->CallDefaultWindowHandler(message, a, b) : window->mCallback(window, message, a, b);
}

// The window's end as ~InterfaceWindow makes it: it hears of it first, then its children.
void Remove(InterfaceWindow* window) {
    window->mDestroying = 1;
    Tell(window, 0x14, 0, 0);
    for (InterfaceWindow* child = window->mChild; child != nullptr; child = child->mNext) {
        if (child->mDestroying == 0) Remove(child);
    }
    InterfaceWindow** link = &window->mParent->mChild;
    while (*link != window) link = &(*link)->mNext;
    *link = window->mNext;
    --gLive;
}

}  // namespace

namespace tpw {
uint8_t* gArenaBase = gThingBytes;
void* ArenaAlloc(std::size_t size) { return std::calloc(1, size); }
bool InArena(const void*) { return true; }
void ArenaFree(void* block) { std::free(block); }
}  // namespace tpw

// ---- the park
CWorld* gWorld;
CWorld* gGameWorld;
CThingArrayEntry gThingArray[kThingArraySize];
CThingArrayEntry* gFreeThingHead;
CIntrface gIntrface;
CGameType::CGameType() { mType = kGameTypeNormal; }
CParkAnalyser* CWorld::GetParkAnalyser() { return reinterpret_cast<CParkAnalyser*>(gAnalyserBytes); }
int32_t CWorld::ParkGates_GetStatus() const { return gGateStatus; }
void CWorld::SetParkOpenOrClosed(int32_t open, int32_t) {
    Event("gates " + std::to_string(open));
    gGateStatus = open;
}
CAdvisor* CWorld::GetAdvisor() { return nullptr; }
int32_t CAdvisor::PlayLastTutorialMessage() { return 0; }
int32_t CParkAnalyser::GetVisitorsInPark(uint32_t) const { return gVisitors; }
template <>
void CHistory<int, 5>::SetAtEnd(int value) { gHistory = value; }
int32_t CMap::IsXYValid(int32_t x, int32_t y) { return x >= 0 && x < 128 && y >= 0 && y < 128 ? 1 : 0; }
int32_t CMapCell::IsPath() const { return static_cast<int32_t>(gPaths.count(static_cast<int32_t>(this - gGameWorld->mMapCells))); }
int32_t CMapCell::IsEntrance() const {
    return static_cast<int32_t>(gEntrances.count(static_cast<int32_t>(this - gGameWorld->mMapCells)));
}
RideInfo* CObject::GetDBInfo() const { return gRideInfo; }

// ---- the cheats and the key tables
CCheat::CCheat() { mCheating = 0; }
void CCheat::SetCheatStatus(bool cheating) { gCheating = cheating; }
uint8_t CCheat::IsCheating() { return gCheating ? 1 : 0; }
namespace {
template <int32_t kId>
int32_t RunCheat(int32_t argument) {
    gCheatArgument = argument;
    Event("cheat " + std::to_string(kId));
    return gAnswer;
}
template <int32_t kId>
struct FillCheats {
    static void Do() {
        gKeyEntriesCheat[kId].mId = kId;
        gKeyEntriesCheat[kId].mUpAction = reinterpret_cast<void*>(RunCheat<kId>);
        FillCheats<kId + 1>::Do();
    }
};
template <>
struct FillCheats<42> {
    static void Do() {}
};
CKeyTable gTables[5];
}  // namespace
CKeyTableEntry gKeyEntriesCheat[42];
CKeyTable* gKeyTableDebug = &gTables[0];
CKeyTable* gKeyTableCamera = &gTables[1];
CKeyTable* gKeyTableGame = &gTables[2];
CKeyTable* gKeyTableShortcuts = &gTables[3];
CKeyTable* gKeyTableCheat = &gTables[4];
int32_t CKeyTable::KeyDown(int16_t key, int16_t) {
    if (this == gKeyTableShortcuts) Event("down " + std::to_string(key));
    return 0;
}
int32_t CKeyTable::KeyUp(int16_t key, int16_t) {
    if (this == gKeyTableShortcuts) Event("up " + std::to_string(key));
    return 0;
}
int32_t CKeyTable::Search(int16_t, int16_t) { return 0; }
int16_t CheckShifts() { return 0; }

// ---- the mouse and the rest of the game window's callees
CMouse* gMouse;
CMouseMode* gMouseMode;
int32_t gMouseWord1E0, gMouseWord1E4;
CPlayerSettings gPlayerSettings;
void CPlayerSettings::Init() {}
CPlayerSettings::~CPlayerSettings() {}
uint32_t gFirstPersonFlags;
void CMouse::AssignMouseMode(CMouseMode*) {}
void CMouse::ImmediateMouseHandler(int32_t, int32_t) {}
void CMouse::ProcessIngameMouse(int32_t key, int32_t down, int32_t, int32_t, void*) {
    Event((down != 0 ? "press " : "release ") + std::to_string(key));
}
CMMDefault::CMMDefault() {}
CMMDefault::~CMMDefault() {}
void CMMDefault::OnLeftClick(int32_t, int32_t) {}
void CMMDefault::OnRightClick(int32_t, int32_t) {}
int32_t CMMDefault::GetMode() { return 1; }
void CMMDefault::OnAssign() {}
void ContextMouse(int32_t) {
    if (gGameWinWordC38 != 2 || gGameWinWordC34 != 0) {   // as the game does it: only a new hint is written
        gGameWinWordC38 = 2;
        gGameWinWordC34 = 0;
        gHint = "Left-click to build path";
    }
    gIntrface.mF24 = static_cast<uint16_t>(gCellUnderPointer);
    gIntrface.mThingUnderPointer = gThingUnderPointer;
}
int32_t ContextMouseClick() { return 1; }
void UnhighlightRide() {}
void LLCC_SystemSetMode(int32_t, bool) {}
void EndCoasterEditMode() {}
void Will_HandleCameraMessages(int32_t, int32_t, int32_t) {}
void StopRidingRideIn1stPerson() {}
void ToggleFirstPersonWalkAround() {}
void UI_DoPostcard() {}
uint32_t IveGotTicks() { return 0; }

// ---- the windows: a tree with places, texts and messages
InterfaceWindow* gGameWindow;
InterfaceWindow* gFirstPersonWindow;
InterfaceWindow* gBankruptWindow;
InterfaceWindow* gUIPanelWindow;
int16_t gUIPointerX, gUIPointerY;
int16_t gUIRealScreenWidth = 1024, gUIRealScreenHeight = 768;
int32_t MainMenuUp() { return gMainMenuUp; }
void UIMain_DecideKbCapture() {}
void UIMain_SetPanel(InterfaceWindow* window) { gUIPanelWindow = window; }
InterfaceWindow::InterfaceWindow(InterfaceWindow* parent, int32_t attributes, int32_t id, int16_t left, int16_t top, int16_t right,
                                 int16_t bottom) {
    std::memset(static_cast<void*>(&mDestroying), 0, 1);
    mParent = parent;
    mChild = nullptr;
    mNext = nullptr;
    mCallback = nullptr;
    mAttributes = static_cast<uint32_t>(attributes);
    mId = id;
    mZ = 1;
    mRect.mLeft = left;
    mRect.mTop = top;
    mRect.mRight = right;
    mRect.mBottom = bottom;
    if (parent == nullptr) return;
    mZ = static_cast<int16_t>(parent->mZ + 2);
    InterfaceWindow** link = &parent->mChild;
    while (*link != nullptr) link = &(*link)->mNext;
    *link = this;
    ++gLive;
}
InterfaceWindow::~InterfaceWindow() {}
void InterfaceWindow::DrawFunction() {}
void InterfaceWindow::CalcClientArea() {}
int32_t InterfaceWindow::WhatAmI() { return 1; }
void InterfaceWindow::ClientDraw() {}
int16_t InterfaceWindow::Enable(int16_t on) {
    const uint32_t before = mAttributes;
    mAttributes = on != 0 ? mAttributes & ~2u : mAttributes | 2;   // the game's bit says disabled
    return before != mAttributes ? 1 : 0;
}
int32_t InterfaceWindow::operator-(InterfaceWindow&) { return 0; }
int32_t InterfaceWindow::SetValue(int32_t) { return 1; }
int32_t InterfaceWindow::GetValue() { return 0; }
int32_t InterfaceWindow::SetText(char16_t*) { return 1; }
char16_t* InterfaceWindow::GetText() { return nullptr; }
int32_t InterfaceWindow::GetHelpText() { return 0; }
uint32_t InterfaceWindow::GetAttr() { return mAttributes; }
int32_t InterfaceWindow::Show(int16_t on) {
    mAttributes = on != 0 ? mAttributes | 1 : mAttributes & ~1u;
    return 1;
}
int32_t InterfaceWindow::CaptureDevice() { return 1; }
int32_t InterfaceWindow::UnCaptureDevice() { return 1; }
void InterfaceWindow::setCursor(int16_t) {}
InterfaceWindow* InterfaceWindow::CreateObject(int32_t, int32_t attributes, int32_t id, int16_t left, int16_t top, int16_t right,
                                               int16_t bottom) {
    return new InterfaceWindow(this, attributes, id, left, top, right, bottom);
}
InterfaceWindow* InterfaceWindow::GetWindow(int32_t id) {
    for (InterfaceWindow* child = mChild; child != nullptr; child = child->mNext) {
        if (child->mId == id) return child;
    }
    return nullptr;
}
void InterfaceWindow::setZ(int16_t z) { mZ = z; }
void InterfaceWindow::SetCallbackFunction(InterfaceWindowCallback callback) { mCallback = callback; }
void InterfaceWindow::SetDrawObject(InterfaceDrawObject*) {}
void InterfaceWindow::SetClientDrawObject(InterfaceDrawObject*) {}
void InterfaceWindow::SetFont(InterfaceFont*) {}
void InterfaceWindow::SetFontJust(int32_t, int32_t) {}
void InterfaceWindow::SetFontWrap(int32_t, int32_t) {}
void InterfaceWindow::SetFontColour(int32_t red, int32_t green, int32_t blue, int32_t) { gColours[this] = red << 16 | green << 8 | blue; }
void InterfaceWindow::SetClientDrawText(char16_t* text) { gTexts[this] = Narrow(text); }
int32_t InterfaceWindow::CallDefaultWindowHandler(int32_t message, int32_t a, int32_t b) {
    if (message == 4) Remove(this);
    else if (message == 5) UI_PostMessage(this, 4, a, b);
    return 0;
}
void MAKECOLUMNBUTTON(InterfaceWindow* window, char16_t* text, int32_t, int32_t red, int32_t green, int32_t blue, int32_t) {
    window->SetFontColour(red, green, blue, 255);
    window->SetClientDrawText(text);
}
void InterfaceButton::SetTextDownColour(UI_RGBA) {}
int32_t InterfaceButton::SetState(int8_t, int8_t) { return 1; }
InterfaceDrawObject* DrawObjectLibrary::FindDrawObject(char*) { return reinterpret_cast<InterfaceDrawObject*>(gArtwork); }
InterfaceFont* GetFontTableEntry(uint32_t) { return reinterpret_cast<InterfaceFont*>(gFont); }
int32_t UI_SendMessage(InterfaceWindow* window, int32_t message, int32_t a, int32_t b) {
    if (window == nullptr || window->mDestroying != 0) return -1;
    return Tell(window, message, a, b);
}
int32_t UI_PostMessage(InterfaceWindow* window, int32_t message, int32_t a, int32_t b) {
    if (window != nullptr && window->mDestroying == 0) gPosts.push_back({window, message, a, b});
    return 1;
}

void SetHelpTextString(char16_t* text) { gHint = Narrow(text); }

namespace {
struct Size { int32_t across, down; };
int32_t Across(const std::string& text) { return static_cast<int32_t>(text.size()) * gLetter / 10; }
// The lines of a text: they end at its line breaks, and at the spaces where that keeps them within `width` pixels.
std::vector<std::string> Lines(const std::string& text, int32_t width) {
    std::vector<std::string> lines(1);
    bool empty = true;   // the last line, so far
    std::size_t at = 0;
    while (at <= text.size()) {
        const std::size_t end = std::min(text.find_first_of(" \n", at), text.size());
        const std::string word = text.substr(at, end - at);
        if (!empty && Across(lines.back() + " " + word) > width) {
            lines.emplace_back();
            empty = true;
        }
        lines.back() += (empty ? "" : " ") + word;
        empty = false;
        if (end < text.size() && text[end] == '\n') {
            lines.emplace_back();
            empty = true;
        }
        at = end + 1;
    }
    return lines;
}
// Its size in pixels.
Size Lay(const std::string& text, int32_t width) {
    const std::vector<std::string> lines = Lines(text, width);
    int32_t longest = 0;
    for (const std::string& line : lines) longest = std::max(longest, Across(line));
    return {longest, static_cast<int32_t>(lines.size()) * gLine};
}
}  // namespace
void UI_MeasureText(const char16_t* text, const TbRect& rect, int8_t font, int8_t, int8_t, int32_t wrap, TbRect* extent) {
    if (font != 4) Check(false, "on: the prompt is measured in its own font");
    const Size size = Lay(Narrow(text), wrap != 0 ? rect.right - rect.left : 0x4000);
    *extent = {rect.left, rect.top, rect.left + size.across, rect.top + size.down};
}
const unsigned char* TbITable::GetConstString(uint32_t id) const {
    return gJobs == nullptr || id >= 10 ? nullptr : reinterpret_cast<const unsigned char*>(gJobs[id]);
}
char16_t* UIMain_ConvertMulti(const unsigned char* text) {
    static char16_t buffer[0x200];
    if (text == nullptr) return nullptr;
    std::size_t length = 0;
    for (; text[length] != 0; ++length) buffer[length] = text[length];
    buffer[length] = 0;
    return buffer;
}

#define TPW_TEXT_(x) #x
#define TPW_TEXT(x) TPW_TEXT_(x)
#define TPW_NAMED(name) __asm__(TPW_TEXT(__USER_LABEL_PREFIX__) name)
extern "C" {
void FakeTextSpriteCtor(void* self, void* data) TPW_NAMED("_ZN25InterfaceTextObjectSpriteC1EPv");
void FakeTextSpriteCtor(void*, void*) {}
alignas(16) extern uint8_t gTextStore[] TPW_NAMED("gText");
alignas(16) uint8_t gTextStore[sizeof(CText)];   // the game's texts: the tables are the fakes above
}

namespace {

void Switch(bool on) {
    tpw::mods::Hooks hooks;
    if (on) tpw::mods::SwitchOn_cheat_menu(hooks);
    gModCheatMenu = hooks.cheatMenu;
}

// ---- the player

InterfaceWindow* Child(int32_t id) { return gGameWindow->GetWindow(id); }
InterfaceWindow* Menu() { return Child(kMenu); }
bool Shown(const InterfaceWindow* window) { return window != nullptr && window->mDestroying == 0 && (window->mAttributes & 1) != 0; }
std::string Text(int32_t id) {
    InterfaceWindow* const window = Menu() == nullptr ? nullptr : Menu()->GetWindow(id);
    return Shown(window) ? gTexts[window] : "";
}

int32_t Colour(int32_t id) { return gColours[Menu()->GetWindow(id)]; }
int32_t Brightness(int32_t colour) { return (colour >> 16 & 255) + (colour >> 8 & 255) + (colour & 255); }

void Deliver() {   // the posted messages, as the game's loop hands them out
    while (!gPosts.empty()) {
        const Post post = gPosts.front();
        gPosts.erase(gPosts.begin());
        UI_SendMessage(post.window, post.message, post.a, post.b);
    }
}

// The window with the keyboard hears a key, as UIMain_DecideKbCapture gives it: the panel, or the park.
void Key(int32_t message, int32_t key, int32_t modifiers = 0) {
    InterfaceWindow* const window = gUIPanelWindow != nullptr ? gUIPanelWindow : gGameWindow;
    UI_SendMessage(window, message, key, modifiers << 16);
    Deliver();
}
void Type(int32_t key) {
    Key(kDown, key);
    Key(kUp, key);
}

void Frame() {   // the park's window hears of it before the windows on it
    UI_SendMessage(gGameWindow, kFrame, 0, 0);
    for (InterfaceWindow* child = gGameWindow->mChild; child != nullptr;) {
        InterfaceWindow* const next = child->mNext;
        UI_SendMessage(child, kFrame, 0, 0);
        child = next;
    }
    Deliver();
}

// A press and a release of a mouse button over the park.
void Park(int32_t button) {
    UI_SendMessage(gGameWindow, kPress, button, (100 << 16) | 100);
    UI_SendMessage(gGameWindow, kRelease, button, (100 << 16) | 100);
    Deliver();
}

// A click on a button of the menu, as InterfaceButton hands it on: only when it is shown and enabled.
void Click(int32_t id) {
    InterfaceWindow* const window = Menu() == nullptr ? nullptr : Menu()->GetWindow(id);
    if (!Shown(window) || (window->mAttributes & 2) != 0) return;
    UI_PostMessage(window->mParent, 0x100, id, 0);
    Deliver();
}
// The button with this text on this tab.
void ClickCheat(int32_t tab, const std::string& name) {
    Click(kTab + tab);
    for (int32_t row = 0; row < 10; ++row) {
        if (Text(kCheat + row) == name) {
            Click(kCheat + row);
            return;
        }
    }
    Check(false, "there is a button \"" + name + "\"");
}

bool Waiting() { return Shown(Child(kPrompt)); }
std::string PromptText() { return Waiting() ? gTexts[Child(kPrompt)->GetWindow(kPromptText)] : ""; }

void PointAtNothing() {
    gCellUnderPointer = 0;
    gThingUnderPointer = nullptr;
}
void PointAtPath() {
    PointAtNothing();
    gCellUnderPointer = 5 * 128 + 7 + 1;
}
void PointAtThing(uint8_t kind, int32_t type) {
    PointAtNothing();
    gThingUnderPointer = reinterpret_cast<CThing*>(gThingBytes);
    gThingUnderPointer->mKind = kind;
    gRideInfo->mUIType = type;
}

void FreeThings(int32_t count) {
    gFreeThingHead = count == 0 ? nullptr : gFree;
    for (int32_t i = 0; i < count; ++i) gFree[i].mNextFree = i + 1 < count ? &gFree[i + 1] : nullptr;
}

// A park with nothing open, nothing waiting and the cheats off.
void Fresh() {
    gMainMenuUp = 0;
    gBankruptWindow = nullptr;
    gWorld->mF1DA738 = 1;
    TheGameType().mType = kGameTypeNormal;
    gFirstPersonWindow->Show(0);
    if (gUIPanelWindow != nullptr) UIMain_CheckPanel();
    Deliver();
    Type(kEscape);
    PointAtNothing();
    FreeThings(2000);
    gVisitors = 0;
    gGateStatus = 1;
    gGameWorld->mArrival.mPeopleOnBus = 0;
    gGameWorld->mArrival.mOffloading = 0;
    gCheating = false;
    gAnswer = 1;
    gEvents.clear();
}
void FreshCheating() {
    Fresh();
    gCheating = true;
    Type(kF10);
}

// ---- the tests

void TestOff() {
    Switch(false);
    Fresh();
    Type(kF10);
    Check(Events() == "down 121 up 121" && gLive == 0, "off: F10 goes to the game's keys and opens nothing");
    Park(0);
    Park(1);
    Check(Events() == "press 240 release 240 press 241 release 241", "off: the clicks in the park are the game's");
    InterfaceWindow* const panel = gGameWindow->CreateObject(1, 1, 77, 0, 0, 10, 10);
    panel->SetCallbackFunction(UIMain_DefaultPanelMsg);
    gUIPanelWindow = panel;
    Type(kF10);
    Check(Events() == "down 121 up 121" && gUIPanelWindow == panel && gLive == 1, "off: nor in a panel");
    Remove(panel);
}

void TestOpen() {
    Switch(true);
    Fresh();
    for (int i = 0; i < 5; ++i) Key(kDown, kF10);
    Check(Menu() == nullptr && Events().empty(), "on: holding F10 opens nothing yet, and no other key code hears it");
    Key(kUp, kF10);
    Check(Shown(Menu()) && gUIPanelWindow == Menu(), "on: letting it go opens the menu, as the open panel");
    Check(!gCheating && Events().empty(), "on: that alone switches no cheats on and runs none");
    Type(kF10);
    Check(Menu() == nullptr && gUIPanelWindow == nullptr && gLive == 0, "on: F10 closes it again");
    Type(kF10);
    Type(kEscape);
    Check(Menu() == nullptr && gUIPanelWindow == nullptr && gLive == 0, "on: Escape closes it");
    Type(kF10);
    Click(kClose);
    Check(Menu() == nullptr && gUIPanelWindow == nullptr && gLive == 0, "on: its Close button closes it");
    InterfaceWindow* const panel = gGameWindow->CreateObject(1, 1, 77, 0, 0, 10, 10);
    panel->SetCallbackFunction(UIMain_DefaultPanelMsg);
    gUIPanelWindow = panel;
    Type(kF10);
    Frame();
    Check(Child(77) == nullptr && Shown(Menu()) && gUIPanelWindow == Menu(), "on: F10 puts it in another panel's place");
    gEvents.clear();
    Type(65);
    Check(Events() == "down 65 up 65", "on: the other keys of the open menu are the game's");
    Key(kDown, kF10, 0x10);
    Key(kUp, kF10, 0x10);
    Check(Shown(Menu()) && Events() == "down 121 up 121", "on: F10 with another key held is not the menu's");
    Remove(Menu());
    Check(gUIPanelWindow == nullptr && gLive == 0, "on: the menu goes with the park");
    Type(kF10);
    Check(Shown(Menu()), "on: and opens in the next one");
}

void TestWhere() {
    Switch(true);
    const struct { const char* what; void (*make)(); } cases[] = {
        {"an online park", [] { TheGameType().mType = kGameTypeOnline; }},
        {"the main menu", [] { gMainMenuUp = 1; }},
        {"first person", [] { gFirstPersonWindow->Show(1); }},
        {"the bankruptcy scene", [] { gBankruptWindow = gFirstPersonWindow; }},
        {"a park being left", [] { gWorld->mF1DA738 = 4; }},
    };
    for (const auto& c : cases) {
        Fresh();
        c.make();
        Type(kF10);
        Check(gLive == 0 && Events() == "down 121 up 121", std::string("on: not in ") + c.what);
        FreshCheating();
        ClickCheat(kPeople, "Spawn one visitor");
        const bool waited = Waiting();
        c.make();
        Frame();
        PointAtPath();
        Park(0);
        Check(waited && gLive == 0 && Events() == "press 240 release 240", std::string("on: a waiting cheat ends in ") + c.what);
        FreshCheating();
        Click(kTab + kMoney);
        c.make();
        Click(kCheat);
        Check(Events().empty(), std::string("on: an open menu runs nothing in ") + c.what);
    }
    Fresh();
    TheGameType().mType = kGameTypeEasy;
    Type(kF10);
    Check(Shown(Menu()), "on: the easy game has it");
}

void TestLayout() {
    Switch(true);
    FreshCheating();
    InterfaceWindow* const menu = Menu();
    auto apart = [](const InterfaceWindow* a, const InterfaceWindow* b) {
        return a->mRect.mRight <= b->mRect.mLeft || b->mRect.mRight <= a->mRect.mLeft || a->mRect.mBottom <= b->mRect.mTop ||
               b->mRect.mBottom <= a->mRect.mTop;
    };
    auto inside = [](const InterfaceWindow* a, const InterfaceWindow* b) {
        return a->mRect.mLeft >= b->mRect.mLeft && a->mRect.mRight <= b->mRect.mRight && a->mRect.mTop >= b->mRect.mTop &&
               a->mRect.mBottom <= b->mRect.mBottom && a->mRect.mLeft < a->mRect.mRight && a->mRect.mTop < a->mRect.mBottom;
    };
    bool good = inside(menu, gGameWindow), front = menu->mZ > gGameWindow->mZ;
    for (InterfaceWindow* a = menu->mChild; a != nullptr; a = a->mNext) {
        good &= inside(a, menu);
        front &= a->mZ > menu->mZ;
        for (InterfaceWindow* b = a->mNext; b != nullptr; b = b->mNext) good &= apart(a, b);
    }
    Check(good && front, "on: every button and text is inside the menu, in front of it, and none is over another");
    // The handset stands in the corner below: its aerial is at 0..480 and begins at 1130 of the screen's 1536.
    Check(menu->mRect.mBottom <= 1130, "on: the menu ends above the handset");

    // Each button of each tab runs its own cheat.
    const std::map<int32_t, std::set<int32_t>> expected = {
        {kMoney, {24, 25, 26, 27, 28}},
        {kPeople, {13, 14, 15, 18, 19, 20, 21, 22, 23, 1000}},
        {kPark, {8, 9, 10, 11, 12, 39}},
        {kWeather, {0, 1, 2, 3, 4, 5, 6, 7}},
        {kTickets, {29, 30, 31, 32, 33, 34, 35, 36, 37, 38}},
        {kEvents, {16, 17, 41}},
    };
    std::set<std::string> names;
    int count = 0;
    for (const auto& [tab, ids] : expected) {
        std::set<int32_t> ran;
        for (int32_t row = 0; row < 10; ++row) {
            FreshCheating();
            Click(kTab + tab);
            const std::string name = Text(kCheat + row);
            if (name.empty()) continue;
            names.insert(name);
            ++count;
            gCheatArgument = 99;
            Click(kCheat + row);
            if (Waiting()) {
                if (tab == kPark && name == "Break down a ride") PointAtThing(3, kUIObjRide);
                else PointAtPath();
                Park(0);
            }
            const std::string events = Events();
            if (gGameWorld->mArrival.mPeopleOnBus != 0) ran.insert(1000);
            else if (events.compare(0, 6, "cheat ") == 0 && events.find(' ', 6) == std::string::npos && gCheatArgument == 0)
                ran.insert(std::atoi(events.c_str() + 6));
        }
        Check(ran == ids, "on: tab " + std::to_string(tab) + " has its " + std::to_string(ids.size()) + " cheats, each run once by its button");
    }
    Check(count == 42 && names.size() == 42, "on: 42 buttons with 42 names");
}

void TestSwitch() {
    Switch(true);
    Fresh();
    Type(kF10);
    ClickCheat(kMoney, "Add $10,000");
    Check(Events().empty() && Text(kNote).find("Enable cheats above") == 0, "on: without cheat mode the money button does nothing, and the menu says why");
    const int32_t off = Colour(kCheat);
    ClickCheat(kTickets, "Local golden ticket 3");
    const int32_t ticket = Colour(kCheat);
    Check(Events() == "cheat 31" && !gCheating, "on: a golden ticket works without it, as its key does in the original");
    Click(kSwitch);
    Check(gCheating && Text(kSwitch).find("Cheats ON") == 0, "on: the button at the top switches cheat mode on");
    ClickCheat(kMoney, "Add $10,000");
    Check(Brightness(off) * 3 < Brightness(ticket) * 2 && Colour(kCheat) == ticket && Colour(kTab + kMoney) == ticket,
          "on: the buttons that do nothing without it are dim, and bright once it is on");
    Check(Events() == "cheat 28" && Text(kNote) == "Ran: Add $10,000", "on: and then the money comes");
    gAnswer = 0;
    ClickCheat(kMoney, "Apply for loan 2");
    Check(Events() == "cheat 25" && Text(kNote) == "No change: Apply for loan 2", "on: a loan the bank refuses is said to change nothing");
    Click(kSwitch);
    ClickCheat(kMoney, "Add $10,000");
    Check(!gCheating && Events().empty(), "on: the same button switches it off");
    Check(Colour(kCheat) == off, "on: and the buttons are dim again");
}

void TestEvents() {
    Switch(true);
    FreshCheating();
    ClickCheat(kEvents, "Start bankruptcy scene");
    Check(Events() == "cheat 17" && Menu() == nullptr && gUIPanelWindow == nullptr && gLive == 0, "on: a scene starts with the menu closed");
}

void TestPlaces() {
    Switch(true);
    FreshCheating();
    ClickCheat(kPeople, "Spawn guard");
    Check(Menu() == nullptr && gUIPanelWindow == nullptr && Waiting() &&
              PromptText().find("Spawn guard: click a path.") == 0,
          "on: a cheat that needs a place closes the menu and asks for it");
    Park(0);
    PointAtPath();
    --gCellUnderPointer;
    Park(0);
    PointAtThing(3, kUIObjRide);
    Park(0);
    Check(Waiting() && Events().empty(), "on: clicks that are not on a path change nothing, and it goes on waiting");
    UI_SendMessage(gGameWindow, kPress, 2, 0);
    UI_SendMessage(gGameWindow, kRelease, 2, 0);
    Check(Waiting() && Events() == "release 241", "on: the middle button is the game's");
    PointAtPath();
    Park(0);
    Check(!Waiting() && gLive == 0 && Events() == "cheat 18", "on: a click on a path makes the guard, and is not the game's too");
    Park(0);
    Check(Events() == "press 240 release 240", "on: the next click is the game's");

    FreshCheating();
    ClickCheat(kPark, "Break down a ride");
    PointAtPath();
    Park(0);
    PointAtThing(3, kUIObjRide + 1);
    Park(0);
    PointAtThing(4, kUIObjRide);
    Park(0);
    Check(Waiting() && Events().empty(), "on: a path, a shop and a worker are no ride");
    PointAtThing(3, kUIObjRide);
    Park(0);
    Check(!Waiting() && Events() == "cheat 39", "on: a ride is");

    FreshCheating();
    ClickCheat(kPeople, "Spawn one visitor");
    PointAtPath();
    Park(1);
    Check(!Waiting() && gLive == 0 && Events().empty(), "on: a right click gives it up");
    FreshCheating();
    ClickCheat(kPeople, "Spawn one visitor");
    Type(kEscape);
    Check(!Waiting() && gLive == 0 && Events().empty(), "on: Escape gives it up, and opens no main menu");
    Type(kEscape);
    Check(Events() == "down 27 up 27", "on: the next Escape is the game's");

    FreshCheating();
    ClickCheat(kPeople, "Spawn one visitor");
    Type(kF10);
    Check(!Waiting() && Shown(Menu()), "on: F10 goes back to the menu");
    Click(kTab + kPeople);
    ClickCheat(kPeople, "Spawn mechanic");
    InterfaceWindow* const panel = gGameWindow->CreateObject(1, 1, 77, 0, 0, 10, 10);
    panel->SetCallbackFunction(UIMain_DefaultPanelMsg);
    gUIPanelWindow = panel;
    Frame();
    Check(!Waiting() && gLive == 1, "on: another panel ends it");
    UIMain_CheckPanel();
    Deliver();

    FreshCheating();
    ClickCheat(kPeople, "Spawn mechanic");
    if (Waiting()) Remove(Child(kPrompt));
    PointAtPath();
    Park(0);
    Check(gLive == 0 && Events() == "press 240 release 240", "on: it does not outlive its park");

    // The release never comes (the pointer left the window): the next press has its own.
    FreshCheating();
    ClickCheat(kPeople, "Spawn mechanic");
    PointAtPath();
    UI_SendMessage(gGameWindow, kPress, 0, 0);
    Events();
    Park(0);
    Check(Events() == "press 240 release 240", "on: a lost release costs no later click");
}

// The prompt at each resolution, with the letters (on average, in tenths of a pixel), the lines and the end of the money
// counter (of nine digits) as the game's fonts make them there. The width of a wide screen is that of its 4:3 part. With the
// wider letters one of the sentences is too long for a line.
void TestPrompt() {
    Switch(true);
    const struct { const char* what; int16_t width, height; int32_t letter, line; int16_t money; } screens[] = {
        {"512x384", 512, 384, 42, 9, 906},       {"640x480", 640, 480, 42, 10, 949},      {"800x600", 800, 600, 62, 15, 995},
        {"1024x768", 1024, 768, 71, 18, 834},    {"2048x1536", 2048, 1536, 141, 36, 834}, {"3840x2160", 2880, 2160, 200, 51, 834},
        {"800x600 with wider letters", 800, 600, 65, 15, 995},
    };
    constexpr int16_t kTickets = 1688;
    for (const auto& screen : screens) {
        gUIRealScreenWidth = screen.width;
        gUIRealScreenHeight = screen.height;
        gLetter = screen.letter;
        gLine = screen.line;
        InterfaceWindow* const money = gGameWindow->CreateObject(1, 1, 0x2f, 258, 48, screen.money, 110);
        InterfaceWindow* const tickets = gGameWindow->CreateObject(1, 1, 0x33, kTickets, 48, 1963, 278);
        bool clear = true, whole = true, snug = true, split = true;
        std::string seen;
        for (const char* const name : {"Spawn one visitor", "Spawn guard", "Spawn one of each staff"}) {
            FreshCheating();
            ClickCheat(kPeople, name);
            if (!Waiting()) {
                whole = false;
                continue;
            }
            const InterfaceWindow* const prompt = Child(kPrompt);
            const InterfaceWindow* const text = Child(kPrompt)->GetWindow(kPromptText);
            const CoolRect &box = prompt->mRect, &inner = text->mRect;
            clear &= box.mLeft > screen.money && box.mRight < kTickets && box.mTop >= 0 && box.mBottom < 273;   // the cost of building is at 273
            const int32_t across = (inner.mRight - inner.mLeft) * screen.width / 2048, down = (inner.mBottom - inner.mTop) * screen.height / 1536;
            const Size size = Lay(gTexts[text], across);
            whole &= size.across <= across && size.down <= down && inner.mLeft > box.mLeft && inner.mRight < box.mRight &&
                     inner.mTop > box.mTop && inner.mBottom < box.mBottom;
            snug &= box.mRight - box.mLeft <= size.across * 2048 / screen.width + 60 && box.mBottom - box.mTop <= size.down * 1536 / screen.height + 40;
            // One line where there is room for it. Else one for each sentence; with too long a sentence no word stands alone.
            const std::vector<std::string> lines = Lines(gTexts[text], across);
            std::string all = gTexts[text];
            std::replace(all.begin(), all.end(), '\n', ' ');
            const std::string cancel = " Esc / right-click cancels.";
            const std::size_t first = all.size() - std::min(all.size(), cancel.size());   // the first sentence's letters
            const auto fits = [&](const std::string& line) { return Across(line) * 2048 / screen.width + 80 <= kTickets - screen.money; };
            const bool sentences = lines.size() == 2 && lines[1] == cancel.substr(1);
            split &= all.substr(first) == cancel && (fits(all) ? lines.size() == 1 : fits(all.substr(0, first)) ? sentences : lines.size() == 2) &&
                     lines.back().find(' ') != std::string::npos;
            for (const std::string& line : lines) seen += " [" + line + "]";
        }
        const std::string at = std::string(" at ") + screen.what;
        Check(clear, "on: the prompt is clear of the money and the golden tickets" + at);
        Check(whole, "on: its text is whole and inside it" + at);
        Check(snug, "on: it is no larger than its text needs" + at);
        Check(split, "on: it has one line, or two that end where a sentence does" + at + ":" + seen);
        Fresh();
        Remove(money);
        Remove(tickets);
    }
    gUIRealScreenWidth = 1024;
    gUIRealScreenHeight = 768;
    gLetter = 65;
    gLine = 18;
}

void TestHint() {
    constexpr int32_t kEnter = 0x10001, kLeave = 0x10002;
    const std::string hint = "Left-click to build path";
    Switch(true);
    Fresh();
    UI_SendMessage(gGameWindow, kEnter, 0, 0);
    Frame();
    Check(gHint == hint, "on: the game's hint is there while nothing waits");
    const struct { const char* what; void (*end)(); } ends[] = {
        {"a click on a path", [] { PointAtPath(); Park(0); }},
        {"a right click", [] { Park(1); }},
        {"Escape", [] { Type(kEscape); }},
        {"the end of the prompt's window", [] { if (Waiting()) Remove(Child(kPrompt)); }},
    };
    for (const auto& c : ends) {
        FreshCheating();
        ClickCheat(kPeople, "Spawn one visitor");
        Frame();
        bool away = Waiting() && gHint.empty();
        Park(0);   // on nothing: it goes on waiting
        Frame();
        away &= Waiting() && gHint.empty();
        Check(away, std::string("on: the game's hint is away while a cheat waits, until ") + c.what);
        c.end();
        Frame();
        Check(!Waiting() && gHint == hint, std::string("on: and is back after ") + c.what);
    }
    FreshCheating();
    ClickCheat(kPeople, "Spawn one visitor");
    UI_SendMessage(gGameWindow, kLeave, 0, 0);
    gHint = "Hire staff";
    Frame();
    Check(Waiting() && gHint == "Hire staff", "on: the help of a button the pointer is on stays");
    Fresh();
}

void TestJobs() {
    static const char* const kUs[] = {"Janitor", "Janitors", "Mechanic", "Mechanics", "Entertainer", "Entertainers", "Guard", "Guards", "Researcher", "Researchers"};
    static const char* const kEuropean[] = {"Cleaner", "Cleaners", "Mechanic", "Mechanics", "Entertainer", "Entertainers", "Guard", "Guards", "Scientist", "Scientists"};
    static const char* const kGerman[] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J"};
    auto names = [] {
        FreshCheating();
        Click(kTab + kPeople);
        std::string all;
        for (int32_t row = 4; row < 9; ++row) all += (all.empty() ? "" : ", ") + Text(kCheat + row);
        return all;
    };
    const std::string own = "Spawn guard, Spawn scientist, Spawn mechanic, Spawn cleaner, Spawn entertainer";
    Switch(true);
    gJobs = kUs;
    gText.mResourcePointers[1] = gText.mResourcePointers[17] = gArtwork;
    gText.mLanguageId = 0x409;
    Check(names() == "Spawn guard, Spawn researcher, Spawn mechanic, Spawn janitor, Spawn entertainer", "on: the US edition's names of the staff");
    ClickCheat(kPeople, "Spawn janitor");
    Check(Waiting() && PromptText().find("Spawn janitor: click a path.") == 0, "on: in the prompt too");
    PointAtPath();
    Park(0);
    Check(Events() == "cheat 21", "on: and the janitor comes");
    gJobs = kEuropean;
    gText.mLanguageId = 0x809;
    Check(names() == own, "on: the European edition's");
    gJobs = kGerman;
    gText.mLanguageId = 0x407;
    Check(names() == own, "on: in another language the menu stays in English");
    gText.mLanguageId = 0x409;
    gJobs = nullptr;
    Check(names() == own, "on: with no name in the table it has its own");
    gText.mResourcePointers[1] = gText.mResourcePointers[17] = nullptr;
    Check(names() == own, "on: and with no table");
    Fresh();
}

void TestRoom() {
    Switch(true);
    FreshCheating();
    FreeThings(64 + 4);
    ClickCheat(kPeople, "Spawn five visitors");
    Check(!Waiting() && Text(kNote) == "No change: the park has no room for more people.", "on: no five visitors where the game has room for four");
    ClickCheat(kPeople, "Spawn one visitor");
    FreeThings(64);
    PointAtPath();
    Park(0);
    Check(!Waiting() && Events().empty(), "on: nor one when the last room went while it waited");

    FreshCheating();
    FreeThings(64 + 3);   // the test park has three cells of path and one entrance
    ClickCheat(kPeople, "Populate park (adds staff too)");
    const std::string refused = Events();
    FreeThings(64 + 4);
    ClickCheat(kPeople, "Populate park (adds staff too)");
    Check(refused.empty() && Events() == "cheat 15", "on: the park is populated only with room for a person on every cell of path");
}

void TestVisitors() {
    Switch(true);
    CArrival& arrival = gGameWorld->mArrival;
    const std::string button = "Call 500 test visitors";
    FreshCheating();
    gGateStatus = 0;
    ClickCheat(kPeople, button);
    Check(arrival.mPeopleOnBus == 500 && arrival.mOffloading == 1 && gHistory == 500 && Events() == "gates 1" && Shown(Menu()) &&
              Text(kNote).find("Called 500 visitors.") == 0,
          "on: 500 visitors come with the arrival vehicle, through open gates");
    ClickCheat(kPeople, button);
    Check(arrival.mPeopleOnBus == 1000 && Events().empty(), "on: 500 more join them");
    ClickCheat(kPeople, button);
    ClickCheat(kPeople, button);
    Check(arrival.mPeopleOnBus == 1500 && Text(kNote) == "No visitors called: the park has no room for more.", "on: never more than the game's 1500");
    FreshCheating();
    gVisitors = 1300;
    arrival.mPeopleOnBus = 50;
    ClickCheat(kPeople, button);
    Check(arrival.mPeopleOnBus == 200, "on: those in the park and on their way count");
    FreshCheating();
    gVisitors = 1700;
    arrival.mPeopleOnBus = -20;
    ClickCheat(kPeople, button);
    Check(arrival.mPeopleOnBus == -20 && arrival.mOffloading == 0, "on: a park over the limit gets none");
    FreshCheating();
    FreeThings(64 + 30);
    ClickCheat(kPeople, button);
    Check(arrival.mPeopleOnBus == 30, "on: no more than the game has room for");
    ClickCheat(kPeople, button);
    Check(arrival.mPeopleOnBus == 30 && Text(kNote) == "No visitors called: the park has no room for more.", "on: and the menu says so in a park with few visitors");
}

}  // namespace

int main() {
    gWorld = gGameWorld = static_cast<CWorld*>(std::calloc(1, sizeof(CWorld)));
    gRideInfo = static_cast<RideInfo*>(std::calloc(1, sizeof(RideInfo)));
    gMouse = static_cast<CMouse*>(std::calloc(1, sizeof(CMouse)));
    gPaths = {5 * 128 + 7, 5 * 128 + 8 + 128, 9 * 128 + 1};
    gEntrances = {3};
    FillCheats<0>::Do();
    gGameWindow = new InterfaceWindow(nullptr, 1, 1, 0, 0, 2048, 1536);
    gGameWindow->SetCallbackFunction(Engine_GameWinMsg);
    gFirstPersonWindow = new InterfaceWindow(nullptr, 0, 2, 0, 0, 2048, 1536);
    TestOff();
    TestOpen();
    TestWhere();
    TestLayout();
    TestSwitch();
    TestEvents();
    TestPlaces();
    TestPrompt();
    TestHint();
    TestJobs();
    TestRoom();
    TestVisitors();
    Switch(false);
    Check(!gModCheatMenu, "off again: the flag is clear");
    std::printf(gFailures == 0 ? "all passed\n" : "%d failed\n", gFailures);
    return gFailures == 0 ? 0 : 1;
}
