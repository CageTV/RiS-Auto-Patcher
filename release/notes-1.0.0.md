Version 1.0.0.

Puts Roleplaying in Skyrim (RoleRim) values back at game start when a later plugin reverted them: races, encounter zones, globals, numeric game settings, faction crime values and player starting skills. A later mod's own new values are left alone. The patching code is the same as in 0.2.0. See the README for requirements and settings.

The installer picks the DLL: **new** for Skyrim 1.6.1170 and newer (including 1.7.x), **older** for Skyrim VR and 1.6.1130 and older.

**Tested:** in game on 1.7.104, a reverted global and a reverted game setting were both restored (run on an earlier build with the same patching code).

**Not tested in game:** writing back race, encounter zone, faction and player skill values, and the older DLL.

**Known limit:** saves keep their own copy of globals, so on an existing save a restored global may be replaced by the saved value.
