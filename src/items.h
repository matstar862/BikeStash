// The Items page of the loadout wheel (outfits, hats, masks, glasses) at the player's own motorbikes, as at a car. Off: weapons only, as in the normal game.
// The game's wheel script asks IS_THIS_MODEL_A_BIKE and leaves that page out for a motorbike. While the player stands at the open storage of an own bike, the answer for that one
// model is "no". Only scripts (the game's, and other mods') ask through this function, the engine doesn't: it reads its argument, asks the engine and writes the answer. Nothing else is changed, no file either.
// Idea: Bike Outfit Trunk by Tainken. Written without its code.
// Included inside plugin.cpp's namespace, after unlink (g_unlinked).
#pragma once
#pragma intrinsic(_ReturnAddress)

struct NativeCall { uint64_t* args; uint64_t* answer; int32_t count; }; // how the game hands a native its arguments
constexpr size_t kIsBikeAt = 0x4A89780, kIsBikeIdAt = 70;
constexpr uint8_t kIsBikeStart[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x32, 0x48, 0x8D, 0x3D};

int g_itemsHook = 0;
void (*g_isBikeOriginal)(NativeCall*) = nullptr;
std::atomic<uint64_t> g_notABike{0}; // the model that isn't called a motorbike now; 0: every answer is the game's own

uint8_t* g_gameImage = nullptr;

// Other mods ask through the same function and must get the true answer (seen: a VISE script no longer found the bike). They call from a DLL, the game's scripts don't.
bool askedByMod(const void* from) {
    MEMORY_BASIC_INFORMATION where{};
    return VirtualQuery(from, &where, sizeof where) && where.Type == MEM_IMAGE && where.AllocationBase != g_gameImage;
}

void isBikeAnswer(NativeCall* call) { // on the game's script threads: no natives, no waiting
    const void* from = _ReturnAddress();
    const uint64_t model = call->count >= 0 ? call->args[0] : 0; // read first: the answer may be written over it
    g_isBikeOriginal(call);
    if (model && model == g_notABike.load(std::memory_order_relaxed) && !askedByMod(from)) *call->answer = 0;
}

// Once, on the script thread. Another build, another mod on the same function, or a ViceHook without hooks: the wheel stays as the game has it.
void makeItemsHook() {
    static bool tried = false;
    if (tried) return;
    tried = true;
    const HMODULE vice = GetModuleHandleW(L"ViceHook.dll"); // looked up, so the plugin also loads where these are missing
    const auto image = reinterpret_cast<void* (*)(size_t*)>(GetProcAddress(vice, "getGameImage"));
    const auto install = reinterpret_cast<int (*)(HMODULE, void*, void*, void**, const void*, int)>(GetProcAddress(vice, "hookInstall"));
    size_t size = 0;
    auto* start = image && install ? static_cast<uint8_t*>(image(&size)) : nullptr;
    g_gameImage = start;
    if (start && size > kIsBikeAt + 128 && std::memcmp(start + kIsBikeAt + kIsBikeIdAt, &kIsBike, sizeof kIsBike) == 0)
        g_itemsHook = install(g_module, start + kIsBikeAt, reinterpret_cast<void*>(&isBikeAnswer), reinterpret_cast<void**>(&g_isBikeOriginal), kIsBikeStart, sizeof kIsBikeStart);
    say(g_itemsHook ? "Items page of the wheel at own bikes: ready" : "Items page of the wheel at own bikes: not possible here, only weapons");
}

void itemsAway() { // ViceHook takes the hook itself out before the plugin goes
    g_notABike = 0;
}

void itemsTurn(bool atOpenOwnBike, uint64_t model) { // every frame
    if (!g_itemsWheel) return itemsAway();
    if (atOpenOwnBike) makeItemsHook();
    g_notABike = atOpenOwnBike && g_itemsHook ? model : 0;
}
