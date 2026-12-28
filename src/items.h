// The Items page of the loadout wheel (outfits, hats, masks, glasses) at the player's own motorbikes, as at a car. Off: weapons only, as in the normal game.
// The game's wheel script asks IS_THIS_MODEL_A_BIKE and leaves that page out for a motorbike. While the player stands at the open storage of an own bike, the answer for that one
// model is "no". Only scripts (the game's, and other mods') ask through this function, the engine doesn't: it reads its argument, asks the engine and writes the answer. Nothing else is changed, no file either.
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

const vise_host_api_v1* g_viseHost = nullptr; // from vise_plugin_init in plugin.cpp; null under ViceHook
const void* g_hookMaker = nullptr; // the DLL that made the hook through VISE's table; null for hookInstall
std::atomic<int> g_askedByGame{0}, g_askedByMods{0}; // for the trial builds

const void* homeOf(const void* p) { // the DLL an address is in; null outside any file
    MEMORY_BASIC_INFORMATION where{};
    return VirtualQuery(p, &where, sizeof where) && where.Type == MEM_IMAGE ? where.AllocationBase : nullptr;
}

// A hook made through VISE's table can be called by its maker (VISE, or ViceHook, which offers the same table) instead of by the asker. Then the next one on the stack asked, and the same rule holds
// for that one (measured with VISE 1.0.1 and 1.2.0). A maker that asks for itself, for one of its scripts, has itself there again: a mod.
bool askedByModThroughMaker(const void* from) {
    if (!askedByMod(from)) return false;
    if (!g_hookMaker || homeOf(from) != g_hookMaker) return true;
    void* all[8]{};
    const int n = RtlCaptureStackBackTrace(0, 8, all, nullptr);
    for (int i = 0; i + 1 < n; ++i)
        if (all[i] == from) return askedByMod(all[i + 1]);
    return true;
}

void isBikeAnswer(NativeCall* call) { // on the game's script threads: no natives, no waiting
    const void* from = _ReturnAddress();
    const uint64_t model = call->count >= 0 ? call->args[0] : 0; // read first: the answer may be written over it
    g_isBikeOriginal(call);
    if (!model || model != g_notABike.load(std::memory_order_relaxed)) return;
    const bool mod = askedByModThroughMaker(from);
    ++(mod ? g_askedByMods : g_askedByGame);
    if (!mod) *call->answer = 0;
}

// Players without ViceHook have VISE's stand-in for it, and that makes no hooks. VISE's own way is for its plugins: it hands us its functions when it loads the mod (vise_plugin_init in plugin.cpp).

bool viseHook() { // VISE takes it out by itself when it unloads the mod
    if (!g_viseHost || g_viseHost->abi_major != 1 || g_viseHost->abi_minor < 6 || g_viseHost->size < offsetof(vise_host_api_v1, register_hook) + sizeof(void*) || !g_viseHost->register_hook) return false;
    vise_hook_desc_v1 d{};
    d.size = sizeof d;
    d.target_rva = kIsBikeAt;
    d.detour = reinterpret_cast<void*>(&isBikeAnswer);
    d.original = reinterpret_cast<void**>(&g_isBikeOriginal);
    d.expected = kIsBikeStart;
    d.expected_len = sizeof kIsBikeStart;
    vise_handle_t handle{};
    const vise_status_t result = g_viseHost->register_hook(g_viseHost->ctx, &d, &handle);
    if (result != VISE_OK) say(vise_status_name(result));
    if (result == VISE_OK) g_hookMaker = homeOf(reinterpret_cast<const void*>(g_viseHost->register_hook));
    return result == VISE_OK;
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
    if (start && size > kIsBikeAt + 128 && std::memcmp(start + kIsBikeAt + kIsBikeIdAt, &kIsBike, sizeof kIsBike) == 0) {
        // VISE first when it runs us: the hookInstall of its stand-in ViceHook is empty up to 1.0.1, and from 1.2.0 on it goes through VISE too, which isBikeAnswer has to know. The real ViceHook hands out this table as well
        g_itemsHook = viseHook();
        if (!g_itemsHook) g_itemsHook = install(g_module, start + kIsBikeAt, reinterpret_cast<void*>(&isBikeAnswer), reinterpret_cast<void**>(&g_isBikeOriginal), kIsBikeStart, sizeof kIsBikeStart);
    }
    say(g_itemsHook ? "Items page of the wheel at own bikes: ready" : "Items page of the wheel at own bikes: not possible here, only weapons");
}

void itemsAway() { // ViceHook takes the hook itself out before the plugin goes
    g_notABike = 0;
}

void itemsTurn(bool atOpenOwnBike, uint64_t model) { // every frame
    if (!g_itemsWheel) return itemsAway();
    if (atOpenOwnBike) makeItemsHook();
    g_notABike = atOpenOwnBike && g_itemsHook ? model : 0;
#ifdef BIKESTASH_TRACE
    static int game = 0, mods = 0;
    if ((g_askedByGame && !game) || (g_askedByMods && !mods)) {
        char t[80];
        std::snprintf(t, sizeof t, "is it a bike? asked by the game %d times, by mods %d times", game = g_askedByGame, mods = g_askedByMods);
        say(t);
    }
#endif
}
