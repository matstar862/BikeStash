// BikeStash.ini beside the plugin. Read once, before the helper thread starts; menu.h changes it from the game's menu.
// No file, or a value that isn't one of the choices: the plugin's own standard.
#pragma once

bool g_keepParked = true;
bool g_showBags = false;
int g_bagsNext = 0;      // what the file says now: g_bags is read once, so another number counts from the next start of the game
wchar_t g_ini[2048]{};   // empty: its place isn't known, nothing can be kept

void readSettings(HMODULE module) { // from DllMain: only kernel32
    g_bagsNext = g_bags;
    const DWORD n = GetModuleFileNameW(module, g_ini, static_cast<DWORD>(std::size(g_ini)));
    wchar_t* end = n && n < std::size(g_ini) - 20 ? std::wcsrchr(g_ini, L'\\') : nullptr;
    if (!end) {
        g_ini[0] = 0;
        return;
    }
    wcscpy_s(end + 1, 20, L"BikeStash.ini");
    const int bags = static_cast<int>(GetPrivateProfileIntW(L"BikeStash", L"bags", g_bags, g_ini));
    for (const Room& r : kRooms)
        if (r.bags == bags && (bags == 2 || bags == 10)) { // the two that are tested and offered
            g_bags = r.bags;
            kSize = r.kind;
        }
    g_bagsNext = g_bags;
    g_showBags = GetPrivateProfileIntW(L"BikeStash", L"show_bags", 0, g_ini) != 0;
    g_keepParked = GetPrivateProfileIntW(L"BikeStash", L"keep_parked", 1, g_ini) != 0;
}

bool keepSetting(const wchar_t* name, int value) { // one line of the file; the others and the comments stay
    wchar_t t[16];
    swprintf_s(t, L"%d", value);
    return g_ini[0] && WritePrivateProfileStringW(L"BikeStash", name, t, g_ini);
}
