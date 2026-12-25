// The game clears away parked vehicles when the player is far off, and the bags in them with it. A bike that isn't the player's own and has bags in it is
// kept in the world with the game's own mark for vehicles a script still needs, and given back to the game as soon as it is empty, wrecked or the player's own.
// Included inside plugin.cpp's namespace, after holdsBags.
#pragma once

constexpr uint64_t kGiveBack = 0xBE729DC69D64058B; // SET_VEHICLE_AS_NO_LONGER_NEEDED: takes a pointer to the handle
constexpr float kParkedNear = 12.0f;               // metres: bags only go in or out beside the bike
constexpr DWORD kParkedEveryMs = 1000;
constexpr char kParkedKept[] = "BIKESTASH_PARKED"; // as kLinkKept: which ones are ours, for a reload
Vehicle g_parked[4];                               // oldest first; few, so that they can't pile up: a fifth gives back the oldest one she isn't near

void writeParked() {
    std::string s;
    char t[40];
    for (const Vehicle& v : g_parked) {
        uint64_t h[2];
        std::memcpy(h, &v, sizeof h);
        std::snprintf(t, sizeof t, "%llx %llx ", h[0], h[1]);
        s += t;
    }
    SetEnvironmentVariableA(kParkedKept, s.c_str());
}

void keptParkedBack() { // a reload: the marks are still on the bikes
    char t[200]{};
    if (!GetEnvironmentVariableA(kParkedKept, t, sizeof t)) return;
    uint64_t h[8]{};
    if (sscanf_s(t, "%llx %llx %llx %llx %llx %llx %llx %llx", &h[0], &h[1], &h[2], &h[3], &h[4], &h[5], &h[6], &h[7]) != 8) return;
    std::memcpy(g_parked, h, sizeof g_parked);
}

void giveParkedBack(Vehicle& v, const char* why) {
    if (ENTITY::DOES_ENTITY_EXIST(v)) {
        alignas(16) uint8_t handle[32] = {};
        std::memcpy(handle, &v, sizeof v);
        vh::invoke<void>(kGiveBack, handle);
    }
    v = {};
    writeParked();
    say(why);
}

bool ownedBy(const Vehicle& bike) { // registered: the game and memory.h look after those
    alignas(16) int32_t where[4] = {};
    alignas(16) Guid own{};
    vh::invoke<void>(kItemOnEntity, bike, where, &own);
    return own.valid() || (g_unlinked.on && same(g_unlinked.bike, bike));
}

void keepParked() {
    static DWORD last = 0;
    if (!g_keepParked || GetTickCount() - last < kParkedEveryMs) return;
    last = GetTickCount();
    const Ped ped = PLAYER::PLAYER_PED_ID();
    if (!ped.valid()) return;
    const Vector3 me = ENTITY::GET_ENTITY_COORDS(ped, TRUE);
    for (Vehicle& v : g_parked) {
        if (!v.valid()) continue;
        if (!ENTITY::DOES_ENTITY_EXIST(v)) giveParkedBack(v, "a kept bike is gone");
        else if (farFrom(me, v) > kParkedNear) continue;
        else if (vh::invoke<bool>(kIsDead, v)) giveParkedBack(v, "a kept bike is wrecked: given back to the game");
        else if (ownedBy(v)) giveParkedBack(v, "a kept bike is the player's own now: given back to the game");
        else if (!holdsBags(v)) giveParkedBack(v, "a kept bike is empty: given back to the game");
    }
    for (int i = 0; i < g_bikeCount; ++i) {
        const Vehicle bike = g_bikes[i];
        if (farFrom(me, bike) > kParkedNear || ENTITY::IS_ENTITY_A_MISSION_ENTITY(bike)) continue; // ours already, or a mission needs it
        if (vh::invoke<bool>(kIsDead, bike) || ownedBy(bike) || !holdsBags(bike)) continue;
        Vehicle* const end = g_parked + std::size(g_parked);
        // a free place is used before any bike is given up: the kept ones move to the front, in order
        if (std::stable_partition(g_parked, end, [](const Vehicle& v) { return v.valid(); }) == end) {
            // not one beside her: it would be kept again the next second, and so on in turns. All four near: this one isn't kept
            Vehicle* const old = std::find_if(g_parked, end, [&](const Vehicle& v) { return farFrom(me, v) > kParkedNear; });
            if (old == end) return;
            giveParkedBack(*old, "too many kept bikes: the oldest is given back to the game");
            std::rotate(old, old + 1, end);
        }
        Vehicle& place = *std::find_if(g_parked, end, [](const Vehicle& v) { return !v.valid(); });
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(bike, TRUE, FALSE);
        place = bike;
        writeParked();
        say(ENTITY::IS_ENTITY_A_MISSION_ENTITY(bike) ? "a bike with bags is kept in the world" : "a bike with bags could NOT be kept");
        return;
    }
}
