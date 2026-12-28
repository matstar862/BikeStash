// Remembers the bags in the player's own motorbikes, in BikeStash-bags.txt beside the plugin. Nothing goes in the save.
// The game forgets those bags when the bike is put away or a save is loaded. Which bags belong to the loaded save? Every stow and take changes the player's own
// inventory, and that comes back exactly the same from a save (measured: 2,292 items, same ids and numbers). So the file holds "fingerprint of the inventory -> bags in the bikes".
// A stolen bag that goes in the bike can leave the inventory as it was before, so every line also has the game's own date and time: only lines from before the loaded moment count,
// the latest of them. Nothing in the file for this moment: no bags. Rather a bag lost than a bag twice.
// Included inside plugin.cpp's namespace, after storeOf.
#pragma once

struct Loot { uint32_t item; int64_t quantity; };
struct BagNote { uint32_t slot, type; std::string id; std::vector<Loot> loot; };
using Notes = std::map<std::string, std::vector<BagNote>>; // the bike's item id -> its bags

constexpr uint32_t kPlaces[] = {0x4161789E, 0x334BDC73, 0x56FC23D3, 0x487186BE, 0x7A26EA28, 0x69D54985, 0x0082F6E2, 0xF2B8DB4E, 0xA4F5BFC9, 0xB566E0AB};
constexpr uint32_t kLootSlot = 0xE2F17C38;
constexpr uint64_t kInventoryFromPed = 0x5C09919CEC2DCB5D, kIsDead = 0x18AFB44582A4E077, kLoadingScreen = 0x6F9A64F38E2B40A7;
constexpr int kMostItems = 20000;
constexpr double kWalkMsAFrame = 0.15; // never more of a frame than this, however much the player owns
constexpr DWORD kWalkEveryMs = 1500, kDecideMs = 12000;
constexpr size_t kMostLines = 20000;

Notes g_notes;                                  // the bags in the player's own bikes, now
bool g_decided = false;                         // whether it is known which moment the loaded game comes from
std::wstring g_noteFile;                        // wide: the user name in it can have any letters
struct Moment { int64_t clock; int line; };
std::unordered_map<uint64_t, std::vector<Moment>> g_prints; // fingerprint -> since when in the game, and the number of the bags' line
std::unordered_map<std::string, int> g_lineOf;  // the bags' line -> its number
std::vector<std::string> g_lines;
std::vector<uint64_t> g_carried;                 // every item the player has, from the last whole walk, in order (idOf)
FILE* g_noteOut = nullptr;                      // the file, open for adding

int64_t quantityOf(const Item& i) { int64_t q; std::memcpy(&q, reinterpret_cast<const uint8_t*>(&i) + 0x30, sizeof q); return q; }

std::string textOf(const Guid& g) {
    char t[40];
    std::snprintf(t, sizeof t, "%08X%08X%08X%08X", g.w[0], g.w[1], g.w[2], g.w[3]);
    return t;
}

uint64_t mix(uint64_t h) {
    h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ull;
    h = (h ^ (h >> 27)) * 0x94D049BB133111EBull;
    return h ^ (h >> 31);
}

uint64_t idOf(const Guid& g) {
    uint64_t h = 0;
    for (const uint32_t w : g.w) h = mix(h + w + 1);
    return h;
}

bool carries(const std::string& id) { // an id as textOf writes it
    Guid g{};
    if (sscanf_s(id.c_str(), "%8X%8X%8X%8X", &g.w[0], &g.w[1], &g.w[2], &g.w[3]) != 4) return false;
    return std::binary_search(g_carried.begin(), g_carried.end(), idOf(g));
}

int64_t gameClock() { // seconds in the game's own calendar; only used to compare
    const int64_t days = (CLOCK::GET_CLOCK_YEAR() * 12ll + CLOCK::GET_CLOCK_MONTH()) * 31 + CLOCK::GET_CLOCK_DAY_OF_MONTH();
    return ((days * 24 + CLOCK::GET_CLOCK_HOURS()) * 60 + CLOCK::GET_CLOCK_MINUTES()) * 60 + CLOCK::GET_CLOCK_SECONDS();
}

const Moment* momentOf(uint64_t print, int64_t clock) { // the latest line of this fingerprint that isn't from after CLOCK
    const auto known = g_prints.find(print);
    if (known == g_prints.end()) return nullptr;
    const Moment* best = nullptr;
    for (const Moment& m : known->second)
        if (m.clock <= clock && (!best || m.clock >= best->clock)) best = &m;
    return best;
}

std::string lineOf(const Notes& notes) { // bike=slot,type,id,item*n,item*n;slot,...|bike=...
    std::string s;
    char t[80];
    for (const auto& [bike, bags] : notes) {
        if (bags.empty()) continue;
        if (!s.empty()) s += '|';
        s += bike + '=';
        for (size_t i = 0; i < bags.size(); ++i) {
            std::snprintf(t, sizeof t, "%s%08X,%08X,%s", i ? ";" : "", bags[i].slot, bags[i].type, bags[i].id.c_str());
            s += t;
            for (const Loot& l : bags[i].loot) {
                std::snprintf(t, sizeof t, ",%08X*%lld", l.item, static_cast<long long>(l.quantity));
                s += t;
            }
        }
    }
    return s.empty() ? "-" : s;
}

std::vector<std::string> split(const std::string& s, char by) {
    std::vector<std::string> out;
    size_t from = 0;
    for (size_t at; (at = s.find(by, from)) != std::string::npos; from = at + 1) out.push_back(s.substr(from, at - from));
    out.push_back(s.substr(from));
    return out;
}

bool notesOf(const std::string& line, Notes& out) {
    out.clear();
    if (line == "-") return true;
    for (const std::string& part : split(line, '|')) {
        const size_t eq = part.find('=');
        if (eq != 32) return false;
        auto& bags = out[part.substr(0, eq)];
        for (const std::string& one : split(part.substr(eq + 1), ';')) {
            const auto f = split(one, ',');
            if (f.size() < 3 || f[2].size() != 32 || bags.size() >= std::size(kPlaces)) return false;
            BagNote bag{static_cast<uint32_t>(std::strtoul(f[0].c_str(), nullptr, 16)), static_cast<uint32_t>(std::strtoul(f[1].c_str(), nullptr, 16)), f[2], {}};
            if (std::find(std::begin(kPlaces), std::end(kPlaces), bag.slot) == std::end(kPlaces) || !bag.type) return false;
            for (size_t i = 3; i < f.size(); ++i) {
                const size_t star = f[i].find('*');
                if (star != 8) return false;
                const Loot l{static_cast<uint32_t>(std::strtoul(f[i].c_str(), nullptr, 16)), std::strtoll(f[i].c_str() + 9, nullptr, 10)};
                if (!l.item || l.quantity < 1 || l.quantity > 1000000) return false;
                bag.loot.push_back(l);
            }
            bags.push_back(bag);
        }
    }
    return true;
}

int numberOf(const std::string& line, FILE* f) {
    const auto [at, isNew] = g_lineOf.emplace(line, static_cast<int>(g_lines.size()));
    if (isNew) {
        g_lines.push_back(line);
        if (f) std::fprintf(f, "B %d %s\n", at->second, line.c_str());
    }
    return at->second;
}

// The file: "B number bags" and "F fingerprint number clock". At the start it is written anew without the oldest ones.
void readNotes(HMODULE module) {
    static wchar_t path[2048];
    const DWORD n0 = GetModuleFileNameW(module, path, static_cast<DWORD>(std::size(path)));
    if (!n0 || n0 >= std::size(path)) return say("the mod's own folder wasn't found: bags in your own bikes aren't remembered");
    g_noteFile = path;
    g_noteFile = g_noteFile.substr(0, g_noteFile.find_last_of(L"\\/") + 1) + L"BikeStash-bags.txt";
    std::ifstream in(g_noteFile);
    if (!in) return;
    std::unordered_map<int, std::string> bags;
    struct Print { uint64_t print; int line; int64_t clock; };
    std::vector<Print> prints;
    for (std::string l; std::getline(in, l);) {
        const auto f = split(l, ' ');
        Notes test;
        if (f.size() == 3 && f[0] == "B" && notesOf(f[2], test)) bags[std::atoi(f[1].c_str())] = f[2];
        if (f.size() == 4 && f[0] == "F") prints.push_back({std::strtoull(f[1].c_str(), nullptr, 16), std::atoi(f[2].c_str()), std::strtoll(f[3].c_str(), nullptr, 10)});
    }
    in.close();
    const std::wstring fresh = g_noteFile + L".new";
    FILE* out = nullptr;
    if (_wfopen_s(&out, fresh.c_str(), L"w") || !out) return;
    std::fprintf(out, "BikeStash: the bags in your own motorbikes, for each save. Delete this file and those bags are gone; your saves aren't touched.\n");
    for (size_t i = prints.size() > kMostLines ? prints.size() - kMostLines : 0; i < prints.size(); ++i) {
        const auto b = bags.find(prints[i].line);
        if (b == bags.end()) continue;
        const int n = numberOf(b->second, out);
        g_prints[prints[i].print].push_back({prints[i].clock, n});
        std::fprintf(out, "F %016llX %d %lld\n", static_cast<unsigned long long>(prints[i].print), n, static_cast<long long>(prints[i].clock));
    }
    const bool whole = !std::ferror(out);
    if (std::fclose(out) == 0 && whole) MoveFileExW(fresh.c_str(), g_noteFile.c_str(), MOVEFILE_REPLACE_EXISTING);
}

void closeNotes() {
    if (g_noteOut) std::fclose(g_noteOut);
    g_noteOut = nullptr;
}

void note(uint64_t print) {
    const std::string line = lineOf(g_notes);
    if (g_noteFile.empty() || (g_lines.empty() && line == "-")) return; // no file until a bag goes in an own bike
    const int64_t clock = gameClock();
    const Moment* known = momentOf(print, clock);
    if (known ? g_lines[known->line] == line : line == "-") return; // a moment that isn't in the file means no bags anyway
    if (!g_noteOut) g_noteOut = _wfsopen(g_noteFile.c_str(), L"a", _SH_DENYWR); // others may read it meanwhile
    FILE* f = g_noteOut;
    if (!f) {
        static bool told = false;
        if (!told) say("BikeStash-bags.txt can't be written: bags in your own bikes aren't remembered");
        told = true;
        return;
    }
    const int n = numberOf(line, f);
    g_prints[print].push_back({clock, n});
    std::fprintf(f, "F %016llX %d %lld\n", static_cast<unsigned long long>(print), n, static_cast<long long>(clock));
    if (std::fflush(f) != 0) closeNotes(); // opened again next time
}

// Reads the player's whole inventory, a few items a frame, and makes the fingerprint. The order of the items doesn't matter.
struct Walk {
    int inventory = 0, seen = 0;
    std::vector<Item> todo; // read already; what is in them isn't
    uint32_t child = 0;     // the next one to read of the last in todo
    std::vector<uint64_t> ids;
    uint64_t print = 0, last = 0;
    DWORD next = 0, since = 0;
    int64_t born = 0; // the game's clock when this game was first seen
    bool going = false, loading = true;
} g_walk;

void forgetOwn();

void loaded() { // another game may be there now
    say("loading screen: which save is it?");
    forgetOwn();
    g_walk = Walk{};
    g_decided = false;
    g_notes.clear();
}

void walked() { // a whole walk is done
    const DWORD now = GetTickCount();
    const bool same = g_walk.print == g_walk.last;
    g_walk.last = g_walk.print;
    std::sort(g_walk.ids.begin(), g_walk.ids.end());
    g_carried.swap(g_walk.ids);
    const Moment* known = momentOf(g_walk.print, g_decided ? gameClock() : g_walk.born);
    if (known) {
        Notes was;
        if (notesOf(g_lines[known->line], was) && (!g_decided || lineOf(was) != lineOf(g_notes))) {
            if (g_decided && !g_walk.loading) return note(g_walk.print); // same moment, other bags: what was seen on the bikes counts
            g_notes = was;
            say(was.empty() ? "this save: no bags in your own bikes" : "this save: your own bikes have bags");
        }
        g_decided = true;
        g_walk.loading = false;
    } else if (!g_decided) {
        if (!g_walk.since) g_walk.since = now;
        if (!same || now - g_walk.since < kDecideMs) return;
#ifdef BIKESTASH_TRACE
        char t[100];
        std::snprintf(t, sizeof t, "fingerprint %016llX, clock %lld", static_cast<unsigned long long>(g_walk.print), static_cast<long long>(g_walk.born));
        say(t);
#endif
        say(g_prints.empty() ? "no bags in your own bikes yet" : "no bags noted for this save (normal when your own bikes had none)");
        g_decided = true;
        g_walk.loading = false;
    }
    note(g_walk.print);
}

// Only for players who have, or had, bags in their own motorbikes. For everyone else there is nothing to look up and nothing to note.
// It must go on also while there are NO bags (0.9.24 stopped then, wrongly): the same inventory can come back later, and an older line would give it its old bags again.
bool remembers() {
    return !g_prints.empty() || std::any_of(g_notes.begin(), g_notes.end(), [](const auto& n) { return !n.second.empty(); });
}

void seen(const Item& i) { // one item: into the fingerprint, and what is in it waits
    uint64_t h = idOf(i.guid);
    g_walk.ids.push_back(h);
    h = mix(h + i.item);
    h = mix(h + i.slot);
    h = mix(h + static_cast<uint64_t>(quantityOf(i)));
    g_walk.print += h;
#ifdef BIKESTASH_TRACE // every item until the save is known, to compare two loads
    if (!g_decided) {
        static FILE* f = _fsopen("BikeStash-items.txt", "w", _SH_DENYNO);
        if (f) {
            std::fprintf(f, "%d %s %08X %08X %lld\n", g_walk.seen, textOf(i.guid).c_str(), i.item, i.slot, static_cast<long long>(quantityOf(i)));
            std::fflush(f);
        }
    }
#endif
    ++g_walk.seen;
}

int64_t ticksNow() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
int64_t ticksOf(double ms) {
    static const int64_t second = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart; }();
    return static_cast<int64_t>(static_cast<double>(second) * ms / 1000.0);
}

void walk() { // every frame
    if (vh::invoke<bool>(kLoadingScreen)) {
        if (!g_walk.loading) loaded();
        return;
    }
    if (!remembers()) {
        g_walk.going = false;
        if (g_decided || !PLAYER::PLAYER_PED_ID().valid()) return;
        if (!g_walk.since) g_walk.since = GetTickCount();
        if (GetTickCount() - g_walk.since < kDecideMs) return;
        say("no bags in your own bikes yet");
        g_decided = true;
        g_walk.loading = false;
        return;
    }
    if (!g_walk.going) {
        if (GetTickCount() < g_walk.next) return;
        g_walk.next = GetTickCount() + kWalkEveryMs;
        const Ped ped = PLAYER::PLAYER_PED_ID();
        if (!ped.valid()) return;
        g_walk.inventory = vh::invoke<int>(kInventoryFromPed, ped);
        if (g_walk.inventory == -1 || g_walk.inventory == 0) return;
        if (!g_walk.born) g_walk.born = gameClock();
        Item at{};
        alignas(16) Guid top{};
        vh::invoke<void>(kRoot, g_walk.inventory, &at);
        top = at.guid;
        for (int i = 0; i < 12 && top.valid(); ++i) {
            if (!readItem(g_walk.inventory, top, at)) return;
            Guid up;
            std::memcpy(up.w, at.parent, sizeof up.w);
            if (!up.valid()) break;
            top = up;
        }
        if (!top.valid() || !(at.guid == top)) return;
        g_walk.todo.assign(1, at);
        g_walk.child = 0;
        g_walk.ids.clear();
        g_walk.print = 0;
        g_walk.seen = 0;
        seen(at);
        g_walk.going = true;
    }
    // One question to the game per item, and the clock decides when to go on in the next frame.
    for (const int64_t until = ticksNow() + ticksOf(kWalkMsAFrame); !g_walk.todo.empty();) {
        const Item& in = g_walk.todo.back();
        if (g_walk.child >= std::min(in.children, 4000u)) {
            g_walk.todo.pop_back();
            g_walk.child = 0;
            continue;
        }
        alignas(16) const Guid from = in.guid;
        Item c{};
        const bool there = vh::invoke<bool>(kGetChild, g_walk.inventory, &from, g_walk.child, &c) && c.guid.valid();
        ++g_walk.child;
        if (there) {
            if (g_walk.seen >= kMostItems) {
                g_walk.going = false;
                return;
            }
            seen(c);
            if (c.children) g_walk.todo.insert(g_walk.todo.end() - 1, c); // under the one that is being read
        }
        if (ticksNow() >= until) break;
    }
    if (!g_walk.todo.empty()) return;
    g_walk.going = false;
    walked();
    g_walk.next = GetTickCount() + kWalkEveryMs; // a rest after each whole reading, also where reading is slow
}

bool bagsIn(int inventory, const Item& trunk, std::vector<BagNote>& out) { // false: something can't be read
    out.clear();
    alignas(16) const Guid from = trunk.guid;
    for (uint32_t i = 0; i < std::min(trunk.children, 10u); ++i) {
        Item bag{};
        if (!vh::invoke<bool>(kGetChild, inventory, &from, i, &bag) || !bag.guid.valid() || bag.children > 64) return false;
        BagNote n{bag.slot, bag.item, textOf(bag.guid), {}};
        alignas(16) const Guid in = bag.guid;
        for (uint32_t k = 0; k < bag.children; ++k) {
            Item l{};
            if (!vh::invoke<bool>(kGetChild, inventory, &in, k, &l) || !l.item || l.children || quantityOf(l) < 1) return false;
            const auto same = std::find_if(n.loot.begin(), n.loot.end(), [&](const Loot& x) { return x.item == l.item; });
            if (same != n.loot.end()) same->quantity += quantityOf(l);
            else n.loot.push_back({l.item, quantityOf(l)});
        }
        std::sort(n.loot.begin(), n.loot.end(), [](const Loot& a, const Loot& b) { return a.item < b.item; });
        out.push_back(n);
    }
    std::sort(out.begin(), out.end(), [](const BagNote& a, const BagNote& b) { return a.slot < b.slot; });
    return true;
}

// Puts one remembered bag back, with the game's own request, and checks what came of it.
enum class Put { Done, Taken, Refused, Failed }; // Taken: a bag is in that place already. Refused: nothing was asked of the game, so nothing can come of it
Put putBag(const Vehicle& bike, const BagNote& note_) {
    int inventory = 0;
    Item trunk{}, bag{};
#ifdef BIKESTASH_FAIL_PUT // test build only: this bag can't be put back
    static int tried = 0;
    if (++tried == BIKESTASH_FAIL_PUT) {
#ifdef BIKESTASH_FAIL_GONE // and the bike is gone too
        alignas(16) Vehicle gone = bike;
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(gone, TRUE, TRUE);
        vh::invoke<void>(0x73B58F071DF56F62ull, &gone);
        WAIT(200);
#endif
        return Put::Failed;
    }
#endif
#ifdef BIKESTASH_FAIL_ALL // test build only: the game takes no request
    return Put::Refused;
#endif
    if (!storeOf(bike, inventory, trunk)) return Put::Failed;
    if (findChild(inventory, trunk, note_.slot, bag)) return Put::Taken;
    if (submitAdd(inventory, trunk.guid, note_.slot, note_.type, 1) != SubmitResult::Queued) return Put::Refused;
    bool there = false;
    for (int i = 0; i < 100 && !there; ++i) { // 5 s: a second request after a late answer would make the bag twice
        WAIT(50);
        if (!ENTITY::DOES_ENTITY_EXIST(bike)) return Put::Failed;
        there = storeOf(bike, inventory, trunk) && findChild(inventory, trunk, note_.slot, bag);
    }
    if (!there) return Put::Failed;
    WAIT(100);
    std::vector<BagNote> now;
    const auto has = [&](uint32_t item) -> int64_t {
        if (!storeOf(bike, inventory, trunk) || !bagsIn(inventory, trunk, now)) return -1;
        for (const BagNote& b : now)
            if (b.slot == note_.slot)
                for (const Loot& l : b.loot)
                    if (l.item == item) return l.quantity;
        return 0;
    };
    for (const Loot& l : note_.loot) {
        int64_t have = has(l.item);
        while (have >= 0 && have < l.quantity) {
            const int64_t before = have;
            if (submitAdd(inventory, bag.guid, kLootSlot, l.item, static_cast<int32_t>(std::min<int64_t>(l.quantity - have, kMaxAddition))) != SubmitResult::Queued) return Put::Failed;
            for (int i = 0; i < 40 && have == before; ++i) {
                WAIT(50);
                have = has(l.item);
            }
            if (have <= before) return Put::Failed;
        }
        if (have != l.quantity) {
            char t[120];
            std::snprintf(t, sizeof t, "a remembered bag: %08X %lld, should be %lld", l.item, static_cast<long long>(have), static_cast<long long>(l.quantity));
            say(t);
        }
    }
    return Put::Done;
}

struct Own { Vehicle bike{}; std::string id; bool ready = false, refused = false; } g_own[8];
int g_ownNext = 0;
Own* g_ownNow = nullptr; // the own bike the player stands behind

void forgetOwn() {
    for (Own& o : g_own) o = Own{};
    g_ownNow = nullptr;
}

void ownBike(const Vehicle& bike, const Guid& item) {
    g_ownNow = nullptr;
    for (Own& o : g_own) if (o.bike == bike) g_ownNow = &o;
    if (!g_ownNow) {
        g_ownNow = &g_own[g_ownNext++ % static_cast<int>(std::size(g_own))];
        *g_ownNow = Own{bike, textOf(item)};
    }
}

// Every step while the player stands behind an own bike: first the remembered bags go in, then what is in it is noted.
void minding(bool mayWait) {
    for (Own& o : g_own)
        if (o.bike.valid() && ENTITY::DOES_ENTITY_EXIST(o.bike) && vh::invoke<bool>(kIsDead, o.bike)) {
            if (g_decided && g_notes.erase(o.id)) say("your own bike is wrecked: its bags are gone");
            if (g_ownNow == &o) g_ownNow = nullptr;
            o = Own{};
        }
    if (!g_ownNow || !g_decided) return;
    int inventory = 0;
    Item trunk{};
    std::vector<BagNote> now;
    const bool stored = storeOf(g_ownNow->bike, inventory, trunk);
#ifdef BIKESTASH_TRACE
    static std::string last;
    char t2[160];
    std::snprintf(t2, sizeof t2, "store %d inventory %d kind %08X bags %u ready %d", stored, inventory, trunk.item, trunk.children, g_ownNow->ready);
    if (last != t2) say(t2);
    last = t2;
#endif
    if (!stored || !bagsIn(inventory, trunk, now)) return;
    if (!g_ownNow->ready) {
        if (!mayWait) return;
        if (g_ownNow->refused && now.empty()) return; // nothing could be put back: the notes stay, until a bag goes in
        const auto was = g_notes.find(g_ownNow->id);
        if (was != g_notes.end() && !g_ownNow->refused) {
            int put = 0, left = 0;
            int failed = 0;
            const std::vector<BagNote> bags = was->second; // copied: putBag waits
            for (const BagNote& b : bags) {
                if (std::any_of(now.begin(), now.end(), [&](const BagNote& x) { return x.id == b.id; })) continue; // still in it
                const auto place = std::find(std::begin(kPlaces), std::end(kPlaces), b.slot) - std::begin(kPlaces);
                if (place >= g_bags || carries(b.id)) { ++left; continue; } // no room in this version, or the player has that very bag
                const Put how = putBag(g_ownNow->bike, b);
                if (how == Put::Taken) continue;
                if (how == Put::Refused && !put && !failed && now.empty()) {
                    say("the game takes no bags back now: the notes stay as they are");
                    g_ownNow->refused = true;
                    return;
                }
                if (how != Put::Done) {
                    say("a remembered bag couldn't be put back");
                    if (++failed == 2 || !ENTITY::DOES_ENTITY_EXIST(g_ownNow->bike)) break;
                    continue;
                }
                ++put;
            }
            char t[100];
            std::snprintf(t, sizeof t, "remembered bags put back: %d, left out: %d", put, left);
            say(t);
            // The bike is gone: the notes stay as they are, for when it is back. It is still there: what is really in it counts from here, so nothing comes back twice.
            if (failed && !ENTITY::DOES_ENTITY_EXIST(g_ownNow->bike)) return;
            if (!storeOf(g_ownNow->bike, inventory, trunk) || !bagsIn(inventory, trunk, now)) return;
        }
        g_ownNow->ready = true;
    }
    auto& kept = g_notes[g_ownNow->id];
    Notes a, b;
    a["x"] = kept;
    b["x"] = now;
    if (lineOf(a) == lineOf(b)) return;
    kept = now;
    say(now.empty() ? "own bike: no bags in it now" : "own bike: its bags are noted");
    g_walk.going = false; // the fingerprint changed with it: read again at once
    g_walk.next = 0;
}
