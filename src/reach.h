// Opening and closing: she reaches out, as at a car. A bike has no lid, so the game's own movement for picking up something small and low is played, upper body only:
// gameplay@interaction_prop@pickup@sml_item_generic@partial@stand@rh@hold_rh_low@low, straight ahead. Her hand rises 0.23 m for about 0.8 s, as long as at a car's lid.
// Tried before: the game's clips for storage without a lid (access@generic@mid@swipe_up|swipe_down@rh). There the hand rises 0.5 and 0.7 m, too high for a bike.
constexpr uint32_t kReachDict = 0x299ACC65, kReachClip = 0x196657FE;
constexpr uint64_t kPlayAnim = 0xB818030E885E113A;
bool g_reachAsked = false;

// Loads the clip while a bike is in front of her, and lets go of it after.
void reachWanted(bool wanted) {
    if (wanted == g_reachAsked) return;
    g_reachAsked = wanted;
    if (wanted) STREAMING::REQUEST_ANIM_DICT(static_cast<int>(kReachDict));
    else STREAMING::REMOVE_ANIM_DICT(static_cast<int>(kReachDict));
}

// Not loaded yet: no movement, the bike opens all the same.
void reach() {
    if (!STREAMING::HAS_ANIM_DICT_LOADED(static_cast<int>(kReachDict))) return;
    alignas(16) uint8_t how[0x100] = {};
    const auto put = [&how](size_t at, auto value) { std::memcpy(how + at, &value, sizeof value); };
    put(0x08, kReachDict);
    put(0x0C, kReachClip);
    put(0x14, 1.0f);
    put(0x18, 1.0f);
    put(0x20, 0.125f); // blend in and out
    put(0x24, 0.125f);
    put(0x28, -1); // the whole clip
    put(0x40, 1u);
    put(0x48, 0x8000u);
    put(0x50, -1.0f);
    vh::invoke<void>(kPlayAnim, PLAYER::PLAYER_PED_ID(), how);
}
