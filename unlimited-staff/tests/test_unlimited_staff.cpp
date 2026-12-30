// The tests of Unlimited staff: the port's CStaffDB::CountStaffTypes and CStaffDB::EnforceCap (src/game/people/StaffDB.cpp)
// with the mod off and on, over a world of staff and visitors. The world's used list and the message to the hire panel
// are fakes here. The first version is CornyDonkeh's.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "mods.h"
#include "Debug.h"
#include "FS_Online.h"
#include "MainBalance.h"
#include "StaffDB.h"
#include "StaffHiring.h"
#include "ThingReceivers.h"
#include "UIInterface.h"
#include "World.h"

// The mod's own switch-on function (unlimited_staff.cpp; the launcher's catalog declares it too).
namespace tpw::mods {
void SwitchOn_unlimited_staff(Hooks& hooks);
}

// The globals and functions of other files the count reads.
CMainBalance gMainBalance;
CMainBalance::~CMainBalance() {}
void CBalanceTable::Init() {}
const BalanceDescription* CMainBalance::GetBalanceDescription(int32_t) { return nullptr; }
BalanceValue* CMainBalance::GetBalanceValuesStart() { return mValues; }
CThingArrayEntry gThingArray[kThingArraySize];
CWorld* gWorld;
UIInterface gUIInterface;
CGameType::CGameType() { mType = kGameTypeNormal; }

namespace {

std::vector<int32_t> gWithdrawn;    // the records the hire panel was told of
int gThings = 0;                    // the world's used list is entries 1 to gThings
int gFailures = 0;

struct ThingBytes {
    alignas(CThing) unsigned char bytes[sizeof(CThing)];
};
std::vector<ThingBytes> gBlocks(kThingArraySize);

void Check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++gFailures;
}

}  // namespace

void GAME_ASSERTMSG(int32_t condition, const char* format, ...) {
    if (condition == 0) {
        std::printf("FAIL assert: %s\n", format);
        ++gFailures;
    }
}
void UIInterface::StaffDBChange(int32_t slot) { gWithdrawn.push_back(slot); }
tag_IDX_TYPE<IDXTYPEUniqueNameThingId, uint16_t> CWorld::GetUsedThingHead() const {
    return {static_cast<uint16_t>(gThings == 0 ? 0 : 1)};
}
tag_IDX_TYPE<IDXTYPEUniqueNameThingId, uint16_t> CWorld::GetNextUsedThing(const CThing* thing) const {
    const int index = static_cast<int>(reinterpret_cast<const ThingBytes*>(thing) - gBlocks.data());
    return {static_cast<uint16_t>(index < gThings ? index + 1 : 0)};
}

namespace {

// The jobs in the game's order, with their thing kinds and the limits of levels/Standard.sam.
const char* const kJobs[5] = {"cleaners", "mechanics", "entertainers", "guards", "researchers"};
const uint8_t kKinds[5] = {5, 4, 6, 7, 8};
const int kLimits[5] = {30, 15, 30, 15, 10};

void Park(const int (&staff)[5], int visitors) {
    gThings = 0;
    std::memset(static_cast<void*>(gThingArray), 0, sizeof gThingArray);
    auto add = [](uint8_t kind) {
        ++gThings;
        CThing* thing = reinterpret_cast<CThing*>(gBlocks[static_cast<size_t>(gThings)].bytes);
        thing->mKind = kind;
        gThingArray[gThings].mThing = thing;
    };
    for (int i = 0; i < visitors; ++i) add(1);
    for (int job = 0; job < 5; ++job)
        for (int i = 0; i < staff[job]; ++i) add(kKinds[job]);
}

alignas(CStaffDB) unsigned char gStorage[sizeof(CStaffDB)];
CStaffDB* Db() { return reinterpret_cast<CStaffDB*>(gStorage); }
CStaffInfo* Record(int slot) { return reinterpret_cast<CStaffInfo*>(Db()->mRecords) + slot; }

// The list with one person of each job in slots 0 to 4, then the original's cap run on it.
void EnforceCap(bool modOn, GameType type) {
    tpw::mods::Hooks hooks;
    if (modOn) tpw::mods::SwitchOn_unlimited_staff(hooks);
    tpw::mods::Apply(hooks);
    gLoansGameTypeGuard = 1;
    reinterpret_cast<CGameType*>(gLoansGameTypeStorage)->mType = type;
    std::memset(gStorage, 0, sizeof gStorage);
    for (int job = 0; job < 5; ++job) {
        Record(job)->mValid = 1;
        Record(job)->mType = static_cast<uint32_t>(job);
    }
    gWithdrawn.clear();
    Db()->EnforceCap();
}

// Every job's count is right, and exactly the jobs of `stopped` stop and have their person taken off the list.
bool Is(const int (&staff)[5], const bool (&stopped)[5]) {
    std::vector<int32_t> withdrawn;
    for (int job = 0; job < 5; ++job) {
        if (Db()->mPeopleInCat[job] != staff[job]) return false;
        if ((Db()->mStopProducing[job] != 0) != stopped[job]) return false;
        if ((Record(job)->mValid == 0) != stopped[job]) return false;
        if (stopped[job]) withdrawn.push_back(job);
    }
    return gWithdrawn == withdrawn;
}

}  // namespace

int main() {
    gWorld = static_cast<CWorld*>(std::calloc(1, sizeof(CWorld)));
    for (int job = 0; job < 5; ++job) gMainBalance.mValues[kMainBalanceStaffMaxInPark + job].mInteger = kLimits[job];
    const bool none[5] = {};
    const bool all[5] = {true, true, true, true, true};

    for (int job = 0; job < 5; ++job) {
        for (int over = -1; over <= 1; ++over) {
            int staff[5] = {1, 2, 3, 4, 5};
            staff[job] = kLimits[job] + over;
            Park(staff, 7);
            bool stopped[5] = {};
            stopped[job] = over >= 0;
            const std::string what = std::to_string(staff[job]) + " " + kJobs[job];
            EnforceCap(false, kGameTypeNormal);
            Check(Is(staff, stopped), "mod off: " + what + (over >= 0 ? ", no more are offered" : ", more are offered"));
            EnforceCap(true, kGameTypeNormal);
            Check(Is(staff, none), "mod on : " + what + ", more are offered");
            EnforceCap(true, kGameTypeEasy);
            Check(Is(staff, none), "mod on : " + what + ", more are offered in the easy game");
            EnforceCap(true, kGameTypeOnline);
            Check(Is(staff, stopped), "mod on : " + what + ", an online park keeps the original's limit");
        }
    }

    // A park made with the mod: with the mod off every worker is still there and counted, and no more are offered.
    const int many[5] = {500, 500, 500, 500, 500};
    Park(many, 1500);
    EnforceCap(true, kGameTypeNormal);
    Check(Is(many, none), "mod on : 500 of every job and 1500 visitors, more are offered");
    EnforceCap(false, kGameTypeNormal);
    Check(Is(many, all) && gThings == 4000, "mod off: the same park keeps its 2500 staff, no more are offered");

    // The world's table: one thing short of the limit, and at it.
    const int crowd[5] = {40, 14, 40, 14, 11};   // two jobs under their limit, three over
    const bool overs[5] = {true, false, true, false, true};
    Park(crowd, kUnlimitedStaffThings - 1 - 119);
    EnforceCap(true, kGameTypeNormal);
    Check(gThings == kUnlimitedStaffThings - 1 && Is(crowd, none), "mod on : 8191 things in the park, more are offered");
    Park(crowd, kUnlimitedStaffThings - 119);
    EnforceCap(true, kGameTypeNormal);
    Check(gThings == kUnlimitedStaffThings && Is(crowd, overs), "mod on : 8192 things in the park, the original's limits hold");
    Check(kThingArraySize - 1 - kUnlimitedStaffThings >= 1500, "the table then still has room for 1500 visitors");

    std::printf(gFailures == 0 ? "all passed\n" : "%d failed\n", gFailures);
    return gFailures == 0 ? 0 : 1;
}
