# BikeStash

![BikeStash: stash bags on motorbikes](pictures/0-cover.jpg)

**Motorbikes can finally carry stash bags.**

In the normal game, motorbikes are left out: stash bags only go in vehicles with a trunk or a bed. BikeStash gives motorbikes the same storage, using the game's own buttons, bag list, bag values and movements, so it feels like it was always there.

## What it does
- Stand behind a motorbike and stow or take stash bags, just like at a car
- Uses the game's own STORAGE menu and STASH BAG panel, not a custom one
- Your bags stay in the bike while you ride
- Ride to a fence and sell straight from the bike
- The bike's map icon gets the game's own bag badge
- Your own registered bikes keep their bags, also after loading a save and when Scooter Bro brings them
- Works on all 19 motorbikes, from the little Aphid to the big Sovereign
- See your bags: up to two of them hang on the sides of the bike (can be turned off)
- A parked motorbike with bags in it stays where you left it (at most 4 bikes, can be turned off)
- No extra keys to learn. A few settings, in VISE's menu or in a small text file

## Both versions are in the download, install ONE
- **2 bags:** closer to the normal game
- **10 bags:** for big jobs

## Requirements
- Game build 1.0.2.1, offline story mode only
- ViceHook 0.27.0 or newer (tested with 0.34.0 on VIctory Suspect 2.3.0)
- VISE is optional, only for the settings page in its menu (made for 0.9.10)

## Installation
1. Back up your saves.
2. Install [ViceHook](https://github.com/0x000NULL/vicehook) if you don't have it.
3. Download `BikeStash-0.13.0.zip` from the [Releases](../../releases) page. Close the game and unzip it. Open the `2 bags` or the `10 bags` folder and copy `BikeStash.asi` and `BikeStash.ini` from it into your mods folder, the one that holds `ViceHook.dll`. To change version later, use the setting "Room for 10 bags" or change `bags` in `BikeStash.ini`.
4. Start the game.

**To remove it:** take your bags out of your bikes, close the game and delete `BikeStash.asi`, `BikeStash.ini` and `BikeStash-bags.txt`.

## Pictures
| | |
|---|---|
| ![Bags on the bike](pictures/1-bags-on-the-bike.jpg)<br>See your bags on the bike | ![Riding with bags](pictures/3-ride-with-bags.jpg)<br>They stay on while you ride |
| ![Storage, 10 bags](pictures/2-10-bags-storage.jpg)<br>The 10-bag version | ![Storage, 2 bags](pictures/6-main-2-bags-storage.jpg)<br>The 2-bag version |
| ![Selling to the fence](pictures/4-sell-to-fence.jpg)<br>Sell at the fence | ![The bag badge on the map](pictures/5-map-badge.jpg)<br>The bag badge on the map |

## How to use
1. Stand right behind a motorbike.
2. Press Y (controller) to open or close the storage.
3. Press X to stow a bag or open the bag list. As with a car, an empty bike only shows the list button once there is a bag in it.
4. To sell, ride the bike to a fence, get off and sell as usual.

## Settings
In the game: VISE's menu (Insert) > Extensions & Custom Menus > BikeStash. Without VISE: open `BikeStash.ini` with the game closed.
- **Show bags on the bike:** on or off
- **Keep parked bikes:** on or off
- **Room for 10 bags:** on for 10, off for 2. Counts from the next start of the game

## Please know
- **Bikes you don't own are not saved.** After loading a save the bike is gone, and so are its bags. Sell or move your bags first.
- **Registering a bike that already has bags in it?** Get off and on once afterwards. Until then the fence and the map don't see the bags.
- **The bag badge shows once you have ridden the bike.** After a long trip away, or when a bike is brought to you, ride it once to see it again.
- **Your own registered bikes keep their bags.** They are remembered in a small file next to the mod, `BikeStash-bags.txt`. Your save files are never changed. If you delete that file or remove the mod, only the bags left in your own bikes are gone.
- Pedal bikes, the electric stand-up scooter and the mobility scooter are not included.
- On the Enduro and Sanchez you may need to take one step back after stowing a bag to see the buttons again.
- Tested in English only. The buttons use the game's own words, so they should follow your game's language.
- **Updating the mod?** Take the bags out of your own bikes first. Bags left in them may be lost.
- Changing from the 10-bag to the 2-bag version? Take bags 3 to 10 out of your own bikes first, or they are gone.
- The Ragno and the Nimbe carry bags too, but you don't see them: those two have a box of their own.
- Some Sovereigns have cases of their own. For now the bags are shown on top of them.
- Not tested yet: storing a bike in a garage, keyboard, dying, being arrested or being thrown off with bags on the bike, and use together with mods that change trunk sizes.

## Every version
See [CHANGELOG.txt](CHANGELOG.txt).

## Does it change my game files?
No. It only changes values in memory while the game is running, and puts back what it changed on your bikes. No game files or save files are included or edited.

## Made with AI
I made this mod with a lot of help from AI (Claude), including the code. The ideas and playtesting are mine.

## Credits
- **korpsicle** - Real Garages VI (MIT): how the trunk menu decides what to show, and storage sizes
- **Maxello1** - kerosene-stash-bag (MIT): how an item is added, used to put remembered bags back
- **NaveeleaL** - VItamins / Merge Da Bags (MIT): how bag records are laid out and how bags are moved
- **0x000NULL (Ethan Aldrich)** - ViceHook (MIT): the plugin loader and SDK this mod is built on
- **DurtyFree** - gta-vi-data-dumps: the list of motorbikes
- **DarthPotato** - gta6-mod-research: how the game recognises the vehicles you own, which made selling from your own bike possible
- **letilav0** - VISE (MIT): the settings page uses its menu; it also pointed the way to the game function that sets button text

The licences of the code used are in [CREDITS-AND-LICENCES.txt](CREDITS-AND-LICENCES.txt), also in the download.

## Build it yourself
You need Visual Studio 2022 with C++, CMake 3.21 or newer, and the ViceHook SDK (0.27.0 was used). `VICEHOOK_SDK` is the folder that has `inc` and `lib` in it.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DVICEHOOK_SDK="C:/path/to/the/sdk"
cmake --build build --config Release
```

The code is in `src`: `plugin.cpp` is the mod, `memory.h` remembers the bags in your own bikes, `additem.h` puts them back, `parked.h` keeps parked bikes, `settings.h` and `menu.h` are the settings, `vise_menu_ext.h` is VISE's table for menu pages.

## Use it in your own mod
Yes, please do. BikeStash is released under the MIT licence: you can use, change and share it, also in your own mods, as long as you keep the licence text and credit matstar862. A link back here is appreciated.

*Fan-made mod. Not affiliated with Rockstar Games or Take-Two.*
