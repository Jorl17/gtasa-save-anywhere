# Save Anywhere

Hold L3 and R3 to save away from a safehouse.

An add-on for GTA San Andreas. It is part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game. That repository lists all the parts.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). Other versions have other addresses, and Steam and Rockstar copies must be downgraded first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- A controller that the game knows, for example through [GInput](https://silentsblog.com/mods/gta-sa/#ginput).

## Install

1. Install everything under "What you need".
2. Build the add-on, see "Build". There are no ready builds here yet.
3. Close the game and put the `.asi` file and the `.ini` file into a new folder in `modloader`, for example `modloader/Save Anywhere/`.
4. Start the game. The `.log` file next to the add-on says whether it works. To remove the add-on, delete the files again.

I install my own setup with [App Recipes](https://github.com/Jorl17/app-recipes), my personal tool that puts a whole modded game together from a recipe. You do not need it for this add-on.

## How it works

AppRecipes.SaveAnywhere.asi: hold L3 and R3 to open the save menu of GTA San Andreas 1.0 US away from a safehouse.

We open the menu with the flag that the scripts of the safehouses set. A save contains the exact position of CJ, so
the player comes back to the same place when loading it.

Before the game writes a save, it lets six hours pass, refills the health and clears the wanted level, as if CJ had
slept. For a save opened with the buttons we do only the part that keeps the save clean.

We also correct a mistake in the code that the game runs after it loads a save, which hides the colours of the gang
territories while gang wars are on. A mission brings them back. A safehouse save contains a running mission, so the
mistake is only visible after loading a save made elsewhere.

## Addresses

What we read, call or change in `gta_sa.exe` 1.0 US, with the names from the source:

| Address | Name | |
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
| `0xA49960` | `SCRIPT_SPACE` |  |
| `0xB5F851` | `CUTSCENE_RUNNING` | CCutsceneMgr::ms_running (bool) |
| `0xB6F5F0` | `PLAYER_PED` | FindPlayerPed(0), NULL before a game is loaded |
| `0xB73458` | `PAD0` | CPad::Pads[0], which starts with the state of the buttons (shorts) |
| `0xB7CB48` | `CODE_PAUSE` | CTimer::m_CodePause (bool) |
| `0xB7CB49` | `USER_PAUSE` | CTimer::m_UserPause (bool) |
| `0xBA1DE8` | `ZONE_INFO_COUNT` | CTheZones::TotalNumberOfZoneInfos (unsigned short) |
| `0xBA1DF0` | `ZONE_INFO` | CTheZones::ZoneInfoArray |
| `0xBA67A4` | `MENU_ACTIVE` | FrontEndMenuManager.m_bMenuActive (bool) |
| `0xBA67A7` | `OPEN_SAVE_MENU` | FrontEndMenuManager: the save menu opens in the next frame (bool) |

## Settings

`AppRecipes.SaveAnywhere.ini` has the settings, each with an explanation.

## Build

`sh build.sh`, with the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (i686) in `PATH`.

Tests: `test_save.c`. The comment at the top of each one says how to run it.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods to their authors. This project has no connection to them.
