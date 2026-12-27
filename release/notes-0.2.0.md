First release.

Puts Roleplaying in Skyrim (RoleRim) values back at game start when a later plugin reverted them: races, encounter zones, globals, numeric game settings, faction crime values and player starting skills. A later mod's own new values are left alone. See the README for requirements and settings.

The installer picks the DLL: **new** for Skyrim 1.6.1170 and newer (including 1.7.x), **older** for Skyrim VR and 1.6.1130 and older.

Testing: the new DLL loads on 1.7.104 and reads a 1161-plugin load order, which had nothing to restore. The restore decision was checked outside the game; writing values back has not been observed in game. The older DLL builds but has not been tested in game.
