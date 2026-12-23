# wxl-forever-ui

A [WarcraftXL](https://github.com/WarcraftXL/core) extension for client 3.3.5a (build 12340). It lets ForeverUI number the appearance choices at character creation and at the barber, and show their names and the current colour. It replaces the former `ForeverUIPatcher.exe` (removed from the repository; its last version is in the git history): same values, and `Wow.exe` is not changed.

## What it gives

| Function | Original | With the extension |
|---|---|---|
| `CycleCharCustomization(setting, offset [, n])` | returns nothing | the setting's index once changed (an offset of 0 changes nothing); with `n`, also the name of choice `n` (skin, hair style, facial hair) or nil |
| `GetBarberShopStyleInfo(setting [, n])` | name, description, cost, is current | the same four, then the index of the current choice, and for the skin the face index; with `n`, only the name of choice `n` or nil |

It also frames the character creation screen (Maitre, 23/12/2026; v3 after his screenshots of 03:08-03:14): each race and sex at a set real height on screen, feet at 0.23 of the screen height, above the class bar. The view is tilted, the camera keeps its height: the target's z is lowered in the camera object for the call to 0x4BF0C0 only (the game points its view from the camera's fields +0x3C/+0x64; the frame's copy of property 8 is never used). The scenes and races Maitre validated (Dwarf and BloodElf scenes; dwarves, dark irons, gnomes, mechagnomes, blood elves, nightbornes) keep exactly what b4f2d02 showed. See `src/Framing.hpp`; the values (`src/FramingTable.hpp`) are written by `framing/framing_table.py` from `framing/heights.json`, `framing/calage.json` (wanted heights, the measured gap per race, frozen values) and the client's scenes. A race or sex outside the table, an unknown scene, or code that is not the original leaves the framing as the game has it. An optional `cadrage.txt` beside the DLL is read at each change of race, sex, class or appearance: `taille = 1.0` (all sizes, 0.7 to 1.4), `taille.<race>.<sex> = 1.0` (one race and sex, 0.5 to 2.0, sex 0 or 1), `pieds = 0.23` (feet height on screen, 0.15 to 0.45) and `pieds.<Scene> = 0.23` (one scene: Human, Orc, NightElf, Scourge, Tauren, Draenei; frozen scenes ignore it). `tour.<Scene> = 0` turns a decor (degrees, -45 to 45): the eye around the character, the character with it. In the character list each race has its own Midnight decor (`Select_ui_<race>`, 23/12/2026): the eye moves forward so the character keeps today's place and size; where that would show the decor's edge the eye moves less and the character is drawn larger (at most 1.3: Kul Tiran 61 % of today's size, zandalari 85 %, mechagnome 89 %), the Lightforged's feet are higher (94 %), the worgen's view and character turn 16° (0x4E2E70, the list's facing, is hooked to place the selected character). The interface's ForeverUI_SetDecor only notes the decor and touches no model, as it runs during the change of screen; the character is placed by the game's own call of 0x4E2E70 or at the first drawing of the list's camera, after checking the index, the list entry and its model.

Names come from `BarberShopStyle.dbc`, in the client's language, for every race the client knows. Called as before, both functions give the original values first, unchanged.

## How it works

Nothing in the game is patched. The extension registers two script functions under the names of the originals, which they call at their address before adding their values. It goes through two points WarcraftXL shares between extensions: the interface load (`FrameXML_CreateFrames`, 0x814340), so the functions are in place on the login screens, in the game, after each `/reload` and each return to the character list; and the check of script callbacks (0x86B5A0), which lets these two through.

At load it compares the two original functions with their bytes in an unchanged client. If they differ (a `Wow.exe` patched by ForeverUIPatcher, another build, a hook already there) it does nothing and says so in `Logs\wxl-core.log`.

## Install

1. Close the game.
2. Copy `wxl-forever-ui.dll` and `wxl.json` into `Extensions\wxl-forever-ui\` in the game folder (WarcraftXL must be installed).
3. A `Wow.exe` patched by the former ForeverUIPatcher already gives these values: the extension then stays out. Put back the copy the patcher saved, `Wow.exe.foreverui.bak`, game closed, to use the extension.

Uninstall: game closed, remove the folder.

## Build and check

- `build.bat` (Visual Studio 2022 Build Tools, x86) builds `wxl-forever-ui.dll` and `obj\bench.exe`.
- `obj\bench.exe extension <Wow.exe>` runs the extension's functions over the real code of an unchanged `Wow.exe`, outside the game: the Lua calls and the routines around them are sent to fakes. `obj\bench.exe patch <patched Wow.exe>` runs the patched functions the same way. The two outputs (4232 cases: every setting, offset and choice, barber open or closed, skin allowed or not, with and without an appearance) must be identical. `obj\bench.exe framing <Wow.exe>` checks the framing over the real code: the scale of the 44 races and sexes of the table, races and sexes outside it, no model, a changed byte in each hooked function, and the view per scene (the frozen scenes' values equal b4f2d02's; the position lowered only in frozen scenes, the target's copy never; the tilt only for the creation frame's camera, at a known scene's position and target at the same scale, given back after the call), and the setting lines with their bounds.
