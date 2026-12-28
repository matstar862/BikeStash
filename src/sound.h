// The game's own stash bag sound, for the first bag, which this mod puts in itself. For further bags the game plays it.
// It is asked for by the game's own number, so a replaced sound is heard here too. No sound file of our own.
constexpr int kBagBank = -1013218456, kBagSound = 1593096358;
constexpr uint64_t kBankMake = 0x75974C32670BA685, kBankReady = 0x89AAC13D88289B4E, kBankAway = 0x8CEF1452C8BFAFA2;
constexpr uint64_t kSoundMake = 0xEA8BDD2E7DA931BA, kSoundPlay = 0x8EC3AB43B3C128B2, kSoundAway = 0x06400395719392FD;
constexpr DWORD kSoundLastsMs = 1400, kBankWaitMs = 1500;

int g_bank = -1, g_sound = -1;
DWORD g_soundSince = 0;

void soundAway() {
    if (g_sound >= 0) vh::invoke<void>(kSoundAway, g_sound);
    if (g_bank >= 0) vh::invoke<void>(kBankAway, g_bank);
    g_sound = g_bank = -1;
}

// Asks for the sound; soundTurn() starts it once its bank is there (normally the next frame, as in the game).
void bagSound() {
    soundAway();
    g_bank = vh::invoke<int>(kBankMake, kBagBank, FALSE);
    g_soundSince = GetTickCount();
}

void soundTurn() {
    if (g_bank < 0) return;
    const DWORD gone = GetTickCount() - g_soundSince;
    if (g_sound >= 0) {
        if (gone > kSoundLastsMs) soundAway();
        return;
    }
    if (gone > kBankWaitMs) return soundAway();
    if (!vh::invoke<BOOL>(kBankReady, g_bank)) return;
    alignas(16) uint8_t how[0x100] = {};
    // The game skips the first 8 bytes of WHERE and then reads 16 at once from 0x20 further on (RVA 5862658), which needs an address that ends in 0: so WHERE itself has to end in 8.
    // Worked out here and not left to alignas: that is only as good as the stack the host gives a script, and it differs per host. Wrong: a crash as the bag goes in (0.14.0 without the real ViceHook).
    uint8_t room[0x100 + 32] = {};
    uint8_t* where = room + (24 - (reinterpret_cast<uintptr_t>(room) & 15)) % 16;
    g_sound = vh::invoke<int>(kSoundMake, g_bank, kBagSound, how);
    if (g_sound < 0) return soundAway();
    vh::invoke<void>(kSoundPlay, g_sound, where);
    g_soundSince = GetTickCount();
#ifdef BIKESTASH_TRACE
    char t[100];
    std::snprintf(t, sizeof t, "bag sound started, where ends in %X, an alignas(16) here ends in %X", static_cast<unsigned>(reinterpret_cast<uintptr_t>(where) & 15), static_cast<unsigned>(reinterpret_cast<uintptr_t>(how) & 15));
    say(t);
#endif
}
