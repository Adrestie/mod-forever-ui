# mod-forever-ui

The modern World of Warcraft interface (the "camelot" client), rebuilt for a 3.3.5a client: an addon, its art, the login screens, and a small server part for the statistics.

## Key features

- Unit frames, bars, minimap, chat, tooltips, buffs, quest tracker: the whole screen in the modern look.
- Nearly every window: bags, character sheet, spellbook, talents, map and quest log, social, group finder, auction house, mail, professions, barber...
- The login screens: login, character select and creation, realm list, AddOns list.
- Customize UI: move and resize every element on a grid, with snapping.
- With a server: 18 statistics of the modern client in the Statistics tab.
- Texts in English, French, German, Spanish and Russian.

## Dependencies

| Dependency | For |
|---|---|
| [AzerothCore](https://github.com/azerothcore/azerothcore-wotlk) (WotLK 3.3.5a) | optional: the 18 statistics, only if you run the server |
| [mod-pvp-titles-ext](https://github.com/Adrestie/mod-pvp-titles-ext) | optional: rank thresholds and the Dishonored state in the PvP tab |
| [WarcraftXL](https://github.com/VIXAL-OS/wxl-core) (WXL: `Wow.exe` 3.3.5a build 12340 loading `WarcraftXL.dll`, extension ABI 1.1) | optional: the `wxl-forever-ui` extension, copied into `Extensions\wxl-forever-ui\` of the game folder, numbers the appearance choices at character creation and at the barber and shows their names. Without it everything else works: each setting shows only its name, and its arrows step through the choices without numbers or names |

## How to install

1. Download `installer.exe` from the [WoW-mods-installer releases](https://github.com/Adrestie/WoW-mods-installer/releases).
2. Close the game, and stop the worldserver if you run it.
3. Run `installer.exe`, give it this folder and the game folder (and the worldserver and MySQL folders only if you run the server), click **Check**, then **Install**.
4. Start the game and check that **ForeverUI** is enabled in the AddOns list. Nothing to rebuild.
5. Optional, with [WarcraftXL](https://github.com/VIXAL-OS/wxl-core): copy `extension/wxl-forever-ui.dll` and `extension/wxl.json` into `Extensions\wxl-forever-ui\` in the game folder, game closed, so that character creation and the barber number the choices and list them by name (see `extension/README.md`). `Wow.exe` is not changed.

## How to update

Same steps with the new version's folder, choosing **Update** instead of **Install**.

## How to uninstall

Same steps, choosing **Remove**, then remove `Extensions\wxl-forever-ui\` if you added it. The former `Wow.exe` patch (`ForeverUIPatcher.exe`) is no longer provided: if you used it, game closed, put back the copy it saved, `Wow.exe.foreverui.bak`, in place of `Wow.exe` (if WarcraftXL was installed after the patch, install it again), or run the patcher of an earlier release with **Restore**. The `wxl-forever-ui` extension stays out while `Wow.exe` is still patched, and says so in `Logs\wxl-core.log`. The addon's settings stay in `WTF\Account\<account>\SavedVariables\ForeverUI.lua`.

## Commands

| Command | |
|---|---|
| `/fui` | Customize UI (also Esc > Customize UI, or `/foreverui`) |
| `/fui reset` | puts every element back to default |
