// BikeStash.ini beside the plugin. Read once, before the helper thread starts; menu.h changes it from the game's menu.
// No file: it is made here (the download has none, so an update can't put the player's choice back to 2). A value that isn't one of the choices: the plugin's own standard.
// Safety net: the file says 2, but the notes know a bike with more bags: 10 it is, or those bags would be lost. Only "lowered = 1", which the menu writes, makes 2 count then.
#pragma once

bool g_keepParked = true;
bool g_showBags = false;
bool g_itemsWheel = true; // items.h
int g_bagsNext = 0;      // what the file says now: g_bags is read once, so another number counts from the next start of the game
bool g_tenKept = false;  // the safety net put 10 back at this start
wchar_t g_ini[2048]{};   // empty: its place isn't known, nothing can be kept

constexpr char kNewIni[] =
    "; BikeStash settings. Also in the game: VISE menu (Insert) > Extensions & Custom Menus > BikeStash.\r\n"
    "; This file is read when the game starts. Change it with the game closed. An update leaves it alone.\r\n"
    "[BikeStash]\r\n"
    "; How many stash bags fit on a motorbike: 2 or 10.\r\n"
    "; Take the extra bags out of your own bikes before you lower it, and lower it in the game's menu: while a bike is known to hold more than 2, a 2 here becomes 10 again.\r\n"
    "bags = 2\r\n"
    "; 1: a parked motorbike with bags in it stays where you left it while you are far away (at most 4 bikes). 0: the game may clear it away.\r\n"
    "keep_parked = 1\r\n"
    "; 1: up to two of the bags in a motorbike can be seen hanging on its sides. 0: nothing to see.\r\n"
    "show_bags = 0\r\n"
    "; 1: the loadout wheel at your own motorbikes also has the Items page (outfits, hats, masks, glasses), as at a car. 0: weapons only, as in the normal game.\r\n"
    "items_wheel = 1\r\n";

void makeIni() { // only when there is none
    const HANDLE f = CreateFileW(g_ini, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD done = 0;
    WriteFile(f, kNewIni, sizeof kNewIni - 1, &done, nullptr);
    CloseHandle(f);
}

// Whether the bags file (memory.h: "B number bike=slot,type,id,loot;slot,..|bike=..") has a bag in a place that a bike with room for 2 doesn't have.
bool notesHaveExtraBags(const std::string& text) {
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        if (text.compare(at, 2, "B ") == 0)
            for (size_t i = at; i + 9 < end; ++i) {
                if ((text[i] != '=' && text[i] != ';') || text[i + 9] != ',') continue;
                const auto slot = static_cast<uint32_t>(std::strtoul(text.substr(i + 1, 8).c_str(), nullptr, 16));
                if (slot != 0x4161789E && slot != 0x334BDC73) return true; // the first two of kPlaces
            }
        at = end + 1;
    }
    return false;
}

std::string bagsFile() { // the text of BikeStash-bags.txt; empty when there is none
    wchar_t path[2048];
    wcscpy_s(path, g_ini);
    wcscpy_s(std::wcsrchr(path, L'\\') + 1, 20, L"BikeStash-bags.txt");
    const HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return {};
    LARGE_INTEGER size{};
    std::string text;
    if (GetFileSizeEx(f, &size) && size.QuadPart > 0 && size.QuadPart < 64 * 1024 * 1024) {
        text.resize(static_cast<size_t>(size.QuadPart));
        DWORD got = 0;
        if (!ReadFile(f, text.data(), static_cast<DWORD>(text.size()), &got, nullptr)) got = 0;
        text.resize(got);
    }
    CloseHandle(f);
    return text;
}

bool keepSetting(const wchar_t* name, int value);

void readSettings(HMODULE module) { // from DllMain: only kernel32
    g_bagsNext = g_bags;
    const DWORD n = GetModuleFileNameW(module, g_ini, static_cast<DWORD>(std::size(g_ini)));
    wchar_t* end = n && n < std::size(g_ini) - 20 ? std::wcsrchr(g_ini, L'\\') : nullptr;
    if (!end) {
        g_ini[0] = 0;
        return;
    }
    wcscpy_s(end + 1, 20, L"BikeStash.ini");
    makeIni();
    int bags = static_cast<int>(GetPrivateProfileIntW(L"BikeStash", L"bags", g_bags, g_ini));
    if (bags != 10 && !GetPrivateProfileIntW(L"BikeStash", L"lowered", 0, g_ini) && notesHaveExtraBags(bagsFile())) {
        bags = 10;
        g_tenKept = true;
        keepSetting(L"bags", bags);
    }
    for (const Room& r : kRooms)
        if (r.bags == bags && (bags == 2 || bags == 10)) { // the two that are tested and offered
            g_bags = r.bags;
            kSize = r.kind;
        }
    g_bagsNext = g_bags;
    g_showBags = GetPrivateProfileIntW(L"BikeStash", L"show_bags", 0, g_ini) != 0;
    g_itemsWheel = GetPrivateProfileIntW(L"BikeStash", L"items_wheel", 1, g_ini) != 0;
    g_keepParked = GetPrivateProfileIntW(L"BikeStash", L"keep_parked", 1, g_ini) != 0;
}

bool keepSetting(const wchar_t* name, int value) { // one line of the file; the others and the comments stay
    wchar_t t[16];
    swprintf_s(t, L"%d", value);
    return g_ini[0] && WritePrivateProfileStringW(L"BikeStash", name, t, g_ini);
}
