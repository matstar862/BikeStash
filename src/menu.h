// The settings in the game's menus: VISE (Insert > Extensions & Custom Menus > BikeStash) and any menu that shows ViceHook's pages (ViceMenu > Plugins).
// Every change is kept in BikeStash.ini. Without a menu the mod works the same, and the file can be changed by hand.
// Included inside plugin.cpp's namespace, after parked.h.
//
// VISE calls a row's function from a thread of its own, on a copy of the pointer, so a reload could unload our code under that call. It is therefore given
// Windows' own SetEvent, with an event the loop looks at. The events are never closed: a late call finds one nobody reads.
#pragma once

enum Setting { kShowRow, kTenRow, kItemsRow, kRows }; // keep_parked is only in BikeStash.ini: not useful enough for the menu
struct Row { const char* label; const char* help; };
constexpr Row kRow[kRows] = {
    {"Show bags on the bike", "Up to two of the stored bags hang on the sides of a motorbike. Changes at once."},
    {"Room for 10 bags", "On: 10 bags fit on a motorbike. Off: 2 bags. Counts from the next start of the game. Take the extra bags out in every save before turning it off."},
    {"Items wheel at your own bikes", "On: the loadout wheel at your own motorbikes also has the Items page with your outfits, as at a car. Off: weapons only. Changes at once."},
};
constexpr DWORD kViseEveryMs = 1000, kViseSearchMs = 10000;

HANDLE g_used[kRows]{};            // set by VISE; the loop resets them
bool g_pressed[kRows]{};           // set by ViceHook's page, on the script thread
int g_page = 0, g_pageRow[kRows]{-1, -1, -1};
HMODULE g_viseModule = nullptr;    // the vise-menu our page is on
const vise_menu_ext_v1* g_vise = nullptr; // in its memory: only touched through ViseLock
vise_menu_ext_handle_t g_visePage = 0, g_viseRow[kRows]{};
wchar_t g_viseFile[1024]{};        // VISE gives every reload a new file name, so it tells them apart

int settingNow(int row) { return row == kShowRow ? g_showBags : row == kItemsRow ? g_itemsWheel : g_bagsNext == 10; }

struct ViseLock { // keeps vise-menu loaded while its table is used, if it is still the one our page is on
    HMODULE module = nullptr;
    ViseLock() {
        if (!g_viseModule || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(g_viseModule), &module)) return;
        wchar_t file[1024];
        const DWORD n = GetModuleFileNameW(module, file, 1024);
        if (module == g_viseModule && n && n < 1024 && std::wcscmp(file, g_viseFile) == 0) return;
        FreeLibrary(module);
        module = nullptr;
    }
    ~ViseLock() { if (module) FreeLibrary(module); }
    ViseLock(const ViseLock&) = delete;
    ViseLock& operator=(const ViseLock&) = delete;
};

bool isViseMenu(const wchar_t* path) { // "vise-menu.asi", or "vise-menu.<n>.<process>.asi" after a reload
    const wchar_t* slash = std::wcsrchr(path, L'\\');
    const wchar_t* name = slash ? slash + 1 : path;
    const size_t n = std::wcslen(name);
    return n >= 13 && _wcsnicmp(name, L"vise-menu.", 10) == 0 && _wcsicmp(name + n - 4, L".asi") == 0;
}

HMODULE findVise(wchar_t (&file)[1024]) { // held: the caller lets it go with FreeLibrary
    static HMODULE modules[1024];
    DWORD bytes = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), modules, sizeof modules, &bytes)) return nullptr;
    for (DWORD i = std::min<DWORD>(bytes / sizeof(HMODULE), static_cast<DWORD>(std::size(modules))); i-- > 0;) { // a reloaded one comes after the old one
        DWORD n = GetModuleFileNameW(modules[i], file, 1024);
        if (!n || n >= 1024 || !isViseMenu(file)) continue;
        HMODULE held = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(modules[i]), &held)) continue;
        n = GetModuleFileNameW(held, file, 1024);
        if (held == modules[i] && n && n < 1024 && isViseMenu(file)) return held;
        FreeLibrary(held);
    }
    return nullptr;
}

bool makeVisePage(const vise_menu_ext_v1* t) { // the whole page, or nothing of it. VISE copies the texts
    if (!t || t->size < offsetof(vise_menu_ext_v1, is_menu_open) || t->abi_major != VISE_MENU_ABI_MAJOR || !t->register_submenu || !t->unregister_submenu ||
        !t->register_toggle || !t->set_toggle_state)
        return false;
    const auto setEvent = reinterpret_cast<vise_menu_toggle_fn>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetEvent"));
    vise_menu_ext_handle_t page = 0;
    if (!setEvent || t->register_submenu("bikestash.settings", "BikeStash", "Stash bags on motorbikes. Changes are kept in BikeStash.ini.", &page) != VISE_OK || !page) return false;
    for (int i = 0; i < kRows; ++i)
        if (!g_used[i] || t->register_toggle("bikestash.settings", kRow[i].label, kRow[i].help, settingNow(i), setEvent, g_used[i], &g_viseRow[i]) != VISE_OK) {
            t->unregister_submenu(page); // its rows go with it
            return false;
        }
    g_visePage = page;
    return true;
}

bool showInVise() { // the rows as the settings are. False: VISE doesn't know our page any more
    const ViseLock lock;
    if (!lock.module) return false;
    for (int i = 0; i < kRows; ++i)
        if (g_vise->set_toggle_state(g_viseRow[i], settingNow(i)) != VISE_OK) return false;
    return true;
}

void showSettings() {
    for (int i = 0; i < kRows; ++i)
        if (g_pageRow[i] >= 0) menuItemSet(g_page, g_pageRow[i], settingNow(i));
    if (g_viseModule) showInVise();
}

void lookAfterVise() { // VISE can load after this plugin, never, or again
    static DWORD last = 0, searched = 0;
    static bool toldNo = false;
    const DWORD now = GetTickCount();
    if (last && now - last < kViseEveryMs) return;
    last = now;
    if (g_viseModule) {
        if (showInVise()) return;
        g_viseModule = nullptr;
        g_vise = nullptr;
        searched = 0;
    }
    if (searched && now - searched < kViseSearchMs) return;
    searched = now;
    wchar_t file[1024];
    HMODULE module = findVise(file);
    if (!module) return;
    const auto get = reinterpret_cast<vise_menu_get_ext_v1_fn>(GetProcAddress(module, "vise_menu_get_ext_v1"));
    const vise_menu_ext_v1* table = get ? get() : nullptr;
    if (makeVisePage(table)) {
        g_vise = table;
        g_viseModule = module;
        wcscpy_s(g_viseFile, file);
        say("settings page made in the VISE menu");
    } else if (!toldNo) {
        toldNo = true;
        say("the VISE menu took no settings page: BikeStash.ini still works");
    }
    FreeLibrary(module);
}

bool extraBagsLeft() { // bags in the places that a bike with room for 2 doesn't have: they would be lost
    for (const auto& [bike, bags] : g_notes)
        for (const BagNote& b : bags)
            if (std::find(std::begin(kPlaces), std::begin(kPlaces) + 2, b.slot) == std::begin(kPlaces) + 2) return true;
    return false;
}

void changeSetting(int row) {
    const int value = !settingNow(row);
    char line[120];
    if (row == kTenRow) {
        if (!value && (!g_decided || extraBagsLeft())) {
            showNotification(g_decided ? "BikeStash: a bike still holds more than 2 bags. Take the extra bags out first." : "BikeStash: your bikes aren't checked yet. Try again in a moment.");
            say("room for 10 stays on: a bike still has extra bags, or it isn't known yet");
            showSettings();
            return;
        }
        g_bagsNext = value ? 10 : 2;
    } else if (row == kItemsRow) {
        g_itemsWheel = value != 0;
    } else {
        g_showBags = value != 0;
        if (!value) sidesAway();
    }
    const bool kept = row == kTenRow ? keepSetting(L"bags", g_bagsNext) && keepSetting(L"lowered", !value) : keepSetting(row == kItemsRow ? L"items_wheel" : L"show_bags", value);
    std::snprintf(line, sizeof line, "setting: %s: %s%s", kRow[row].label, value ? "on" : "off", kept ? "" : " (NOT kept: BikeStash.ini can't be written)");
    say(line);
    if (!kept) showNotification("BikeStash: BikeStash.ini can't be written, so this change is lost when the game closes.");
    else if (row == kTenRow) showNotification(g_bagsNext == g_bags ? "BikeStash: nothing changes at the next start." : value ? "BikeStash: 10 bags from the next start of the game." : "BikeStash: 2 bags from the next start of the game.");
    showSettings();
}

void makeMenus() {
    for (HANDLE& e : g_used) e = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g_page = menuPageAdd(g_module, "BikeStash");
    for (int i = 0; i < kRows && g_page > 0; ++i) {
        VhMenuItem item{sizeof(VhMenuItem)};
        item.kind = VH_ITEM_TOGGLE;
        item.label = kRow[i].label;
        item.value = settingNow(i);
        item.callback = [](int, int, int, void* pressed) { *static_cast<bool*>(pressed) = true; };
        item.ctx = &g_pressed[i];
        g_pageRow[i] = menuItemAdd(g_page, &item);
    }
}

void watchMenus() { // every frame: what the player chose
    for (int i = 0; i < kRows; ++i) {
        const bool vise = g_used[i] && WaitForSingleObject(g_used[i], 0) == WAIT_OBJECT_0;
        const bool page = std::exchange(g_pressed[i], false);
        if (vise || page) changeSetting(i);
    }
    lookAfterVise();
}

void menusAway() {
    const ViseLock lock;
    if (lock.module) g_vise->unregister_submenu(g_visePage);
    g_viseModule = nullptr;
    g_vise = nullptr;
}
