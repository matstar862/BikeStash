# BikeStash

![BikeStash: stash bags on motorbikes](pictures/cover-0.14.0.jpg)

**Motorbikes can finally carry stash bags.**

Stow them, ride off and sell them to the fence, just like with a car's trunk. It uses the game's own buttons, bag list, sounds and movements, so it feels like it was always there.

## What it does
- Works on all 19 motorbikes, with room for 2 bags or 10 (your choice)
- Bags stay in the bike while you ride, and sell straight from it at a fence
- Your own registered bikes keep their bags, also after loading a save
- The bike's map icon shows the game's own bag badge
- A parked bike with bags in it stays where you left it (at most 4 bikes)

## Optional extras
- **Outfits at your own bikes:** change outfit, hat, mask or glasses from the loadout wheel, as at a car. Can be turned off
- **See the bags on the bike:** up to two bags hang on its sides. Turn it on in the settings

## Requirements
- Game build 1.0.2.1, offline story mode only
- **VISE or ViceHook, one of the two is enough. ViceHook is no longer required.** Tested with VISE 1.0.1 and 1.2.0 alone, and with ViceHook 0.35.0, on VIctory Suspect 2.4.0
- The settings page needs VISE

## Installation
1. Back up your saves and close the game.
2. Install [VISE](https://github.com/letilav0/VISE) if you have neither VISE nor [ViceHook](https://github.com/0x000NULL/vicehook).
3. Download `BikeStash-0.14.2.zip` from the [Releases](../../releases) page and unzip it.
4. Copy `BikeStash.asi` into VISE's `plugins` folder. Using ViceHook? Then into your mods folder, the one that holds `ViceHook.dll`. One place only, never both.

**Updating:** take the bags out of your own bikes first, then replace `BikeStash.asi`. Your settings stay. Moving it to another folder? Move `BikeStash.ini` and `BikeStash-bags.txt` with it.
**Removing:** take your bags out, close the game and delete `BikeStash.asi`, `BikeStash.ini` and `BikeStash-bags.txt`.

## Pictures
| | |
|---|---|
| ![Storage on a sports bike](pictures/12-sports-bike-storage.jpg)<br>The storage prompt, on a sports bike | ![Stowing bags](pictures/13-stow-list.jpg)<br>Choose which bag to stow |
| ![Selling to the fence](pictures/4-sell-to-fence.jpg)<br>Sell at the fence | ![The bag badge on the map](pictures/5-map-badge.jpg)<br>The bag badge on the map |
| ![Outfits at your own bike](pictures/14-outfits-at-your-bike.jpg)<br>Outfits at your own bike | ![Alone, then with a passenger](pictures/10-bags-make-room.jpg)<br>Optional: see the bags. They move back for a passenger |

## How to use
1. Stand right behind a motorbike and press Y (controller) to open or close the storage.
2. Press X to stow a bag or open the bag list.
3. At your own bike, hold LB while the storage is open for the loadout wheel. Outfits are on its Items page.

## Settings
In VISE's menu (F4 or Insert) > Extensions & Custom Menus > BikeStash. Without VISE: change `BikeStash.ini` with the game closed; the mod makes it the first time you play.
- **Show bags on the bike:** `show_bags`, 1 to see them, 0 to hide them
- **Items wheel at your own bikes:** `items_wheel`, 1 for outfits, 0 for weapons only
- **Room for 10 bags:** `bags`, 2 or 10. It starts on 2; a change counts from the next start of the game

## Please know
- **Bikes you don't own are not saved.** After loading a save, the bike and its bags are gone.
- **Going from 10 bags to 2, updating or removing:** take your bags out first, or they may be lost.
- **No bag badge, or the fence doesn't see your bags?** Get off the bike and on again.
- **Not tested yet:** selling to the fence with VISE alone, storing a bike in a garage, keyboard, dying or being arrested with bags on the bike, and mods that change trunk sizes.

<details>
<summary>Smaller things</summary>

- Pedal bikes, the electric stand-up scooter and the mobility scooter are not included.
- On the Enduro and Sanchez you may need to take one step back after stowing a bag to see the buttons again.
- With visible bags on: the Ragno and the Nimbe have a box of their own, so nothing extra shows there. On some Sovereigns the bags are shown on top of their own cases.
- Tested in English only. The buttons use the game's own words, so they should follow your game's language.
- The bags in your own bikes are remembered in `BikeStash-bags.txt`, next to the mod. Deleting that file loses them.
- The outfits use a hook on one game function in memory, the one that says whether a model is a motorbike. It is not installed when you turn them off before starting the game.

</details>

## Every version
See [CHANGELOG.txt](CHANGELOG.txt).

## Does it change my game files?
No. It works only in memory while the game is running. No game files or save files are changed.

## Made with AI
I made this mod with a lot of help from AI (Claude), including the code. The ideas and playtesting are mine.

## Credits
- **korpsicle** - Real Garages VI (MIT): how the trunk menu decides what to show, and storage sizes
- **Maxello1** - kerosene-stash-bag (MIT): how an item is added, used to put remembered bags back
- **NaveeleaL** - VItamins / Merge Da Bags (MIT): how bag records are laid out and how bags are moved
- **0x000NULL (Ethan Aldrich)** - ViceHook (MIT): the plugin loader and SDK this mod is built on
- **DurtyFree** - gta-vi-data-dumps: the list of motorbikes
- **DarthPotato** - gta6-mod-research: how the game recognises the vehicles you own
- **letilav0** - VISE (MIT): the settings page uses its menu, and its plugin interface makes the mod work without ViceHook

## Build it yourself
You need Visual Studio 2022 with C++, CMake 3.21 or newer, and the ViceHook SDK (0.27.0 was used). `VICEHOOK_SDK` is the folder that has `inc` and `lib` in it.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DVICEHOOK_SDK="C:/path/to/the/sdk"
cmake --build build --config Release
```

The code is in `src`: `plugin.cpp` is the mod, `memory.h` remembers the bags in your own bikes, `additem.h` puts them back, `parked.h` keeps parked bikes, `items.h` is the Items page of the wheel, `sound.h` and `reach.h` the bag sound and the movement, `settings.h` and `menu.h` are the settings, `vise_menu_ext.h` is VISE's table for menu pages, `vise.h` its plugin interface.

## Use it in your own mod
BikeStash is MIT licensed: use, change and share it, also in your own mods, as long as you keep the licence text and credit matstar862. The licences of the code used are in [CREDITS-AND-LICENCES.txt](CREDITS-AND-LICENCES.txt), also in the download.

*Fan-made mod. Not affiliated with Rockstar Games or Take-Two.*
