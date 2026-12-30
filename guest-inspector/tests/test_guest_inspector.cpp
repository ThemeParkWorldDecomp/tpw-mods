// The tests of the Pinned visitor inspector: the port's pointer and click in the park (ContextMouse and then
// ContextMouseClick, src/game/ui/ui_main.cpp, as the park window calls them: the first says what the pointer is over, with
// the keys held, and the second acts on that) and the inspector (src/game/ui/GuestInspector.cpp), with the mod off and on.
// The park, the visitors, the keyboard and the camera are fakes here.
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "AdvisorQueue.h"
#include "FS_Online.h"
#include "GameSys.h"
#include "GuestInspector.h"
#include "MapCell.h"
#include "Mouse.h"
#include "PortFreeCamera.h"
#include "StaffDB.h"
#include "Text.h"
#include "TbITable.h"
#include "TPCamera.h"
#include "TrueTypeRender.h"
#include "UI_Base.h"
#include "TbAudioSystem.h"
#include "ThingReceivers.h"
#include "World.h"
#include "analyser.h"
#include "intrface.h"
#include "mods.h"
#include "ui_main.h"

namespace tpw::mods {
void SwitchOn_guest_inspector(Hooks& hooks);   // guest_inspector.cpp; the launcher's catalog declares it too
}

namespace {

int gFailures = 0;

void Check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++gFailures;
}

constexpr uint32_t kControl = 0x1000, kShift = 0x200;
uint32_t gKeys;              // the keys held
CThing* gClicked;            // what UI_CheckSelected found under the pointer
int32_t gLocator;            // the panel up: 0 none, 2 the visitor locator
int gHints, gCursor, gGround, gStaffShown;   // the hints and the cursor for the pointer; the clicks that went to the ground, or to a worker
std::vector<const void*> gShown, gLookedAt;   // the visitors whose own panel opened; the ones the camera went to
int32_t gMenuUp;
bool gAccents;               // the game's words are in a language with accents
alignas(16) uint8_t gStates[64];   // the table of what visitors do

struct Keyboard : SamsUtilities::UKeyboard {
    uint32_t GetModifiers() override { return gKeys; }
} gTestKeyboard;

// A person as the game lays it out: the fields the inspector reads, at their Mac offsets.
struct Guest {
    alignas(16) uint8_t bytes[0x400] = {};
    explicit Guest(uint16_t id, uint8_t kind = 1) {
        Thing()->mThingId = id;
        Thing()->mKind = kind;
        Put<uint32_t>(0x1d4, 1000u + id);
        Put<uint32_t>(0x1d8, kind == 1 ? id - 9u : 0u);   // the visitor's own number, which the game's texts show
    }
    CThing* Thing() { return reinterpret_cast<CThing*>(bytes); }
    template <class T> void Put(int32_t offset, T value) { std::memcpy(bytes + offset, &value, sizeof value); }
};

alignas(16) uint8_t gParks[2][64];
CWorld* Park(int i) { return reinterpret_cast<CWorld*>(gParks[i]); }

// The pointer comes to a person and the button goes down: what the park window's message function does (Engine_GameWinMsg).
void Point(Guest& guest, uint32_t keys) {
    gIntrface.mPointedStaffOrGuest = guest.Thing();
    gKeys = keys;
    ContextMouse(0);
}
void Click(Guest& guest, uint32_t keys) {
    Point(guest, keys);
    ContextMouse(0);
    ContextMouseClick();
}

void Enter(Guest& guest) { gThingArray[guest.Thing()->mThingId].mThing = guest.bytes; }
void Leave(uint16_t id) { gThingArray[id].mThing = nullptr; }

std::vector<std::string> Panel() { return gPinnedGuestLines != nullptr ? gPinnedGuestLines() : std::vector<std::string>{}; }
std::string Title() { const auto lines = Panel(); return lines.empty() ? "" : lines[0]; }
size_t Followed() { gLookedAt.clear(); FollowPinnedGuest(); return gLookedAt.size(); }

void Reset() {
    gShown.clear();
    gLookedAt.clear();
    gHints = gCursor = gGround = gStaffShown = 0;
    gLocator = 0;
    gMenuUp = 0;
    gPortExternalView = false;
    gFirstPersonFlags = 0;
    gPortFreeCamera = false;
    gPortFree = {};
    gWorld = Park(0);
}

void TestOff(Guest& a) {
    Reset();
    for (const uint32_t keys : {0u, kControl, kControl | kShift}) Click(a, keys);
    Check(gShown.empty() && gHints == 0 && gGround == 3, "off: a click on a visitor without Shift alone goes to the ground, as in the original");
    Click(a, kShift);
    Check(gShown.size() == 1 && gShown[0] == a.bytes && gHints == 1, "off: Shift and a click opens the visitor's own panel");
    gLocator = 2;
    Click(a, 0);
    Check(gShown.size() == 2 && gGround == 3, "off: with the visitor locator open a plain click does");
    Click(a, kControl);
    Click(a, kShift);
    Check(gShown.size() == 2 && gGround == 3, "off: and there one with a key held does nothing");
    gLocator = 0;
    Check(gPinnedGuestLines == nullptr && Followed() == 0, "off: nothing is pinned, drawn or followed");
}

void TestPin(Guest& a, Guest& b) {
    Reset();
    Click(a, 0);
    Check(gShown.empty() && gGround == 1, "on: a plain click goes to the ground, as before");
    Click(a, kShift);
    gLocator = 2;
    Click(a, 0);
    gLocator = 0;
    Check(gShown.size() == 2 && gPinnedGuestLines == nullptr, "on: Shift and a click, or the visitor locator, opens the visitor's own panel, as before");
    gShown.clear();
    Point(a, 0);
    gGround = gHints = gCursor = 0;
    Point(a, kControl);
    Check(gHints == 1 && gCursor == 2, "on: with Ctrl held the pointer over a visitor shows it, with the original's hint and hand");
    Click(a, kControl);
    Check(gShown.empty() && Title() == "FOLLOWING VISITOR #12", "on: Ctrl and a click pins the visitor, and the own panel stays shut");
    Check(gGround == 0, "on: and nothing happens on the ground");
    Check(Followed() == 1 && gLookedAt[0] == a.bytes, "on: the camera goes to the pinned visitor");
    Click(b, kControl);
    Check(Title() == "FOLLOWING VISITOR #13" && Followed() == 1 && gLookedAt[0] == b.bytes, "on: Ctrl and a click on another visitor changes over to them");
    Click(b, kControl);
    Check(gPinnedGuestLines == nullptr && Followed() == 0 && gShown.empty(), "on: Ctrl and a click on the same visitor closes it");
    Click(a, kControl | kShift);
    Check(Title() == "VISITOR #12" && Followed() == 0, "on: with Shift too the camera stays free");
    Click(a, kControl);
    Check(gPinnedGuestLines == nullptr, "on: and it closes the same way");
    Guest worker(23, 5), dead(24);
    dead.Thing()->mDead = 1;
    Enter(worker);
    Enter(dead);
    Click(worker, kControl);
    Check(gPinnedGuestLines == nullptr && gStaffShown == 1 && gShown.empty(), "on: Ctrl and a click on a worker opens the worker's panel, as in the original");
    gGround = 0;
    Click(dead, kControl);
    Check(gPinnedGuestLines == nullptr && gGround == 1 && gShown.empty(), "on: only a visitor who is there can be pinned");
    gLocator = 2;
    Click(a, kControl);
    Check(Title() == "FOLLOWING VISITOR #12", "on: Ctrl and a click pins with the visitor locator open too");
    Click(a, kControl);
    gLocator = 0;
    Leave(23);
    Leave(24);
}

void TestFigures(Guest& a) {
    Reset();
    a.Put<uint32_t>(0x1a0, 125);
    a.Put<int32_t>(0x220, 7);
    a.Put<int32_t>(0x1bc, 3 * 60 + 5);
    const float values[] = {81.9f, 12.0f, 34.0f, 56.0f, 78.0f, 90.0f, 23.0f};
    const int32_t offsets[] = {0x19c, 0x1a4, 0x1a8, 0x1ac, 0x1b0, 0x1b4, 0x1b8};
    for (int i = 0; i < 7; ++i) a.Put(offsets[i], values[i]);
    Click(a, kControl);
    const std::vector<uint8_t> before(a.bytes, a.bytes + sizeof a.bytes);
    const std::vector<std::string> want = {"FOLLOWING VISITOR #12", "Walking around", "Cash: $125", "Time remaining: 3:05",
        "Happiness (higher is better): 81/100", "Thirst: 12/100", "Hunger: 34/100", "Toilet need: 56/100", "Nausea: 78/100",
        "Litter: 90/100", "Fatigue: 23/100", "Needs: lower is better", "Ctrl-click same visitor to close"};
    Check(Panel() == want, "on: the panel shows the visitor's own figures");
    FollowPinnedGuest();
    Check(std::memcmp(before.data(), a.bytes, sizeof a.bytes) == 0, "on: nothing in the visitor is changed");
    a.Put<int32_t>(0x1bc, -4);
    a.Put(0x19c, std::numeric_limits<float>::quiet_NaN());
    a.Put(0x1a4, 1e30f);
    a.Put(0x1a8, -5.0f);
    const auto odd = Panel();
    Check(odd.size() == 13 && odd[3] == "Time remaining: 0:00" && odd[4] == "Happiness (higher is better): 0/100" &&
          odd[5] == "Thirst: 100/100" && odd[6] == "Hunger: 0/100", "on: figures out of range are held to 0 and 100");
    Click(a, kControl);
}

// The visitor's own number and what they are doing, in the game's words, as they change.
void TestWords(Guest& a) {
    Reset();
    a.Put<uint32_t>(0x1d8, 0);
    Click(a, kControl);
    Check(Title() == "FOLLOWING NEW VISITOR", "on: a visitor who has not paid to come in has no number yet");
    Click(a, kControl);
    Click(a, kControl | kShift);
    Check(Title() == "NEW VISITOR", "on: nor with the camera free");
    a.Put<uint32_t>(0x1d8, 40);
    Check(Title() == "VISITOR #40", "on: and has it as soon as the game gives it");
    const auto doing = [&](int32_t state) { a.Put(0x220, state); const auto lines = Panel(); return lines.size() == 13 ? lines[1] : "no line"; };
    Check(doing(3) == "Waiting for park to open", "on: the state is in the game's words, with a capital first");
    Check(doing(8).empty(), "on: the state without words leaves its line empty");
    Check(doing(0x16).empty() && doing(-1).empty() && doing(0x7fffffff).empty(), "on: so does a number that is no state");
    Guest ride(30, 3);
    Enter(ride);
    a.Put<uint16_t>(0x1dc, 30);
    Check(doing(0x10) == "Using: Big Wheel", "on: a visitor on a ride has the ride's name");
    Leave(30);
    Check(doing(0x10).empty(), "on: and none once the ride is gone");
    a.Put<uint16_t>(0x1dc, 0xffff);
    Check(doing(0x10).empty(), "on: nor for a number outside the park's table");
    gAccents = true;
    Check(doing(7) == "\x83t\x8e \xa7?", "on: accented letters are the panel font's own");
    gPortSignCodePage = 1251;
    Check(doing(7).empty(), "on: a translation in Cyrillic leaves the line empty");
    gPortSignCodePage = 0;
    gAccents = false;
    gText.mResourcePointers[9] = nullptr;
    Check(doing(7).empty(), "on: so does a game without the texts");
    gText.mResourcePointers[9] = gStates;
    a.Put<uint32_t>(0x1d8, 12);
    Click(a, kControl);
}

void TestLeaves(Guest& a) {
    Reset();
    Click(a, kControl);
    // The table's row alone says that the visitor is gone: the memory they were in may look the same for a while.
    Leave(21);
    Check(Panel().empty() && gPinnedGuestLines == nullptr, "on: a visitor who is not in the park's table is let go");
    Enter(a);
    Click(a, kControl);
    Leave(21);
    std::memset(a.bytes, 0xdd, sizeof a.bytes);
    Check(Panel().empty() && gPinnedGuestLines == nullptr, "on: the panel closes when the visitor leaves");
    a = Guest(21);
    Enter(a);
    Check(Followed() == 0, "on: and does not come back for the next visitor with the same number");
    Click(a, kControl);
    a.Put<uint32_t>(0x1d4, 5555);
    Check(Followed() == 0 && gPinnedGuestLines == nullptr, "on: another visitor in the same place in memory is not taken for the pinned one");
    Click(a, kControl);
    a.Thing()->mDead = 1;
    Check(Panel().empty(), "on: a visitor who is being removed is let go");
    a.Thing()->mDead = 0;
    Click(a, kControl);
    a.Thing()->mKind = 2;
    Check(Panel().empty(), "on: a thing that is no visitor any more is let go");
    a.Thing()->mKind = 1;
    for (CWorld* park : {Park(1), static_cast<CWorld*>(nullptr)}) {
        gWorld = Park(0);
        Click(a, kControl);
        gWorld = park;
        Check(Panel().empty() && gPinnedGuestLines == nullptr, "on: another park, or none, lets the visitor go");
    }
    gWorld = nullptr;
    Click(a, kControl);
    Check(gPinnedGuestLines == nullptr, "on: nothing is pinned without a park");
}

void TestScreens(Guest& a) {
    Reset();
    Click(a, kControl);
    gMenuUp = 1;
    Check(Panel().empty() && gPinnedGuestLines != nullptr, "on: hidden, and still pinned, with the main menu up");
    gMenuUp = 0;
    gPortExternalView = true;
    Check(Panel().empty() && gPinnedGuestLines != nullptr, "on: hidden, and still pinned, on the island screen");
    gPortExternalView = false;
    // The windows: the park's and first person's are always there; a panel, or a dialog's holder, hides the inspector.
    alignas(16) static uint8_t blocks[6][sizeof(InterfaceWindow)];
    InterfaceWindow* window[6];
    const int32_t ids[] = {1, 0, 1, 77, 1, 500};
    for (int i = 0; i < 6; ++i) {
        window[i] = reinterpret_cast<InterfaceWindow*>(blocks[i]);
        window[i]->mId = ids[i];
    }
    const auto [root, park, person, tip, dialog, panel] = window;
    gUIRootWindow = root;
    gGameWindow = park;
    gFirstPersonWindow = person;
    root->mChild = park;
    park->mNext = person;
    person->mNext = tip;
    Check(!Panel().empty(), "on: shown with the park alone on the screen");
    gUIPanelWindow = panel;
    Check(Panel().empty() && gPinnedGuestLines != nullptr, "on: hidden, and still pinned, while a panel or the park map is open");
    Check(Followed() == 1, "on: and the camera goes on following");
    gUIPanelWindow = nullptr;
    Check(!Panel().empty(), "on: back when it closes");
    tip->mNext = dialog;
    Check(Panel().empty() && gPinnedGuestLines != nullptr, "on: hidden while a dialog is open");
    tip->mNext = nullptr;
    Check(!Panel().empty(), "on: and back after it");
    gUIRootWindow = gGameWindow = gFirstPersonWindow = nullptr;
    for (const uint32_t view : {2u, 4u, 0x10u}) {
        gFirstPersonFlags = view;
        Check(Followed() == 0 && !Panel().empty(), "on: the camera is left alone in first person");
    }
    gFirstPersonFlags = 0;
    gPortFreeCamera = true;
    Check(Followed() == 1, "on: the Free camera follows too");
    gPortFree.flyWanted = true;
    Check(Followed() == 0, "on: the camera's fly mode is not ended");
    gPortFree.flyWanted = false;
    gPortFree.fly = true;
    Check(Followed() == 0, "on: nor while it flies");
    gPortFree.fly = false;
    Check(Followed() == 1, "on: and the camera follows again after it");
    gModGuestInspector = false;
    Check(Followed() == 0 && gPinnedGuestLines == nullptr, "off again: nothing stays pinned");
}

}  // namespace

// ---- The game around them ----

CThingArrayEntry gThingArray[kThingArraySize];
CWorld* gWorld;
uint32_t gFirstPersonFlags;
namespace SamsUtilities {
UKeyboard* gKeyboard = &gTestKeyboard;
UKeyboard::UKeyboard() {}
uint8_t UKeyboard::IsOptionDown() { return 0; }
uint8_t UKeyboard::IsCommandDown() { return 0; }
uint32_t UKeyboard::GetModifiers() { return 0; }
}
tag_IDX_TYPE<IDXTYPEUniqueNameThingId, uint16_t> CThing::GetThingId() const { return {mThingId}; }
int32_t MainMenuUp() { return gMenuUp; }
InterfaceWindow* gUIRootWindow;
InterfaceWindow* InterfaceWindow::GetChild(int32_t) { return mChild; }
InterfaceWindow* InterfaceWindow::GetNext() { return mNext; }
int32_t InterfaceWindow::GetID() { return mId; }
void UIMain_ZoomToPeep(CPeep* peep) { gLookedAt.push_back(peep); }
CThing* UI_GetSelectedPeep() { return gClicked; }
void VisitorStatusPanel::Show(CThing* thing) { gShown.push_back(thing); }
CWorld* gGameWorld;
CMouse* gMouse;
CMouseMode* gMouseMode;
void UI_CheckSelected() { gClicked = static_cast<CThing*>(gIntrface.mPointedStaffOrGuest); }   // as ui_allKidsPanel.cpp
int32_t StaffPanelUp() { return gLocator; }
int32_t LLCC_SystemGetMode() { return 0; }
void SetHelpTextString(char16_t*) {}
void UI_SetGameWindowCursor(int16_t cursor) { gCursor = cursor; }

// The help line's texts: 0x229 and 0x22a are the two for a visitor.
char16_t gUIMainConvertBuffer[0x4000];
#define TPW_NAMED(name) __asm__(TPW_NAMED_2(__USER_LABEL_PREFIX__) name)
#define TPW_NAMED_2(prefix) TPW_NAMED_3(prefix)
#define TPW_NAMED_3(prefix) #prefix
alignas(16) extern uint8_t gTextStore[] TPW_NAMED("gText");
alignas(16) uint8_t gTextStore[sizeof(CText)];   // the game's texts: zero but for one table, since the tables are the fakes below
char16_t* UIMain_ConvertMulti(unsigned char*) { return gUIMainConvertBuffer; }
const unsigned char* TbITable::GetConstString(uint32_t) const { return reinterpret_cast<const unsigned char*>(""); }
int32_t TbITable::FormatString(char16_t* out, uint32_t size, uint32_t id, ...) const {
    if (static_cast<const void*>(this) != gStates) {
        if (id == 0x229 || id == 0x22a) ++gHints;
        return 0;
    }
    std::u16string words = id == 3 ? u"waiting for park to open" : id == 7 ? gAccents ? u"\u00c9t\u00e9 \u00df\u0416" : u"Walking around" : u"";
    if (id == 0x10) {
        va_list tags;
        va_start(tags, id);
        words = std::u16string(u"Using: ") + va_arg(tags, TbUniStringVTag*)->mText;
        va_end(tags);
    }
    if (words.size() < size) std::memcpy(out, words.c_str(), (words.size() + 1) * sizeof(char16_t));
    return 0;
}
int32_t TbUniStringVTag::Format(CStaticBuffer&, TbVarFormat&) { return 0; }
int32_t TbIntegerVTag::Format(CStaticBuffer&, TbVarFormat&) { return 0; }

// The ground under the person: grass, with nothing on it. A click there starts a path.
int32_t CMapCell::IsGrass() const { return 1; }
void LLCR_OverRide(uint16_t* out, int32_t, int32_t) { *out = 0; }
tag_IDX_TYPE<IDXTYPEUniqueNameMapId, uint16_t> CMap::GetParkEntrancePos(int32_t) const { return {0x3000}; }
tag_IDX_TYPE<IDXTYPEUniqueNameMapId, uint16_t> CMap::GetTicketBoothPos(int32_t) const { return {0x3100}; }
const char16_t* CStaff::GetName() const { return u""; }
void CStaff::BeingPointedAt() {}
void StaffStatusPanel::Show(CThing*) { ++gStaffShown; }
void CMouse::AssignMouseMode(CMouseMode*) {}

// What the pointer or a click on anything else calls: never reached here.
[[noreturn]] static void Unused(const char* name) {
    std::printf("FAIL %s was called\n", name);
    std::exit(1);
}
CIntrface gIntrface;
int32_t gSoundBanks[8];
int32_t gMouseWord1E0, gMouseWord1E4;
StaffStatusPanel gStaffStatusPanel;
VisitorStatusPanel gVisitorStatusPanel;
void HighlightRide() { Unused("HighlightRide"); }
RideInfo* CObject::GetDBInfo() const { Unused("GetDBInfo"); }
tag_IDX_TYPE<IDXTYPEUniqueNameObjectId, uint16_t> CObject::UpgradesWhat() { Unused("UpgradesWhat"); }
void CObject::GetUIName(char16_t* out, uint32_t) { std::memcpy(out, u"Big Wheel", sizeof u"Big Wheel"); }   // the ride a visitor is on
int32_t CMapCell::IsRide() const { Unused("IsRide"); }
int32_t CMapCell::IsExit() const { Unused("IsExit"); }
int32_t CMapCell::IsEntrance() const { Unused("IsEntrance"); }
void GAME_ASSERTMSG(int32_t condition, const char* text, ...) { if (condition == 0) Unused(text); }
void CoasterEditMode(void*) { Unused("CoasterEditMode"); }
int32_t SOUND_SendEvent(int32_t, int32_t, int32_t, int32_t, int32_t, int32_t) { Unused("SOUND_SendEvent"); }
void LLCC_SetRideRotation(int32_t, bool) { Unused("LLCC_SetRideRotation"); }
void* UI_GetSelectedObject() { Unused("UI_GetSelectedObject"); }
void UI_SetSelectedObject(void*) { Unused("UI_SetSelectedObject"); }
void CreateEntryPricePanel() { Unused("CreateEntryPricePanel"); }
void LLCM_SetCurrentObject(bool) { Unused("LLCM_SetCurrentObject"); }
void UIMain_GotoStatusPanelForThing(void*) { Unused("UIMain_GotoStatusPanelForThing"); }
ObjectControl* CControlManager::GetObjectControl(tag_IDX_TYPE<IDXTYPEUniqueNameObjectId, uint16_t>, int32_t) { Unused("GetObjectControl"); }
CBankAccount* CWorld::GetBankAccount() { Unused("GetBankAccount"); }
int32_t CBankAccount::GetBalance() const { Unused("GetBalance"); }
tag_IDX_TYPE<IDXTYPEUniqueNameThingId, uint16_t> CMapCell::GetObjectThingId() const { Unused("GetObjectThingId"); }
// The mouse modes a click makes, by their linker names.
extern "C" {
void DefaultMode() TPW_NAMED("_ZN10CMMDefaultC1Ev");
void DefaultMode() { Unused("CMMDefault"); }
void PathMode() TPW_NAMED("_ZN11CMMPathDrawC1E10CELL_MODES12tag_IDX_TYPEI25IDXTYPEUniqueNameObjectIdtE");
void PathMode() { Unused("CMMPathDraw"); }
void PathMode2() TPW_NAMED("_ZN11CMMPathDrawC1E10CELL_MODES");
void PathMode2() { ++gGround; }   // a path is started on the ground
}

int main() {
    alignas(16) static uint8_t mouse[256];
    gMouse = reinterpret_cast<CMouse*>(mouse);
    static uint64_t land[0x400000 / 8];   // the park's cells, all empty; the pointer is over the first
    gGameWorld = reinterpret_cast<CWorld*>(land);
    gIntrface.mF24 = 1;
    gText.mResourcePointers[9] = gStates;
    Guest a(21), b(22);
    Enter(a);
    Enter(b);
    tpw::mods::Hooks hooks;
    tpw::mods::Apply(hooks);
    TestOff(a);
    tpw::mods::SwitchOn_guest_inspector(hooks);
    tpw::mods::Apply(hooks);
    TestPin(a, b);
    TestFigures(a);
    TestWords(a);
    TestLeaves(a);
    TestScreens(a);
    std::printf(gFailures == 0 ? "all passed\n" : "%d failed\n", gFailures);
    return gFailures == 0 ? 0 : 1;
}
