# RiS Auto Patcher

An SKSE plugin for **Roleplaying in Skyrim** (the `RoleRim - *.esp` plugins). When a plugin later in your load order puts an older value back over a RoleRim change, this puts the RoleRim value back while the game loads. No patch ESP, no Papyrus, no MCM; nothing is written to your plugins or your save by it.

## What it watches
* Races: skill bonuses, height, weight, starting health / magicka / stamina, carry weight, regeneration, unarmed damage and reach, race spells
* Encounter zones: rank, minimum and maximum level, flags
* Globals and numeric game settings
* Faction crime values
* The player's starting skills

A value is restored only when the winning plugin holds a value from **before** RoleRim. A later mod that sets its own new value is left alone (set `bForce = true` to make RoleRim always win).

## Requirements
SKSE64, Address Library for SKSE Plugins, and the Roleplaying in Skyrim modules you use.

Optional lineage names: also needs NPCs Names Distributor, SPID, RoleRim - Lineages, and the *Ashlander Nomads Names* and *Reachmen Tribes Names* name sets. It gives those names to Ashlander Dunmer and Reachfolk Breton lineages only.

## Install
Install the zip with your mod manager. The installer asks which DLL to use:
* **New**: Skyrim SE/AE 1.6.1170 and newer, including 1.7.x
* **Older**: Skyrim VR and 1.6.1130 and older

## Settings and log
`Data/SKSE/Plugins/RiSPatcher.ini` (read once at game start). `bDryRun = true` only logs what would change.
Results: `Documents/My Games/Skyrim Special Edition/SKSE/RiSPatcher.log`, one line per restored or kept value and a summary.

## Testing status
* New DLL, in game on 1.7.104: with a test plugin that reverted `CarriageCost` and `fBarterMax`, both were restored (2 restored, 0 failed; 797 records watched over 1164 plugins). This was run on an earlier build with the same patching code.
* Race, encounter zone, faction and player skill values are picked up by the offline check, but writing them back has not been checked in game.
* Older DLL: builds, **not tested in game** on any version.

## Known limit
Saves keep their own copy of globals, so on an existing save a restored global may be replaced by the saved value. Game settings are not saved and apply to every save.

## Build
* New: `build.cmd` (needs a checkout of alandtse/CommonLibSSE-NG; pass `-DCOMMONLIB_DIR=<path>` if it is not at the default).
* Older: `legacy\build.cmd` (CommonLibSSE-NG through vcpkg).
* `tools/check.cpp`: runs the decisions against a list of plugins without the game.

## Licence
GNU GPL v3 or later. See LICENSE.txt and NOTICE.txt.
