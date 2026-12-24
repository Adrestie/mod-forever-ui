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

// The settings other extensions publish (include/ForeverSettings.h), handed to the interface's
// "Rendu" tab. Each function looks the extension up when called (GetInterface), so load order does
// not matter; an absent extension, or one that publishes another version, answers nil.
//   ForeverUI_SettingsInfo(ext)            -> title, count, revision | nil
//   ForeverUI_Setting(ext, i)              -> key, label, tooltip, type, min, max, step, def, value,
//                                             restart, category, group, level, needs, derived,
//                                             status, choiceCount | nil   (i from 1)
//   ForeverUI_SettingChoice(ext, i, n)     -> label of choice n (from 1) | nil
//   ForeverUI_SetSetting(ext, key, value)  -> 1 | nil (refused), then the value kept (Get)
//   ForeverUI_SaveSettings(ext)            -> 1 | nil
// ext: the id after "forever.settings." (letters, digits, '_', at most 32).

#pragma once

#include <cstdint>

namespace foreverui::settings
{
    using GetInterfaceFn = void*(__cdecl*)(const char* name, uint32_t version);

    /// The core's GetInterface (or the bench's fake); without it every function answers nil.
    void Init(GetInterfaceFn getInterface);

    int __cdecl LuaInfo(void* state);
    int __cdecl LuaSetting(void* state);
    int __cdecl LuaChoice(void* state);
    int __cdecl LuaSet(void* state);
    int __cdecl LuaSave(void* state);
}
