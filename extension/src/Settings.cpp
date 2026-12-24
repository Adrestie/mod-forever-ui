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

#include "Settings.hpp"

#include "../include/ForeverSettings.h"

#include <cstddef>
#include <cstring>

// A Lua error raised in a call below unwinds through these functions (longjmp): nothing with a
// destructor may live in their frames.

namespace foreverui::settings
{
    namespace
    {
        template <class Fn> Fn At(uintptr_t address) { return reinterpret_cast<Fn>(address); }

        int         IsNumber(void* L, int i)           { return At<int(__cdecl*)(void*, int)>(0x0084DF20)(L, i); }
        int         IsString(void* L, int i)           { return At<int(__cdecl*)(void*, int)>(0x0084DF60)(L, i); }
        double      ToNumber(void* L, int i)           { return At<double(__cdecl*)(void*, int)>(0x0084E030)(L, i); }
        const char* ToString(void* L, int i)           { return At<const char*(__cdecl*)(void*, int, size_t*)>(0x0084E0E0)(L, i, nullptr); }
        void        PushNumber(void* L, double v)      { At<void(__cdecl*)(void*, double)>(0x0084E2A0)(L, v); }
        void        PushNil(void* L)                   { At<void(__cdecl*)(void*)>(0x0084E280)(L); }
        void        PushRaw(void* L, const char* s)    { At<void(__cdecl*)(void*, const char*)>(0x0084E350)(L, s); }
        void        PushString(void* L, const char* s) { if (s) PushRaw(L, s); else PushNil(L); }

        GetInterfaceFn g_get = nullptr;

        /// Field f of a structure the extension declared structSize bytes long.
        template <class T, class M> bool Has(const T* p, M T::* f)
        {
            const size_t end = reinterpret_cast<size_t>(&(static_cast<const T*>(nullptr)->*f)) + sizeof(M);
            return p && p->structSize >= end;
        }

        /// The extension named by argument 1, or null.
        const ForeverSettingsApi* Api(void* L)
        {
            if (!g_get || !IsString(L, 1) || IsNumber(L, 1)) return nullptr;
            const char* id = ToString(L, 1);
            if (!id) return nullptr;
            char name[64] = FOREVER_SETTINGS_PREFIX;
            size_t n = std::strlen(name), k = 0;
            for (; id[k]; ++k)
            {
                const char c = id[k];
                const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
                if (!ok || k >= 32) return nullptr;
                name[n + k] = c;
            }
            if (k == 0) return nullptr;
            name[n + k] = 0;
            const auto* api = static_cast<const ForeverSettingsApi*>(g_get(name, FOREVER_SETTINGS_VERSION));
            if (!api || !Has(api, &ForeverSettingsApi::Revision) || !api->Count || !api->Describe || !api->Get || !api->Set)
                return nullptr;
            return api;
        }

        /// Setting i (argument 2, from 1) of api, or null.
        const ForeverSetting* At1(void* L, const ForeverSettingsApi* api, int arg)
        {
            if (!IsNumber(L, arg)) return nullptr;
            const double i = ToNumber(L, arg);
            const int count = api->Count();
            if (!(i >= 1) || !(i <= count) || i != double(int(i))) return nullptr;
            const ForeverSetting* s = api->Describe(int(i) - 1);
            return (s && Has(s, &ForeverSetting::flags) && s->key) ? s : nullptr;
        }
    }

    void Init(GetInterfaceFn getInterface) { g_get = getInterface; }

    int __cdecl LuaInfo(void* L)
    {
        const ForeverSettingsApi* api = Api(L);
        if (!api) { PushNil(L); return 1; }
        PushString(L, api->title ? api->title : "");
        PushNumber(L, api->Count());
        PushNumber(L, api->Revision ? double(api->Revision()) : 0.0);
        return 3;
    }

    int __cdecl LuaSetting(void* L)
    {
        const ForeverSettingsApi* api = Api(L);
        const ForeverSetting* s = api ? At1(L, api, 2) : nullptr;
        if (!s) { PushNil(L); return 1; }
        PushRaw(L, s->key);
        PushString(L, s->label ? s->label : s->key);
        PushString(L, s->tooltip);
        PushNumber(L, s->type);
        PushNumber(L, s->min);
        PushNumber(L, s->max);
        PushNumber(L, s->step);
        PushNumber(L, s->def);
        PushNumber(L, api->Get(s->key));
        PushNumber(L, s->restart);
        PushNumber(L, s->category);
        PushString(L, s->group);
        PushNumber(L, s->level);
        PushString(L, s->needs);
        if (s->flags & FOREVER_FLAG_DERIVED) PushNumber(L, 1); else PushNil(L);
        PushString(L, api->Status ? api->Status(s->key) : nullptr);
        PushNumber(L, (s->type == FOREVER_TYPE_LIST && s->choices) ? s->choiceCount : 0);
        return 17;
    }

    int __cdecl LuaChoice(void* L)
    {
        const ForeverSettingsApi* api = Api(L);
        const ForeverSetting* s = api ? At1(L, api, 2) : nullptr;
        if (!s || s->type != FOREVER_TYPE_LIST || !s->choices || !IsNumber(L, 3)) { PushNil(L); return 1; }
        const double n = ToNumber(L, 3);
        if (!(n >= 1) || !(n <= s->choiceCount) || n != double(int(n))) { PushNil(L); return 1; }
        PushString(L, s->choices[int(n) - 1]);
        return 1;
    }

    int __cdecl LuaSet(void* L)
    {
        const ForeverSettingsApi* api = Api(L);
        if (!api || !IsString(L, 2) || IsNumber(L, 2) || !IsNumber(L, 3)) { PushNil(L); return 1; }
        const char* key = ToString(L, 2);
        if (!key) { PushNil(L); return 1; }
        // only a key the extension describes
        bool known = false;
        for (int i = 0, n = api->Count(); i < n && !known; ++i)
        {
            const ForeverSetting* s = api->Describe(i);
            known = s && s->key && !std::strcmp(s->key, key);
        }
        if (!known) { PushNil(L); return 1; }
        const int ok = api->Set(key, float(ToNumber(L, 3)));
        if (ok) PushNumber(L, 1); else PushNil(L);
        PushNumber(L, api->Get(key));
        return 2;
    }

    int __cdecl LuaSave(void* L)
    {
        const ForeverSettingsApi* api = Api(L);
        if (!api || !api->Save) { PushNil(L); return 1; }
        api->Save();
        PushNumber(L, 1);
        return 1;
    }
}
