// This file is part of mod-forever-ui.
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General
// Public License for more details.
//
// You should have received a copy of the GNU General Public License along
// with this program. If not, see <http://www.gnu.org/licenses/>.

// The two script functions of wxl-forever-ui, for client 3.3.5a build 12340.
//
// 3.3.5 Lua cannot tell which appearance choice (skin, face, hair style, hair color, facial
// hair) is applied, so ForeverUI could not number the choices or show the current color. The
// engine stores them, and these functions hand them out:
//   * CycleCharCustomization(setting, offset [, n]), character creation. The original returns
//     nothing; this one returns the index of the setting once changed (an offset of 0 changes
//     nothing and makes it a getter), then, when n is given, the name of choice n (hair style,
//     facial hair and skin), or nil.
//   * GetBarberShopStyleInfo(setting [, n]), barber. The original returns name, description,
//     cost and "is current"; this one adds the index of the current choice and, for the skin,
//     the face index (skins depend on the face). With n it returns only the name of choice n,
//     or nil.
// Names come from BarberShopStyle.dbc, in the client's language. Without the added argument
// the original values come first and are unchanged.
//
// These are the values tools/patcher/ForeverUIPatcher wrote into Wow.exe; the extension gives
// them without changing a byte of the game: each function calls the original at its address,
// then adds its values.

#pragma once

#include <cstdint>

namespace foreverui
{
    /// The original functions, at their address in Wow.exe.
    constexpr uintptr_t kCycleCharCustomization = 0x004E0B50;
    constexpr uintptr_t kGetBarberShopStyleInfo = 0x0052E850;

    /// Their bytes in an unchanged client: anything else (a patched Wow.exe, another build, a
    /// hook already there) and the extension stays out.
    bool OriginalsUnchanged(const char** which);

    int __cdecl CycleCharCustomization(void* state);
    int __cdecl GetBarberShopStyleInfo(void* state);
    /// ForeverUI_GetCharacterRace(index), character list: the race number of character index (1 for
    /// the first, as GetCharacterInfo), or nil. GetCharacterInfo gives the race's name and file only,
    /// which the peoples of both factions (races 44 to 51) share: the list needs the number to give
    /// a Horde character the Horde's sound and light (the byte GetCharacterInfo reads at +0x178).
    int __cdecl GetCharacterRace(void* state);
}
