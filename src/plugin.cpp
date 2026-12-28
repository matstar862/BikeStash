// BikeStash: motorbikes hold stash bags, with the game's own STORAGE prompt, list, panel and movements.
// The game never offers STORAGE on a motorbike. While the player stands behind one on foot, two values in memory are changed, and put back when they leave:
//   - that one bike gets the tag the game itself uses on a bike that "is no motorcycle" for the boot menu;
//   - its model counts as having an open load space without a lid.
// One thing the game leaves half done on a motorbike is finished here: its STOW BAG, offered on an empty bike, starts and stops again (see stow()).
// No game file and no game code is changed. How the boot menu decides: korpsicle, Real Garages VI (MIT, see CREDITS-AND-LICENCES.txt);
// the tag and the flag were found for this mod.
#include "vise.h"
#include "natives.h"
#include <psapi.h>
#include "vise_menu_ext.h"

#include <algorithm>
#include <atomic>
#include <intrin.h>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <share.h>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

#ifndef BIKESTASH_BAGS
#define BIKESTASH_BAGS 2
#endif
static_assert(BIKESTASH_BAGS == 2 || BIKESTASH_BAGS == 10, "there are two versions: 2 and 10 bags");

constexpr char kVersion[] = "0.14.2";
constexpr uint32_t kGameBuild = 0x6AF783D4; // 1.0.2.1

// Game functions, only used when their first bytes are the ones of this build.
constexpr uint64_t kEntityRva = 0x007BA630, kTagsRva = 0x04DB6340, kTagIndexRva = 0x032EBD00, kTagRegistryRva = 0x08566280;
constexpr uint8_t kEntityStart[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x96, 0xCC, 0xC7, 0xFF, 0x48, 0x85, 0xC0, 0x74, 0x1E, 0x48};
constexpr uint8_t kTagsStart[] = {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x04, 0x00};
constexpr uint8_t kTagIndexStart[] = {0xB8, 0xFF, 0xFF, 0xFF, 0xFF, 0x85, 0xC9, 0x74, 0x19, 0x41, 0x89, 0xCA};
// The game's table of vehicles and the handle of one in it, as ViceHook's worldGetAll reads them (first seen in VISE, both MIT).
constexpr uint64_t kVehiclesRva = 0x0ABBE8C8, kHandleRva = 0x002A6520;
constexpr uint8_t kHandleStart[] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x38, 0xC5, 0xF8, 0x57, 0xC0, 0x48, 0x89, 0xD6, 0x48, 0x89, 0xCF};
struct VehicleTable {
    uint8_t* storage;
    uint32_t stride, capacity, used, reserved;
    uint64_t pages, freeHead;
    const uint32_t* slots;
    uint32_t mask, pad;
};
using HandleFn = void(const uint8_t* entity, void* handle16, int mode); // mode 0: only looks it up
HandleFn* g_handle = nullptr;
using EntityFn = uint8_t*(const void* handle16);
using TagsFn = uint8_t*(uint32_t component);
using TagIndexFn = uint64_t(uint32_t, uint64_t, uint32_t, uint32_t);
EntityFn* g_entity = nullptr;
TagsFn* g_tags = nullptr;
TagIndexFn* g_tagIndex = nullptr;
uintptr_t g_base = 0;

// The words of a prompt. The game's own way to give one other words (what VISE's _SET_INTERACTION_PROMPT_TEXT also calls): a change is put in the prompt list's queue, under the game's lock.
constexpr uint64_t kSetWordsRva = 0x020F48D0, kNewRva = 0x04F97130, kStringRva = 0x001BD1F0, kQueueRva = 0x0186A560, kLockRva = 0x00004B40, kUnlockRva = 0x04D9DAB0;
constexpr uint64_t kWordsTableRva = 0x06625A50, kLockObjectRva = 0x0AAD44E0;
constexpr uint8_t kSetWordsStart[] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x38, 0x48, 0x89, 0xD3, 0xE8};
constexpr uint8_t kStringStart[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28};
constexpr uint8_t kQueueStart[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x4D, 0x85, 0xC0};
constexpr uint8_t kUnlockStart[] = {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75};
struct WordsChange { const void* table; uint8_t text[16]; };
static_assert(sizeof(WordsChange) == 0x18);
bool g_canWord = false;
const uint8_t* g_worded = nullptr; // the prompt that says OPEN because of this plugin

constexpr uint32_t kNotForBoot = 0xD21F1E31; // the tag; its name isn't known
constexpr uint32_t kModelKey = 0x60, kMenuFlags = 0x41A, kTagBits = 0x680;
constexpr uint8_t kOpenLoadSpace = 2;
constexpr uint32_t kStorageFlags = 0x419;
constexpr uint8_t kNoStorage = 0x80; // the game offers no STORAGE at such a model: used while the bike is closed
constexpr uint32_t kStorageClass = 0x138; // how many bags fit: read once, about a second after a vehicle appears. Bikes have none set, which gives 4
// The game's own storage classes and how many bags they hold (korpsicle, Real Garages VI).
struct Room { int bags; uint32_t kind; };
constexpr Room kRooms[] = {{2, 0x5A35C197}, {4, 0xEFFB6D24}, {6, 0xA53B57A1}, {8, 0x141D3563}, {10, 0xF8C87D86}};
int g_bags = BIKESTASH_BAGS; // the player's choice, see settings.h
uint32_t kSize = BIKESTASH_BAGS == 2 ? 0x5A35C197 : 0xF8C87D86; // set once, before anything reads it

constexpr uint64_t kIsBike = 0xDEDA33888CCE42E0, kIsBicycle = 0xD7CA5AE9D45F5198;
constexpr uint64_t kFirstCarried = 0xB0D3D66927F932D5; // the bag on the back counts
constexpr uint64_t kNotMotorbikes[] = {
    0x8EA8FC103C513F9A, // Eboost: electric, the game offers no storage on it
};

// Where the player has to stand, in metres from the middle of the bike. Kept a little longer than given, so that it doesn't flicker.
constexpr float kFrom = 0.7f, kTo = 2.4f, kSide = 0.9f;
constexpr float kOwnSide = 1.5f; // at an own bike the game shows LOADOUT from about 1.35 m to the side (measured): ours has to be there first
constexpr float kKeepFrom = 0.3f, kKeepTo = 3.0f, kKeepSide = 1.6f;
constexpr DWORD kEveryMs = 150;
constexpr DWORD kLookEveryMs = 500, kLookOnTheMoveMs = 2000, kAskAgainMs = 30000; // the game's whole list of vehicles is long: twice a second is enough, and less while driving

// Bags. Layout and calls as in BikeStash 0.8, tested there; the record layout is from Merge Da Bags (MIT, see CREDITS-AND-LICENCES.txt).
constexpr uint64_t kInventoryFromVehicle = 0xE4281958371DFEEC, kRoot = 0x3A4F8A203A40DC55, kGetItem = 0x3B546F7668FF1710, kGetChild = 0xD4C7C4BB3265B7A0;
constexpr uint64_t kMakeInventory = 0x3BA6786D32DAC86E; // a motorbike that never held anything has no storage yet: the game makes it with this call at a car
constexpr uint64_t kItemOnEntity = 0x55B7A478431ADA8F, kTransfer = 0x7145869C1D7EF209, kStorageTask = 0x485347F7F7732E64, kDeleteCarriable = 0x50E65678F2F24D49;
constexpr uint32_t kTrunkSlot = 0x23C538BE, kFirstPlace = 0x4161789E;
constexpr uint32_t kButtonX = 0xE3BF959B; // INPUT_CONTEXT_X
constexpr uint32_t kButtonY = 0xD51B784F; // INPUT_CONTEXT_Y
constexpr uint32_t kOpenLabel = 0x6CE078BD; // the text "Open"
constexpr uint32_t kStowBag = 0x4633C228, kOpenClose = 0x3491773F; // the prompts
constexpr float kClosesAtSpeed = 4.0f; // metres a second: riding off closes the storage, as a car's boot closes
constexpr uint64_t kPromptsRva = 0x0A9B3E18; // the game's prompt list: active count +BF4, array +BF8, a prompt's number +24
constexpr DWORD kBagMovesMs = 900, kAnswerMs = 3000;

struct Guid {
    uint32_t w[4]{};
    bool valid() const { return w[0] | w[1] | w[2] | w[3]; }
    bool operator==(const Guid& o) const { return std::memcmp(w, o.w, sizeof w) == 0; }
};
struct alignas(16) Item {
    Guid guid;
    uint32_t item;
    uint32_t parent[4];
    uint32_t slot;
    uint32_t between[4];
    uint32_t children;
    uint8_t rest[256 - 0x3C];
};
static_assert(offsetof(Item, slot) == 0x24 && offsetof(Item, children) == 0x38);

struct Given { // what was changed, to put it back
    Vehicle bike{};
    uint8_t* info = nullptr;
    uint32_t tagWord = 0, tagBit = 0; // 0: the bike had the tag already
    bool flag = false, closed = false;
} g_given;

Vehicle g_open[16]; // the bikes whose storage is open. The game can't keep this for a bike: it has no lid
int g_openNext = 0;

struct Sized { uint8_t* info; uint32_t was; }; // models whose size was set
Sized g_sized[32];
int g_sizedCount = 0;

void say(const char* text) {
    char line[200];
    std::snprintf(line, sizeof line, "[BikeStash] %s", text);
    logLine(line);
#ifdef BIKESTASH_TRACE // trial builds: ViceHook's log drops lines that come close together
    char path[MAX_PATH]{};
    HMODULE me = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<const char*>(&say), &me);
    GetModuleFileNameA(me, path, MAX_PATH - 20);
    if (char* end = std::strrchr(path, '\\')) strcpy_s(end + 1, 20, "BikeStash-trace.txt");
    if (FILE* f = _fsopen(path, "a", _SH_DENYNO)) {
        std::fprintf(f, "%lu %s\n", GetTickCount(), text);
        std::fclose(f);
    }
#endif
}

bool matches(uintptr_t at, const uint8_t* bytes, size_t n) { return std::memcmp(reinterpret_cast<const void*>(at), bytes, n) == 0; }
uint64_t at64(const uint8_t* p, uint32_t offset) { return *reinterpret_cast<const volatile uint64_t*>(p + offset); }
uint32_t at32(const uint8_t* p, uint32_t offset) { return *reinterpret_cast<const volatile uint32_t*>(p + offset); }

bool resolve() {
    const auto base = reinterpret_cast<uintptr_t>(getGameBase());
    if (!base) return false;
    __try {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) return false;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp != kGameBuild) return false;
        if (!matches(base + kEntityRva, kEntityStart, sizeof kEntityStart) || !matches(base + kTagsRva, kTagsStart, sizeof kTagsStart)
            || !matches(base + kTagIndexRva, kTagIndexStart, sizeof kTagIndexStart)) return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    __try {
        g_canWord = matches(base + kSetWordsRva, kSetWordsStart, sizeof kSetWordsStart) && matches(base + kStringRva, kStringStart, sizeof kStringStart)
            && matches(base + kQueueRva, kQueueStart, sizeof kQueueStart) && matches(base + kUnlockRva, kUnlockStart, sizeof kUnlockStart);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_canWord = false;
    }
    __try {
        if (matches(base + kHandleRva, kHandleStart, sizeof kHandleStart)) g_handle = reinterpret_cast<HandleFn*>(base + kHandleRva);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_handle = nullptr;
    }
    g_base = base;
    g_entity = reinterpret_cast<EntityFn*>(base + kEntityRva);
    g_tags = reinterpret_cast<TagsFn*>(base + kTagsRva);
    g_tagIndex = reinterpret_cast<TagIndexFn*>(base + kTagIndexRva);
    return true;
}

// The game's own record of a vehicle, or null when it is gone. Only inside __try.
uint8_t* recordOf(const Vehicle& v) {
    alignas(16) uint8_t handle[16];
    std::memcpy(handle, &v, sizeof handle);
    uint8_t* e = g_entity(handle);
    return e && e[0x30] == 2 ? e : nullptr; // 2: a vehicle
}

uint8_t* infoOf(uint8_t* e) { return reinterpret_cast<uint8_t*>(at64(e, 0x20)); }

uint32_t* tagWords(uint8_t* e) {
    uint8_t* own = g_tags(at32(e, 0x9C));
    return own ? reinterpret_cast<uint32_t*>(own + kTagBits) : nullptr;
}

// The place of the tag in every vehicle's tags, or -1.
int tagPlace() {
    const auto* registry = reinterpret_cast<const uint8_t*>(at64(reinterpret_cast<const uint8_t*>(g_base), static_cast<uint32_t>(kTagRegistryRva)));
    const auto* list = registry ? reinterpret_cast<const uint8_t*>(at64(registry, 0x10)) : nullptr;
    if (!list) return -1;
    const auto i = static_cast<uint32_t>(g_tagIndex(at32(list, 0x14), at64(list, 0x18), at32(registry, 0x3C), kNotForBoot));
    return i <= 4096 ? static_cast<int>(i) : -1;
}

const uint8_t* promptList() { return reinterpret_cast<const uint8_t*>(at64(reinterpret_cast<const uint8_t*>(g_base), static_cast<uint32_t>(kPromptsRva))); }

bool stillThere(const uint8_t* prompt) { // the game's list of prompts, shown or not
    const uint8_t* prompts = promptList();
    if (!prompts) return false;
    for (uint32_t i = 0, n = std::min(at32(prompts, 0xAC), 200u); i < n; ++i)
        if (reinterpret_cast<const uint8_t*>(at64(prompts, 0xB0 + i * 8)) == prompt) return at32(prompt, 0x24) == kOpenClose;
    return false;
}

void queueWords(const uint8_t* prompt, const char* text) {
    auto* lock = reinterpret_cast<void*>(g_base + kLockObjectRva);
    reinterpret_cast<void (*)(void*)>(g_base + kLockRva)(lock);
    __try {
        if (auto* change = reinterpret_cast<WordsChange* (*)(size_t)>(g_base + kNewRva)(sizeof(WordsChange))) {
            change->table = reinterpret_cast<const void*>(g_base + kWordsTableRva);
            reinterpret_cast<void (*)(void*, const char*, int)>(g_base + kStringRva)(change->text, text, static_cast<int>(std::strlen(text)));
            reinterpret_cast<void (*)(const void*, const uint8_t*, WordsChange*)>(g_base + kQueueRva)(promptList(), prompt, change);
        }
    } __finally {
        reinterpret_cast<void (*)(void*)>(g_base + kUnlockRva)(lock);
    }
}

// The game's own word for it, in the player's language: the text a car's closed boot has on this button.
const char* openWord() {
    static char word[64];
    const int n = textLabelGet(kOpenLabel, word, sizeof word);
    if (n < 1 || n >= static_cast<int>(sizeof word)) std::memcpy(word, "OPEN", 5);
    static bool told = false;
    if (!told) say(n < 1 || n >= static_cast<int>(sizeof word) ? "the game's word for OPEN wasn't found: English" : "the game's own word for OPEN is used");
    told = true;
    return word;
}

// The game writes CLOSE on a bike in any case, for it has no lid. While it is closed the button says OPEN; cars use the same prompt, so its own words come back at once.
void sayOpen(const uint8_t* prompt) {
    if (!g_canWord || g_worded || !prompt) return;
    __try {
        if (!stillThere(prompt)) return;
        queueWords(prompt, openWord());
        g_worded = prompt;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_canWord = false;
        say("the button's words can't be changed");
    }
}

void ownWords() {
    if (!g_worded) return;
    const uint8_t* prompt = g_worded;
    g_worded = nullptr;
    __try {
        if (stillThere(prompt)) queueWords(prompt, "");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_canWord = false;
    }
}

void linkBack();
void numberBack();
void noteNow();

void lendBack() {
    ownWords();
    if (!g_given.info) return;
    const Given was = g_given;
    g_given = {};
    __try {
        if (was.flag) was.info[kMenuFlags] &= static_cast<uint8_t>(~kOpenLoadSpace);
        if (was.closed) was.info[kStorageFlags] &= static_cast<uint8_t>(~kNoStorage);
        uint8_t* e = recordOf(was.bike);
        if (!e || infoOf(e) != was.info) return;
        if (was.tagBit)
            if (uint32_t* words = tagWords(e)) words[was.tagWord] &= ~was.tagBit;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        say("putting a bike's values back failed");
    }
}

void putBack() {
    linkBack();
    lendBack();
}

bool same(const Vehicle& a, const Vehicle& b) { return std::memcmp(&a, &b, sizeof a) == 0; }

bool isOpen(const Vehicle& bike) {
    return std::any_of(std::begin(g_open), std::end(g_open), [&bike](const Vehicle& v) { return v.valid() && same(v, bike); });
}

void setOpen(const Vehicle& bike, bool open) {
    if (open == isOpen(bike)) return;
    if (open) {
        g_open[g_openNext] = bike;
        g_openNext = (g_openNext + 1) % static_cast<int>(std::size(g_open));
        return;
    }
    for (Vehicle& v : g_open)
        if (v.valid() && same(v, bike)) v = {};
}

bool give(const Vehicle& bike) {
    __try {
        uint8_t* e = recordOf(bike);
        uint8_t* info = e ? infoOf(e) : nullptr;
        uint32_t* words = e ? tagWords(e) : nullptr;
        const int place = tagPlace();
        if (!info || !words || place < 0) return false;
        const uint32_t word = static_cast<uint32_t>(place) >> 5, bit = 1u << (place & 31);
        g_given.bike = bike;
        g_given.flag = !(info[kMenuFlags] & kOpenLoadSpace);
        g_given.closed = !isOpen(bike) && !(info[kStorageFlags] & kNoStorage);
        g_given.tagWord = word;
        g_given.tagBit = words[word] & bit ? 0 : bit;
        g_given.info = info;
        info[kMenuFlags] |= kOpenLoadSpace;
        if (g_given.closed) info[kStorageFlags] |= kNoStorage;
        words[word] |= bit;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

uint64_t modelOf(const Vehicle& v) {
    __try {
        uint8_t* e = recordOf(v);
        uint8_t* info = e ? infoOf(e) : nullptr;
        return info ? at64(info, kModelKey) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

bool isMotorbike(uint64_t model) { // 64 bits here; the SDK's own wrappers take 32
    // The game is asked once per model: there can be hundreds of vehicles around, and every question takes time. A "no" is asked again after a while.
    struct Kind { bool bike; DWORD asked; };
    static std::unordered_map<uint64_t, Kind> kinds;
    if (!model || std::find(std::begin(kNotMotorbikes), std::end(kNotMotorbikes), model) != std::end(kNotMotorbikes)) return false;
    const DWORD now = GetTickCount();
    const auto known = kinds.find(model);
    if (known != kinds.end() && (known->second.bike || now - known->second.asked < kAskAgainMs)) return known->second.bike;
    const bool bike = vh::invoke<BOOL>(kIsBike, model) && !vh::invoke<BOOL>(kIsBicycle, model);
    kinds[model] = {bike, now};
    return bike;
}

bool isMotorbike(const Vehicle& v) { return isMotorbike(modelOf(v)); }

struct Place { float back, side; };

Place placeAt(const Vehicle& bike, const Vector3& me) {
    const Vector3 c = ENTITY::GET_ENTITY_COORDS(bike, TRUE);
    const float h = ENTITY::GET_ENTITY_HEADING(bike), dx = me.x - c.x, dy = me.y - c.y;
    if (std::fabs(me.z - c.z) > 1.8f) return {-99.0f, 0.0f};
    return {dx * std::sin(h) - dy * std::cos(h), dx * std::cos(h) + dy * std::sin(h)};
}

// Gives the model of every motorbike around its size, before the game makes the storage of the first one.
bool isSized(const uint8_t* info) { return std::any_of(g_sized, g_sized + g_sizedCount, [info](const Sized& m) { return m.info == info; }); }

void sizeOf(uint8_t* info) {
    if (g_sizedCount == static_cast<int>(std::size(g_sized)) || isSized(info)) return;
    __try {
        const uint32_t was = at32(info, kStorageClass);
        if (was != 0 && was != kSize) return; // the game or another mod gave it a size
        g_sized[g_sizedCount++] = {info, 0}; // kSize already: from the helper below, or from before a reload
        *reinterpret_cast<volatile uint32_t*>(info + kStorageClass) = kSize;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void keepSizes() { // every frame: the game can fill in its own data again while it loads
    int again = 0;
    __try {
        for (int i = 0; i < g_sizedCount; ++i)
            if (at32(g_sized[i].info, kStorageClass) == 0) {
                *reinterpret_cast<volatile uint32_t*>(g_sized[i].info + kStorageClass) = kSize;
                ++again;
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_sizedCount = 0;
    }
    if (again) say("the game had taken the size of bikes away: set again");
}

#ifdef BIKESTASH_TIME
void split(int step);
#define SPLIT(step) split(step)
#else
#define SPLIT(step)
#endif

// The motorbikes in the world. The game's whole list is read now and then; in between only these few are looked at.
Entity g_bikes[128];
int g_bikeCount = 0;

void sizeOfVehicle(const Vehicle& v) {
    uint8_t* info = nullptr;
    __try {
        uint8_t* e = recordOf(v);
        info = e ? infoOf(e) : nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    if (info) sizeOf(info);
}

// Only reads: the model of each vehicle in the game's table, and the handle of the motorbikes. ViceHook's own list copies the whole table first, which takes far longer.
int bikesInTable(Entity* out, int most) { // -1: the table isn't as expected
    if (!g_handle) return -1;
    __try {
        const auto* t = reinterpret_cast<const VehicleTable*>(at64(reinterpret_cast<const uint8_t*>(g_base), static_cast<uint32_t>(kVehiclesRva)));
        if (!t || !t->storage || !t->slots || !t->mask || t->stride < 0x40 || t->stride > 0x4000 || !t->capacity || t->capacity > 65536 || t->used > t->capacity) return -1;
        int n = 0;
        for (uint32_t i = 0; i < t->capacity && n < most; ++i) {
            if ((t->slots[i] & t->mask) != t->mask) continue; // a free place
            uint8_t* e = t->storage + static_cast<size_t>(i) * t->stride;
            const uint8_t* info = infoOf(e);
            if (!info || !isMotorbike(at64(info, kModelKey))) continue;
            alignas(16) uint64_t h[2] = {};
            g_handle(e, h, 0);
            Entity v{};
            std::memcpy(&v, h, sizeof h);
            if (v.valid() && recordOf(v) == e) out[n++] = v; // the handle must lead back to it
        }
        return n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

int bikesInList(Entity* out, int most) {
    static Entity all[700];
    const int in = std::min(worldGetAll(VH_WORLD_VEHICLES, all, 700), 700);
    int n = 0;
    for (int i = 0; i < in && n < most; ++i)
        if (isMotorbike(all[i])) out[n++] = all[i];
    return n;
}

void lookForBikes(DWORD every) {
    static DWORD last = 0;
    if (last && GetTickCount() - last < every) {
        g_bikeCount = static_cast<int>(std::remove_if(g_bikes, g_bikes + g_bikeCount, [](const Entity& v) { return modelOf(v) == 0; }) - g_bikes); // gone since
        return;
    }
    last = GetTickCount();
    SPLIT(0);
    static bool told = false;
    g_bikeCount = bikesInTable(g_bikes, static_cast<int>(std::size(g_bikes)));
    if (g_bikeCount < 0) {
        if (!told) say("the table of vehicles can't be read: using ViceHook's list");
        told = true;
        g_bikeCount = bikesInList(g_bikes, static_cast<int>(std::size(g_bikes)));
    }
    SPLIT(1);
    for (int i = 0; i < g_bikeCount; ++i) sizeOfVehicle(g_bikes[i]);
    SPLIT(2);
}

void sizesBack() {
    while (g_sizedCount > 0) {
        const Sized m = g_sized[--g_sizedCount];
        __try {
            if (at32(m.info, kStorageClass) == kSize) *reinterpret_cast<volatile uint32_t*>(m.info + kStorageClass) = m.was;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
}

#if 1 // show_bags
void sidesAway();
#endif

void endHelper();
void closeNotes();

void menusAway(); // menu.h
#include "sound.h"
#include "reach.h"

void itemsAway(); // items.h

void allBack() {
    itemsAway();
    soundAway();
    reachWanted(false);
    endHelper();
    menusAway();
#if 1 // show_bags
    sidesAway();
#endif
    numberBack();
    noteNow();
    closeNotes();
    putBack();
    sizesBack();
}

// The nearest motorbike the player stands behind. From the game's own list: GET_CLOSEST_VEHICLE can give a car beside it.
bool isOwn(const Vehicle& bike);

bool findBike(const Vector3& me, const Entity* all, int n, Vehicle& found) {
    float least = 99.0f;
    for (int i = 0; i < n; ++i) {
        const Vector3 c = ENTITY::GET_ENTITY_COORDS(all[i], TRUE);
        const float dx = c.x - me.x, dy = c.y - me.y, d = dx * dx + dy * dy;
        if (d > 8.0f || d >= least) continue;
        const Place p = placeAt(all[i], me);
        if (p.back < kFrom || p.back > kTo || std::fabs(p.side) > kOwnSide || !isMotorbike(all[i]) || (std::fabs(p.side) > kSide && !isOwn(all[i]))) continue;
        least = d;
        found = all[i];
    }
    return least < 99.0f;
}

bool readItem(int inventory, const Guid& guid, Item& out) {
    alignas(16) const Guid id = guid;
    return vh::invoke<bool>(kGetItem, inventory, &id, &out, false) && out.guid == guid;
}

bool findChild(int inventory, const Item& parent, uint32_t slot, Item& out) {
    alignas(16) const Guid from = parent.guid;
    for (uint32_t i = 0; i < std::min(parent.children, 64u); ++i)
        if (vh::invoke<bool>(kGetChild, inventory, &from, i, &out) && out.guid.valid() && out.slot == slot) return true;
    return false;
}

// Where this bike's bags are: under the bike in the player's own inventory when it is registered, else in the bike's own.
bool storeOf(const Vehicle& bike, int& inventory, Item& trunk) {
    alignas(16) int32_t where[4] = {};
    alignas(16) Guid own{};
    Item root{};
    vh::invoke<void>(kItemOnEntity, bike, where, &own);
    if (own.valid()) {
        inventory = where[0];
        return readItem(inventory, own, root) && findChild(inventory, root, kTrunkSlot, trunk);
    }
    inventory = vh::invoke<int>(kInventoryFromVehicle, bike);
    if (inventory == -1 || inventory == 0) return false;
    Item found{};
    vh::invoke<void>(kRoot, inventory, &found);
    return found.guid.valid() && readItem(inventory, found.guid, root) && findChild(inventory, root, kTrunkSlot, trunk);
}

#include "settings.h"
#include "additem.h"
#include "memory.h"
#ifdef BIKESTASH_TIME
#include "timing.h"
#define TIMED(name, what) { Timed timed_(name); what; }
#define FRAME_DONE() { frameDone(); benchOnce(); comparePrints(); compareLists(); }
#else
#define TIMED(name, what) what
#define FRAME_DONE()
#endif

#if 1 // show_bags
// show_bags: up to two of the bags in a motorbike hang on its sides. Copies of the game's bag, only to look at: never linked to a stored bag, so they can't be taken, sold or doubled.
constexpr uint64_t kBagModel = 0xCC8B2EC5037E818D;
constexpr uint64_t kDeleteEntity = 0x42E65B68B32C7387;
constexpr float kSeenM = 40.0f;
struct Hang { uint64_t model; float back, side, up, roll; }; // where the bags hang, metres from the bike's middle; roll: how far they lean out, degrees
constexpr Hang kHangs[] = {
    {0, -0.55f, 0.24f, 0.30f, 0.0f}, // any other motorbike
    {0xABC6A0AF403D7B74, -0.62f, 0.26f, 0.16f, 0.0f}, // Zombie
    {0x94A0AD092C470C9D, -0.58f, 0.27f, 0.17f, 0.0f}, // Avarus
    {0xA31EFFE428B7274C, -0.62f, 0.28f, 0.16f, 0.0f}, // Nightblade
    {0x036FE6FD0A3959A0, -0.55f, 0.27f, 0.20f, 0.0f}, // Pulse
    {0x64C00B97DCD65192, -0.52f, 0.20f, 0.19f, 0.0f}, // Aphid
    {0x5CC62112F58B4E42, 0.0f, 0.0f, 0.0f, 0.0f}, // Ragno: has a box of its own, no bags to see
    {0xA4E829B7E368EF47, 0.0f, 0.0f, 0.0f, 0.0f}, // Nimbe: the same
};
const Hang& hangOf(uint64_t model) {
    for (const Hang& h : kHangs)
        if (h.model == model) return h;
    return kHangs[0];
}
constexpr uint64_t kSetLookNumber = 0x95D8CC32BFAFCE0B; // (object, effect, value name, number): how flat a bag looks: 0 is full, 1 is empty
constexpr uint32_t kBagEffect = 770636509, kBagFill = 1812207888;
// With somebody on the back seat the bags hang a little further back and up, or they go through that person's legs.
constexpr float kTwoBack = -0.18f, kTwoSide = 0.04f, kTwoUp = 0.03f;
struct Sides { Vehicle bike{}; Object bags[2]{}; Guid items[2]{}; bool used = false, two = false; } g_sides[8];

void removeBag(Object& bag) {
    if (bag.valid() && ENTITY::DOES_ENTITY_EXIST(bag)) {
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(bag, TRUE, TRUE);
        alignas(16) uint8_t handle[32] = {};
        std::memcpy(handle, &bag, sizeof bag);
        vh::invoke<void>(kDeleteEntity, handle); // the wrapper can't take a pointer
    }
    bag = {};
}

void removeSides(Sides& s) {
    for (Object& bag : s.bags) removeBag(bag);
    s = {};
}

void hangBag(const Sides& s, uint32_t k) {
    const Hang& h = hangOf(modelOf(s.bike));
    const float side = h.side + (s.two ? kTwoSide : 0.0f);
    Vector3 where{}, turn{};
    where.x = k ? -side : side;
    where.y = h.back + (s.two ? kTwoBack : 0.0f);
    where.z = h.up + (s.two ? kTwoUp : 0.0f);
    turn.y = k ? -h.roll : h.roll;
    turn.z = 1.5707963f; // a quarter turn: this native takes radians (90.0f hung the bags 27 degrees askew)
    ENTITY::ATTACH_ENTITY_TO_ENTITY(s.bags[k], s.bike, 0, where, turn, FALSE, FALSE, FALSE, FALSE, 2);
}

// True: a bag was made, and that waits a few frames. The list of vehicles is old then: the caller starts its turn again.
bool showSides(const Vector3& me, const Entity* all, int n) {
    const auto inSight = [&me](const Entity& e) { const Vector3 c = ENTITY::GET_ENTITY_COORDS(e, TRUE); return std::hypot(c.x - me.x, c.y - me.y) < kSeenM; };
    for (Sides& s : g_sides)
        if (s.used && (!ENTITY::DOES_ENTITY_EXIST(s.bike) || !inSight(s.bike))) removeSides(s);
    for (int i = 0; i < n; ++i) {
        if (!inSight(all[i]) || !isMotorbike(all[i])) continue;
        if (hangOf(modelOf(all[i])).side == 0.0f) continue;
        int inventory = 0;
        Item trunk{};
        const uint32_t count = storeOf(all[i], inventory, trunk) ? trunk.children : 0;
        Sides* mine = nullptr;
        for (Sides& s : g_sides)
            if (s.used && std::memcmp(&s.bike, &all[i], sizeof(Vehicle)) == 0) mine = &s;
        for (Sides& s : g_sides)
            if (!mine && count && !s.used) (mine = &s)->bike = all[i], s.used = true;
        if (!mine) continue;
        const Entity behind = VEHICLE::GET_PED_IN_VEHICLE_SEAT(mine->bike, 0);
        const bool moved = behind.valid() != mine->two;
        mine->two = behind.valid();
        for (uint32_t k = 0; k < 2; ++k) {
            Object& bag = mine->bags[k];
            Item stored{};
            alignas(16) const Guid from = trunk.guid;
            const bool there = k < count && vh::invoke<bool>(kGetChild, inventory, &from, k, &stored) && stored.guid.valid();
            if (!there || !(stored.guid == mine->items[k])) removeBag(bag); // another bag has this place now
            if (!there) continue;
            if (bag.valid() && ENTITY::DOES_ENTITY_EXIST(bag)) {
                vh::invoke<void>(kSetLookNumber, bag, kBagEffect, kBagFill, 0.0f); // every time: the game sets a number of its own just after the bag is made
                if (moved) hangBag(*mine, k);
                continue;
            }
            Vector3 at = ENTITY::GET_ENTITY_COORDS(mine->bike, TRUE);
            at.z += 1.0f;
            if (!spawnObject(kBagModel, at, &bag)) return true;
            if (!ENTITY::DOES_ENTITY_EXIST(mine->bike)) {
                removeSides(*mine);
                return true;
            }
            mine->items[k] = stored.guid;
            ENTITY::SET_ENTITY_COLLISION(bag, FALSE, FALSE, FALSE);
            hangBag(*mine, k);
            return true;
        }
        if (!count) removeSides(*mine);
    }
    return false;
}
#endif

#if 1 // show_bags
void sidesAway() {
    for (Sides& s : g_sides) removeSides(s);
}
#endif

// A registered motorbike is linked to the player's list of vehicles, and the game then looks for its bags in that list, which is part of the save. While the player stands behind it
// the link is taken off, in memory only: the bags go in the bike itself, as in any other bike, and nothing is written to the save. See mindOwn for when it comes back.
constexpr uint64_t kLinkItem = 0x9B10D2F10DC7C11E; // (inventory, object, item)
struct Unlinked { Vehicle bike{}; int32_t inventory = 0; Guid item{}; bool on = false; } g_unlinked;
// When the plugin is unloaded while the link is off (a reload), the game can't be called any more: the link is kept in the process, and the next load puts it back.
constexpr char kLinkKept[] = "BIKESTASH_LINK";

void keepLink(const Unlinked* u) {
    char t[160];
    if (!u) return static_cast<void>(SetEnvironmentVariableA(kLinkKept, nullptr));
    uint64_t v[2];
    std::memcpy(v, &u->bike, sizeof v);
    std::snprintf(t, sizeof t, "%llx %llx %x %x %x %x %x", v[0], v[1], static_cast<uint32_t>(u->inventory), u->item.w[0], u->item.w[1], u->item.w[2], u->item.w[3]);
    SetEnvironmentVariableA(kLinkKept, t);
}

void keptLinkBack() {
    char t[160]{};
    if (!GetEnvironmentVariableA(kLinkKept, t, sizeof t)) return;
    keepLink(nullptr);
    uint64_t v[2];
    uint32_t inventory;
    alignas(16) Guid item{};
    if (sscanf_s(t, "%llx %llx %x %x %x %x %x", &v[0], &v[1], &inventory, &item.w[0], &item.w[1], &item.w[2], &item.w[3]) != 7) return;
    Vehicle bike{};
    std::memcpy(&bike, v, sizeof bike);
    if (!ENTITY::DOES_ENTITY_EXIST(bike)) return;
    vh::invoke<void>(kLinkItem, static_cast<int32_t>(inventory), bike, &item);
    say("own bike: link put back after a reload");
}

void linkBack() {
    if (!g_unlinked.on) return;
    g_unlinked.on = false;
    minding(false);
    g_ownNow = nullptr;
    if (!ENTITY::DOES_ENTITY_EXIST(g_unlinked.bike)) return;
    alignas(16) const Guid item = g_unlinked.item;
    vh::invoke<void>(kLinkItem, g_unlinked.inventory, g_unlinked.bike, &item);
    alignas(16) int32_t where[4] = {};
    alignas(16) Guid now{};
    vh::invoke<void>(kItemOnEntity, g_unlinked.bike, where, &now);
    say(now == item ? "own bike: link back" : "own bike: link NOT back");
    if (now == item) keepLink(nullptr); // not when the game can't be called any more
}

void unlink(const Vehicle& bike) {
    alignas(16) int32_t where[4] = {};
    alignas(16) Guid own{};
    vh::invoke<void>(kItemOnEntity, bike, where, &own);
    if (!own.valid()) return;
    g_unlinked = {bike, where[0], own, true};
    keepLink(&g_unlinked);
    ownBike(bike, own);
    alignas(16) const Guid none{};
    vh::invoke<void>(kLinkItem, -1, bike, &none);
    alignas(16) Guid now{};
    vh::invoke<void>(kItemOnEntity, bike, where, &now);
    say(now.valid() ? "own bike: the link stayed" : "own bike: link off");
}

// The fence also has to find the bags: it asks the bike itself only when the link is off. So an own bike with bags in it stays without its link while the player is around, also while riding. It comes back when the bike is empty, or well before the game puts a far bike away.
constexpr float kOwnNear = 15.0f, kOwnFar = 60.0f; // metres

bool ownHasBags() {
    const auto bags = g_notes.find(textOf(g_unlinked.item));
    return bags != g_notes.end() && !bags->second.empty();
}

bool isOwn(const Vehicle& bike) { // the player's registered bike, also while its link is off
    if (g_unlinked.on && same(g_unlinked.bike, bike)) return true;
    alignas(16) int32_t where[4] = {};
    alignas(16) Guid own{};
    vh::invoke<void>(kItemOnEntity, bike, where, &own);
    return own.valid();
}

float farFrom(const Vector3& me, const Vehicle& v) {
    const Vector3 c = ENTITY::GET_ENTITY_COORDS(v, TRUE);
    return std::hypot(c.x - me.x, c.y - me.y);
}

void makeStore(const Vehicle& bike) {
    const int inventory = vh::invoke<int>(kInventoryFromVehicle, bike);
    if (inventory == -1 || inventory == 0) vh::invoke<bool>(kMakeInventory, bike);
}

// Bags that were in the bike before it became the player's own (registered at the paint shop) are in no note yet. They are in the bike's own inventory, whatever its link says.
bool holdsBags(const Vehicle& bike) {
    const int inventory = vh::invoke<int>(kInventoryFromVehicle, bike);
    if (inventory == -1 || inventory == 0) return false;
    Item found{}, root{}, trunk{};
    vh::invoke<void>(kRoot, inventory, &found);
    std::vector<BagNote> bags;
    return found.guid.valid() && readItem(inventory, found.guid, root) && findChild(inventory, root, kTrunkSlot, trunk) && bagsIn(inventory, trunk, bags) && !bags.empty();
}

#include "parked.h"
HMODULE g_module = nullptr;
#include "items.h"
#include "menu.h"

constexpr float kRidesAtSpeed = 3.0f; // metres a second
constexpr uint64_t kSitsIn = 0x86DCF03D57F755E2;

// Inside a garage the game asks whether the bike is the player's: with the link off and another number it says "unregistered". Nobody sells to a fence there, so it is the player's again
// for as long as it is indoors. The bags stay in the bike itself and in the notes.
bool indoors(const Vehicle& bike) { return INTERIOR::GET_INTERIOR_FROM_ENTITY(bike) != 0; }

void mindOwn(const Vector3& me, const Entity* all, int n) { // when the player isn't behind a bike
    if (g_unlinked.on) {
        if (ENTITY::DOES_ENTITY_EXIST(g_unlinked.bike) && indoors(g_unlinked.bike)) {
            char t[100];
            std::snprintf(t, sizeof t, "own bike: indoors (%d), so it is the player's own again", INTERIOR::GET_INTERIOR_FROM_ENTITY(g_unlinked.bike));
            say(t);
            numberBack();
            linkBack();
            return;
        }
        if (ENTITY::DOES_ENTITY_EXIST(g_unlinked.bike) && ownHasBags() && farFrom(me, g_unlinked.bike) < kOwnFar) return;
        linkBack();
        return;
    }
    if (!g_decided) return;
    const Ped ped = PLAYER::PLAYER_PED_ID();
    for (int i = 0; i < n; ++i) {
        if (farFrom(me, all[i]) > kOwnNear || !isMotorbike(all[i]) || indoors(all[i])) continue;
        alignas(16) int32_t where[4] = {};
        alignas(16) Guid own{};
        vh::invoke<void>(kItemOnEntity, all[i], where, &own);
        if (!own.valid()) continue;
        const auto bags = g_notes.find(textOf(own));
        if (bags == g_notes.end() || bags->second.empty()) {
            if (!holdsBags(all[i])) continue;
            // Ridden: only once it moves, so that the shop is done with it.
            if (vh::invoke<bool>(kSitsIn, ped, all[i]) && ENTITY::GET_ENTITY_SPEED(all[i]) < kRidesAtSpeed) continue;
        }
        unlink(all[i]);
        makeStore(all[i]);
        return;
    }
}

// As the player gets on, the game looks up the bike's fixed number (a value it hangs on every vehicle) among the player's own vehicles. When it finds it, the fence never buys the bags in the bike.
// It looks again and again during the ride (measured), so the number is another one as long as the player sits on it. The fence goes on buying after the real one is back.
// It must be back BEFORE the player is off: with the other number still on it then, the bike stopped being the player's own. "Sits" ends 1.6 seconds before that. In memory only.
constexpr uint64_t kHasValue = 0xCB9B2320262E3240, kGetValue = 0x889D0264BB249D8D, kSetValue = 0xAD59F6F01770B280;
constexpr int32_t kNumberName = 0x45EEBD7D;
constexpr DWORD kSitsDownMs = 700, kNoteAfterMs = 2500;
constexpr char kNumberKept[] = "BIKESTASH_NUMBER"; // as kLinkKept: for a reload in those seconds
struct Renumbered { Vehicle bike{}; int32_t number = 0, other = 0; DWORD since = 0; bool sat = false, on = false; } g_number;

// Another one each time: the game remembers the last number it saw on a ridden vehicle, and a number it has already given to another vehicle doesn't sell.
int32_t otherNumber(int32_t real) {
    static uint64_t seed = GetTickCount64() ^ (static_cast<uint64_t>(GetCurrentProcessId()) << 32);
    int32_t other;
    do {
        uint64_t z = seed += 0x9E3779B97F4A7C15;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EB;
        other = static_cast<int32_t>(z >> 32);
    } while (other == real || other == 0 || other == -1);
    return other;
}

// The game notes the last vehicle ridden that isn't the player's, by its number, and puts it out again later. With the other number that would be a COPY of the player's own bike.
// So the model is taken out of that one note (measured: no copy then, and the fence still buys). The note is the working data of one of the game's scripts, in memory only.
// It is looked up again each time: the number this mod made up, a zero, the note's state and the bike's whole model, in that order. (The word before it differs per bike: 33A36A69 on the Enduro, 0 on the Sovereign.) The way to the scripts' memory: DarthPotato's gta6-mod-research.
constexpr uintptr_t kScriptMemoryRva = 0xABCE1E8;
constexpr size_t kScriptMemory = 1u << 24, kPiece = 1u << 12; // it has gaps, so page by page
constexpr uint32_t kNoteStates = 16; // measured: 2
constexpr int kNoteItems[] = {-132, 76}; // the bike's item number, from which the game can also get the model
constexpr int kPiecesAFrame = 256, kNoteTries = 5;
constexpr double kNoteMsAFrame = 1.0; // and never longer than this, where reading is slow
struct Note { int32_t number = 0; uint64_t model = 0; size_t at = 0; int tries = 0; DWORD next = 0; } g_note;

bool emptyNote(uintptr_t at) {
    __try {
        auto* w = reinterpret_cast<volatile uint32_t*>(at); // number, 0, state, model
        const uint64_t model = w[3] | static_cast<uint64_t>(w[4]) << 32;
        if (static_cast<int32_t>(w[0]) != g_note.number || w[1] != 0 || w[2] >= kNoteStates || !model || model != g_note.model) return false;
        auto* one = reinterpret_cast<volatile uint32_t*>(at + kNoteItems[0]);
        auto* two = reinterpret_cast<volatile uint32_t*>(at + kNoteItems[1]);
        const bool items = *one && *one == *two; // read first: nothing is written when a page isn't there
        w[3] = 0;
        w[4] = 0;
        if (items) *one = *two = 0;
        else say("own bike: the note's item number is not where it should be");
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void lookForNote(int pieces, double most) { // a piece of the memory each frame, so that the game doesn't stutter
    if (!g_note.number || GetTickCount() < g_note.next) return;
    alignas(16) static uint8_t piece[kPiece + 32];
    uintptr_t memory = 0;
    SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(g_base + kScriptMemoryRva), &memory, sizeof memory, &got) || !memory) {
        g_note.number = 0;
        return;
    }
    const int64_t until = ticksNow() + ticksOf(most);
    for (; pieces-- > 0 && g_note.at < kScriptMemory && ticksNow() < until; g_note.at += kPiece) {
        const auto* from = reinterpret_cast<const void*>(memory + g_note.at);
        size_t size = g_note.at + kPiece < kScriptMemory ? sizeof piece : kPiece;
        if (!ReadProcessMemory(GetCurrentProcess(), from, piece, size, &got) || got != size) { // the next page may be a gap
            size = kPiece;
            if (!ReadProcessMemory(GetCurrentProcess(), from, piece, size, &got) || got != size) continue;
        }
        for (size_t i = 0; i + 20 <= size && i < kPiece; i += 4) {
            if (static_cast<int32_t>(at32(piece + i, 0)) != g_note.number) continue;
            if (!emptyNote(memory + g_note.at + i)) continue;
            g_note.number = 0;
            return say("own bike: the game's note of it is emptied, so no copy");
        }
    }
    if (g_note.at < kScriptMemory) return;
    g_note.at = 0;
    g_note.next = GetTickCount() + 1000;
    if (++g_note.tries < kNoteTries) return;
    g_note.number = 0;
    say("own bike: the game's note of it was NOT found");
}

void noteNow() { // on unload: at once, all of it
    g_note.next = 0;
    g_note.at = 0;
    lookForNote(static_cast<int>(kScriptMemory / kPiece), 60000.0);
}

void numberBack() {
    if (!g_number.on) return;
    g_number.on = false;
    if (g_number.other && ENTITY::DOES_ENTITY_EXIST(g_number.bike)) g_note = {g_number.other, modelOf(g_number.bike), 0, 0, GetTickCount() + kNoteAfterMs};
    if (!ENTITY::DOES_ENTITY_EXIST(g_number.bike)) return;
    vh::invoke<bool>(kSetValue, g_number.bike, kNumberName, g_number.number);
    const bool back = vh::invoke<int32_t>(kGetValue, g_number.bike, kNumberName) == g_number.number;
    if (back) SetEnvironmentVariableA(kNumberKept, nullptr);
    say(back ? "own bike: number back" : "own bike: number NOT back");
}

void keptNumberBack() {
    char t[100]{};
    if (!GetEnvironmentVariableA(kNumberKept, t, sizeof t)) return;
    SetEnvironmentVariableA(kNumberKept, nullptr);
    uint64_t v[2];
    int32_t number = 0;
    if (sscanf_s(t, "%llx %llx %d", &v[0], &v[1], &number) != 3) return;
    std::memcpy(&g_number.bike, v, sizeof v);
    g_number.number = number;
    g_number.on = true;
    numberBack();
}

void lendNumber(const Vehicle bike) {
    if (!vh::invoke<bool>(kHasValue, bike, kNumberName)) return;
    g_number = {bike, vh::invoke<int32_t>(kGetValue, bike, kNumberName), 0, GetTickCount(), false, true};
    char t[100];
    uint64_t v[2];
    std::memcpy(v, &bike, sizeof v);
    std::snprintf(t, sizeof t, "%llx %llx %d", v[0], v[1], g_number.number);
    SetEnvironmentVariableA(kNumberKept, t);
    const int32_t other = g_number.other = otherNumber(g_number.number);
    vh::invoke<bool>(kSetValue, bike, kNumberName, other);
    std::snprintf(t, sizeof t, "own bike: other number while getting on (%d)", other);
    say(t);
}

void gettingOn() { // every frame
    const Ped ped = PLAYER::PLAYER_PED_ID();
    const Vehicle onto = ped.valid() ? PED::GET_VEHICLE_PED_IS_ENTERING(ped, FALSE) : Vehicle{};
    if (g_number.on) {
        const DWORD now = GetTickCount();
        const bool sits = ped.valid() && vh::invoke<bool>(kSitsIn, ped, g_number.bike);
        if (sits && !g_number.sat) {
            g_number.sat = true;
            g_number.since = now;
        } else if (!sits && !g_number.sat && onto.valid() && same(onto, g_number.bike)) {
            g_number.since = now; // still getting on
        } else if (g_number.sat ? !sits : now - g_number.since > kSitsDownMs) {
            numberBack();
        }
        return;
    }
    // Only as she gets on: changed in the middle of a ride the game doesn't see it (measured), also not when she is put on the same seat again.
    if (!g_unlinked.on || !onto.valid() || !same(onto, g_unlinked.bike)) return;
    // An empty bike has nothing to sell: it stays the player's own, or the map and the game show it as a stranger's for the whole ride.
    if (ownHasBags() || holdsBags(onto)) lendNumber(onto);
    else linkBack();
}

// The size is read the moment a bike appears, and the player's own bikes appear with the save. So the game's motorbikes get theirs while the game is still loading.
// This is the game's own "data of this model" (it only reads; found through its own check whether a model is a bike).
constexpr uintptr_t kModelRva = 0xBF810;
constexpr uint8_t kModelStart[] = {0x56,0x57,0x55,0x53,0x48,0x85,0xC9,0x74,0x4B,0x44,0x8B,0x15,0xB4,0x64};
constexpr uint64_t kMotorbikes[] = {
    0x502184DCCEADEC47, 0x10D323D555AC74DB, 0xBBE573F0B7DA49A8, 0xABC6A0AF403D7B74,
    0x94A0AD092C470C9D, 0x87B6C9B709DD0B2F, 0xC63881012176A9D4, 0x0664E3ECEF2012C2,
    0x3E6C5CF47EB6609D, 0xC7F646CD87F9A2F4, 0x303FCE14BF767611, 0x736D06980A834213,
    0xA31EFFE428B7274C, 0x036FE6FD0A3959A0, 0x5CC62112F58B4E42, 0xA4E829B7E368EF47,
    0x074C429DDE950BC5, 0x9E726DFFC8D22DEC, 0x64C00B97DCD65192,
};

uint8_t* modelData(uint64_t key) { // null: not known (yet). Only inside __try
    auto* info = reinterpret_cast<uint8_t* (*)(uint64_t, void*, void*)>(g_base + kModelRva)(key, nullptr, nullptr);
    return info && (info[0x99] & 7) == 5 ? info : nullptr; // 5: a vehicle
}

// A plugin's script gets its first turn when the world is there already, and by then the bikes near the player have their storage (measured: 14 seconds after the plugin is loaded).
// So a helper sets the sizes while the game loads. It ends at the script's first turn. The function it calls only reads a table.
HANDLE g_helper = nullptr;
volatile LONG g_helperEnds = 0;

DWORD WINAPI sizesWhileLoading(void*) {
    for (int i = 0; i < 12000 && !g_helperEnds; ++i) {
        Sleep(25);
        const auto base = reinterpret_cast<uintptr_t>(getGameBase());
        if (!base) continue;
        __try {
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
            if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp != kGameBuild || !matches(base + kModelRva, kModelStart, sizeof kModelStart)) return 0;
            g_base = base;
            for (const uint64_t key : kMotorbikes)
                if (uint8_t* info = modelData(key))
                    if (at32(info, kStorageClass) == 0) *reinterpret_cast<volatile uint32_t*>(info + kStorageClass) = kSize;
        } __except (EXCEPTION_EXECUTE_HANDLER) { // the game was busy with it: again in a moment
        }
    }
    return 0;
}

void endHelper() {
    if (!g_helper) return;
    InterlockedExchange(&g_helperEnds, 1);
    WaitForSingleObject(g_helper, 2000);
    CloseHandle(g_helper);
    g_helper = nullptr;
}

void setSizesEarly() {
    static bool done = false;
    if (done || !g_canWord) return; // the lock's functions were checked with the words
    if (!matches(g_base + kModelRva, kModelStart, sizeof kModelStart)) {
        done = true;
        return say("the size of bikes is set later than it should be");
    }
    int found = 0;
    for (const uint64_t key : kMotorbikes) {
        uint8_t* info = nullptr;
        auto* lock = reinterpret_cast<void*>(g_base + kLockObjectRva);
        __try {
            reinterpret_cast<void (*)(void*)>(g_base + kLockRva)(lock);
            __try {
                info = modelData(key);
            } __finally {
                reinterpret_cast<void (*)(void*)>(g_base + kUnlockRva)(lock);
            }
            if (!info) continue;
            ++found;
            sizeOf(info);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            done = true;
            return say("a bike's size couldn't be set early");
        }
    }
    if (found < static_cast<int>(std::size(kMotorbikes))) return; // not all known yet: again next time
    done = true;
    char t[80];
    std::snprintf(t, sizeof t, "the size of %d motorbikes is set", found);
    say(t);
}

// Behind a bike: its prompts are ours from now on. FALSE: no bike there.
bool takeBike(const Vector3& me, const Entity* all, int n) {
    Vehicle bike{};
    if (!findBike(me, all, n, bike) || !give(bike)) return false;
    if (g_unlinked.on && !same(g_unlinked.bike, bike)) linkBack();
    unlink(bike);
#ifdef BIKESTASH_TRACE
    char t[100];
    std::snprintf(t, sizeof t, "size mark %08X, model data known: %d", at32(g_given.info, kStorageClass), isSized(g_given.info));
    say(t);
#endif
    makeStore(bike);
    return true;
}

// The game itself offers LOADOUT at an own bike. Waiting for the next step() let it flash, so on foot this looks every frame, at the bikes already known.
void takeAtOnce() {
    if (g_given.info || g_bikeCount <= 0) return;
    const Ped ped = PLAYER::PLAYER_PED_ID();
    if (!ped.valid() || PED::IS_PED_IN_ANY_VEHICLE(ped, FALSE, FALSE, FALSE) || PED::GET_VEHICLE_PED_IS_ENTERING(ped, FALSE).valid()) return;
    takeBike(ENTITY::GET_ENTITY_COORDS(ped, TRUE), g_bikes, g_bikeCount);
}

void step() {
    setSizesEarly();
    const Ped ped = PLAYER::PLAYER_PED_ID();
    const bool sits = ped.valid() && PED::IS_PED_IN_ANY_VEHICLE(ped, FALSE, FALSE, FALSE);
    bool moves = false;
    if (sits) {
        const Vehicle ridden = PED::GET_VEHICLE_PED_IS_USING(ped, FALSE);
        moves = ridden.valid() && ENTITY::GET_ENTITY_SPEED(ridden) > kClosesAtSpeed;
        if (moves) setOpen(ridden, false);
    }
    lookForBikes(moves ? kLookOnTheMoveMs : kLookEveryMs);
    const Entity* all = g_bikes;
    const int n = g_bikeCount;
#if 1 // show_bags
    static int turn = 0;
    if (g_showBags && ++turn % 4 == 0 && showSides(ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE), all, n)) return;
#endif
    if (!ped.valid() || sits || PED::GET_VEHICLE_PED_IS_ENTERING(ped, FALSE).valid()) {
        lendBack();
        if (ped.valid()) mindOwn(ENTITY::GET_ENTITY_COORDS(ped, TRUE), all, n);
        return;
    }
    const Vector3 me = ENTITY::GET_ENTITY_COORDS(ped, TRUE);
    if (g_given.info) {
        const Place p = ENTITY::DOES_ENTITY_EXIST(g_given.bike) ? placeAt(g_given.bike, me) : Place{-99.0f, 0.0f};
        if (p.back >= kKeepFrom && p.back <= kKeepTo && std::fabs(p.side) <= kKeepSide) return;
        lendBack();
    }
    if (!takeBike(me, all, n)) mindOwn(me, all, n);
}

const uint8_t* offered(uint32_t prompt) {
    __try {
        const auto* prompts = reinterpret_cast<const uint8_t*>(at64(reinterpret_cast<const uint8_t*>(g_base), static_cast<uint32_t>(kPromptsRva)));
        if (!prompts) return nullptr;
        const auto* list = reinterpret_cast<const uint8_t*>(at64(prompts, 0xBF8));
        for (uint32_t i = 0, n = std::min(at32(prompts, 0xBF4), 64u); list && i < n; ++i) {
            const auto* p = reinterpret_cast<const uint8_t*>(at64(list, i * 8));
            if (p && at32(p, 0x24) == prompt) return p;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return nullptr;
}

#ifdef BIKESTASH_TRACE
void traceLoadout() { // each time LOADOUT comes or goes: how long, where the player stands, whether the bike is ours
    static bool was = false;
    static DWORD since = 0;
    const bool now = offered(0xE7298C29) != nullptr;
    if (now == was) return;
    const Vector3 me = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE);
    float least = 99.0f;
    Place at{};
    for (int i = 0; i < g_bikeCount; ++i)
        if (const float d = farFrom(me, g_bikes[i]); d < least) least = d, at = placeAt(g_bikes[i], me);
    char t[160];
    std::snprintf(t, sizeof t, "LOADOUT %s after %lu ms, back %.2f side %.2f, ours %d, open %d", now ? "on" : "off", GetTickCount() - since, at.back, at.side, g_given.info != nullptr, g_given.info && isOpen(g_given.bike));
    say(t);
    was = now;
    since = GetTickCount();
}
#endif

// STOW BAG on an empty motorbike: the game's own storage task and the game's own inventory, in the order the game uses at a car.
void stow() {
    const Vehicle bike = g_given.bike;
    const Ped ped = PLAYER::PLAYER_PED_ID();
    const Entity bag = vh::invoke<Entity>(kFirstCarried, ped);
    int inventory = 0;
    Item trunk{};
    alignas(16) int32_t from[4] = {};
    alignas(16) Guid item{};
    if (!bag.valid()) return;
    bool ready = storeOf(bike, inventory, trunk);
    for (int i = 0; i < 30 && !ready; ++i) { // a storage made a moment ago takes a little while
        WAIT(50);
        ready = ENTITY::DOES_ENTITY_EXIST(bike) && storeOf(bike, inventory, trunk);
    }
    if (!ready) return say("this bike has no storage yet: not stowed");
    if (trunk.children != 0) return;
    vh::invoke<void>(kItemOnEntity, bag, from, &item);
    Item record{};
    if (!item.valid() || !readItem(from[0], item, record)) return say("the bag on the character has no item: not stowed");

    alignas(16) uint8_t task[0x100] = {};
    const uint32_t kind = 3, forBike = 2;
    std::memcpy(task + 0x04, &kind, sizeof kind);
    std::memcpy(task + 0x10, &bike, sizeof bike);
    std::memcpy(task + 0x34, &forBike, sizeof forBike);
    if (!vh::invoke<bool>(kStorageTask, ped, task)) say("the game refused its own movement");
    bagSound(); // the game starts its sound a frame or two after its movement
    for (const DWORD start = GetTickCount(); GetTickCount() - start < kBagMovesMs;) {
        WAIT(0);
        soundTurn();
    }

    if (!ENTITY::DOES_ENTITY_EXIST(bike) || !ENTITY::DOES_ENTITY_EXIST(bag) || !storeOf(bike, inventory, trunk) || trunk.children != 0) return;
    alignas(16) uint8_t answer[32] = {};
    alignas(16) const Guid to = trunk.guid;
    vh::invoke<bool>(kTransfer, from[0], inventory, &item, int64_t{1}, &to, kFirstPlace, answer);
    for (DWORD waited = 0; waited < kAnswerMs; waited += 50) { // its answer proves nothing: look
        WAIT(50);
        if (!storeOf(bike, inventory, trunk) || trunk.children == 0) continue;
        if (!ENTITY::DOES_ENTITY_EXIST(bag)) return;
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(bag, TRUE, TRUE);
        ENTITY::SET_ENTITY_VISIBLE(bag, FALSE);
        alignas(16) uint8_t handle[32] = {};
        std::memcpy(handle, &bag, sizeof bag);
        vh::invoke<void>(kDeleteCarriable, handle);
        return;
    }
    say("the game didn't stow the bag");
}


void scriptMain() {
    endHelper();
    makeMenus();
    readNotes(g_module);
    char line[120];
    std::snprintf(line, sizeof line, "loaded, version %s, %d bags", kVersion, g_bags);
    say(line);
    if (g_tenKept) {
        say("the settings file said 2 bags, but a bike of yours is noted with more: room for 10 stays on");
        showNotification("BikeStash: room for 10 bags stays on, because one of your bikes holds more than 2.");
    }
    if (!resolve()) say("this isn't game build 1.0.2.1: bikes stay as they are");
    if (g_entity) keptLinkBack();
    if (g_entity) keptNumberBack();
    if (g_entity) keptParkedBack();
    if (g_entity && g_itemsWheel) makeItemsHook(); // now, while the game loads: it takes about 30 ms, a hitch when it came with the first opening
    if (g_entity) setSizesEarly();
    DWORD stowSeen = 0, lidSeen = 0;
    for (;;) {
        if (g_entity) {
            TIMED("step", step());
            TIMED("minding", minding(true));
            TIMED("parked", keepParked());
        }
        for (const DWORD until = GetTickCount() + kEveryMs; GetTickCount() < until;) {
            WAIT(0);
            FRAME_DONE();
            TIMED("menus", watchMenus());
            TIMED("sound", soundTurn());
            if (g_entity) TIMED("sizes", keepSizes());
            if (g_entity) TIMED("walk", walk());
            if (g_entity) TIMED("gettingOn", gettingOn());
            if (g_entity) TIMED("note", lookForNote(kPiecesAFrame, kNoteMsAFrame));
#ifdef BIKESTASH_TRACE // the old timing for a comparison: old_take = 1 in the settings file
            static const bool oldTake = GetPrivateProfileIntW(L"BikeStash", L"old_take", 0, g_ini) != 0;
            if (g_entity && !oldTake) takeAtOnce();
            traceLoadout();
#else
            if (g_entity) TIMED("take", takeAtOnce());
#endif
            TIMED("reach", reachWanted(g_given.info != nullptr));
            const bool atOwn = g_given.info && g_unlinked.on && g_unlinked.bike == g_given.bike;
            TIMED("items", itemsTurn(atOwn && ENTITY::DOES_ENTITY_EXIST(g_given.bike) && isOpen(g_given.bike), atOwn ? modelOf(g_given.bike) : 0));
            if (!g_given.info) continue;
            if (offered(kStowBag)) stowSeen = GetTickCount(); // the press itself takes the prompt away
            if (const uint8_t* lid = offered(kOpenClose)) {
                lidSeen = GetTickCount();
                if (g_given.closed) sayOpen(lid);
            }
            if (lidSeen && GetTickCount() - lidSeen < 100 && PAD::IS_CONTROL_JUST_PRESSED(0, kButtonY)) {
                const Vehicle bike = g_given.bike;
                reach();
                setOpen(bike, !isOpen(bike));
                lendBack();
                give(bike);
                lidSeen = 0;
                continue;
            }
            if (stowSeen && GetTickCount() - stowSeen < 100 && PAD::IS_CONTROL_JUST_PRESSED(0, kButtonX)) {
                stow();
                break;
            }
        }
    }
}

}  // namespace

// Only VISE calls this, when the mod is in its plugins folder and ViceHook isn't there. The rest of the mod works the same way in both.
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    if (!host || !info || host->abi_major != 1) return VISE_ERR_ABI_MISMATCH;
    g_viseHost = host;
    info->size = sizeof *info;
    info->abi_major = 1;
    info->abi_minor = 6;
    info->name = {"BikeStash", 9};
    info->version = {kVersion, sizeof kVersion - 1};
    info->author = {"BikeStash", 9};
    return VISE_OK;
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        readSettings(module);
        g_helper = CreateThread(nullptr, 0, sizesWhileLoading, nullptr, 0, nullptr);
        scriptRegister(module, scriptMain);
        unloadHandlerRegister(module, allBack);
    } else if (reason == DLL_PROCESS_DETACH) {
        scriptUnregister(module);
    }
    return TRUE;
}
