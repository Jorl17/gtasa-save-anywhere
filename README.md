# Save Anywhere

Hold both sticks of your controller down (L3 and R3) to open the save menu anywhere outdoors, not only in a safehouse. When you load the save, CJ is back at the same place.

This is one part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). If you have the Steam or the Rockstar version, downgrade it to 1.0 US first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- A controller that works in the game, for example through [GInput](https://silentsblog.com/mods/gta-sa/#ginput).
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), to build the add-on. There is no finished file to download yet.

## Install

1. Install everything under "What you need".
2. Download this repository and build the add-on, see [Build and tests](#build-and-tests). You get the file `AppRecipes.SaveAnywhere.asi`.
3. Close the game. Make a new folder in `modloader`, for example `modloader/Save Anywhere`, and copy `AppRecipes.SaveAnywhere.asi` and `AppRecipes.SaveAnywhere.ini` into it.
4. Start the game. Then open `AppRecipes.SaveAnywhere.log`, which is in the same folder. The line `1.1.0 on.` means that the add-on works.

To remove the add-on, delete that folder.

I normally install my whole game with [App Recipes](https://github.com/Jorl17/app-recipes), my personal installer. You do not need it here.

## Settings

`HoldMilliseconds` in `AppRecipes.SaveAnywhere.ini` is how long you have to hold both sticks, in thousandths of a second. The normal value is 500, which is half a second.

## How it works

**When you can save.** CJ must be on foot, outdoors and standing on the ground. You cannot save during a mission, a gang war or a cutscene. The help box then shows the reason.

**The menu.** We set the same flag that the scripts of the safehouses set. The save contains the exact position of CJ.

**No sleep.** Before a save in a safehouse is written, six hours pass, the health is refilled and the wanted level is cleared, as if CJ had slept. For a save with the buttons we leave this out and run only the part that keeps the save clean.

**The colours of the gang territories.** The original game has a mistake that appears only with such saves. After loading, the colours of the territories on the map are hidden while gang wars are on, until a mission brings them back. A save from a safehouse contains a running mission, so nobody notices it there. We correct the call that makes this mistake.

### Addresses in gta_sa.exe 1.0 US

We read, call or change these addresses:

| Address | Name in the source | What it is |
|---|---|---|
| `0x455470` | `REMOVE_PICKUP_OBJECTS` | CPickups::RemovePickupObjects |
| `0x53C500` | `TIDY_UP_MEMORY` | CGame::TidyUpMemory(bool, bool), cdecl |
| `0x53E981` | `GAME_PROCESS_CALL` | in Idle: call CGame::Process |
| `0x556B10` | `ROPES_SHUTDOWN` | CRopes::Shutdown |
| `0x588BE0` | `SET_HELP_MESSAGE` | CHud::SetHelpMessage(text, quick, permanent, add to brief), cdecl |
| `0x618F3B` | `COLOURS_AFTER_LOAD_CALL` | call CTheZones::FillZonesWithGangColours, after a save is loaded |
| `0x61907A` | `BEFORE_SAVE_CALL` | call CGenericGameStorage::DoGameSpecificStuffBeforeSave |
| `0x96AB64` | `GANG_WAR_STATE` | CGangWars::State, 0 when there is no war (int) |
| `0x96AB90` | `GANG_WARS_ACTIVE` | CGangWars::bGangWarsActive (bool) |
| `0xA476AC` | `ON_MISSION_OFFSET` | CTheScripts::OnAMissionFlag: offset in the script space (int) |
| `0xA49960` | `SCRIPT_SPACE` | the variables of the scripts |
| `0xB5F851` | `CUTSCENE_RUNNING` | CCutsceneMgr::ms_running (bool) |
| `0xB6F5F0` | `PLAYER_PED` | FindPlayerPed(0), NULL before a game is loaded |
| `0xB73458` | `PAD0` | CPad::Pads[0], which starts with the state of the buttons (shorts) |
| `0xB7CB48` | `CODE_PAUSE` | CTimer::m_CodePause (bool) |
| `0xB7CB49` | `USER_PAUSE` | CTimer::m_UserPause (bool) |
| `0xBA1DE8` | `ZONE_INFO_COUNT` | CTheZones::TotalNumberOfZoneInfos (unsigned short) |
| `0xBA1DF0` | `ZONE_INFO` | CTheZones::ZoneInfoArray |
| `0xBA67A4` | `MENU_ACTIVE` | FrontEndMenuManager.m_bMenuActive (bool) |
| `0xBA67A7` | `OPEN_SAVE_MENU` | FrontEndMenuManager: the save menu opens in the next frame (bool) |

## Build and tests

Put the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) in `PATH` and run this in a shell such as [Git Bash](https://git-scm.com/downloads):

    sh build.sh

`build.sh` builds only the add-on.

The test runs the frame loop and the save function of your own `gta_sa.exe` with stand-ins for the functions that they call. It does not start the game. Build and run it like this:

    i686-w64-mingw32-clang -O1 -static -Wl,--image-base=0x400000,--no-dynamicbase -o test_save.exe test_save.c
    test_save.exe <gta_sa.exe>

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods belong to their authors. This project has no connection to them.
