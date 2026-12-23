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

#include "Functions.hpp"

#include <cmath>
#include <cstring>

// A Lua error raised in a call below unwinds through these functions (longjmp): nothing with a
// destructor may live in their frames.

namespace foreverui
{
    namespace
    {
        // --- the game's Lua (lua_*, all __cdecl) ---------------------------------------------------
        template <class Fn> Fn At(uintptr_t address) { return reinterpret_cast<Fn>(address); }

        int    IsNumber(void* L, int i)               { return At<int(__cdecl*)(void*, int)>(0x0084DF20)(L, i); }
        double ToNumber(void* L, int i)               { return At<double(__cdecl*)(void*, int)>(0x0084E030)(L, i); }
        void   PushNumber(void* L, double v)          { At<void(__cdecl*)(void*, double)>(0x0084E2A0)(L, v); }
        void   PushNil(void* L)                       { At<void(__cdecl*)(void*)>(0x0084E280)(L); }
        void   PushString(void* L, const char* s)     { At<void(__cdecl*)(void*, const char*)>(0x0084E350)(L, s); }

        // --- the game's data -------------------------------------------------------------------------
        /// The player being built on the creation screen: its appearance object, or null.
        const uint8_t* CreationAppearance() { return *reinterpret_cast<const uint8_t* const*>(0x00B6B1A0); }

        /// The active player (CGPlayer), or null.
        const uint8_t* ActivePlayer() { return At<const uint8_t*(__cdecl*)()>(0x004038F0)(); }

        /// The barber shop is open (the original answers nothing otherwise).
        bool BarberOpen() { return *reinterpret_cast<const uint8_t*>(0x00BD19B8) != 0; }

        /// The skin can change at this barber (the original answers nothing for it otherwise).
        bool BarberSkin() { return *reinterpret_cast<const uint32_t*>(0x00BD19B4) != 0; }

        /// The barber's lookup of a BarberShopStyle row (type, race, sex, number): the node of its
        /// table that holds the row at +8, or null.
        const uint8_t* BarberStyle(int type, int race, int sex, int number)
        {
            const uint8_t* node = At<const uint8_t*(__cdecl*)(int, int, int, int)>(0x0052F760)(type, race, sex, number);
            return node ? *reinterpret_cast<const uint8_t* const*>(node + 8) : nullptr;
        }

        /// BarberShopStyle.dbc as loaded: row count and 0x20-byte rows (+4 type, +8 name, +0x14
        /// race, +0x18 sex or -1, +0x1C number).
        int            StyleCount() { return *reinterpret_cast<const int*>(0x00AD3238); }
        const uint8_t* StyleRows()  { return *reinterpret_cast<const uint8_t* const*>(0x00AD324C); }

        int32_t Int(const uint8_t* p, int offset) { return *reinterpret_cast<const int32_t*>(p + offset); }

        /// Where the appearance object keeps each setting's index. Creation, in the order of its
        /// settings (skin, face, hair style, hair color, facial hair; the order of the creation
        /// packet); barber, in the order of its own (hair style, hair color, facial hair, skin).
        constexpr int kCreationField[5] = { 0x28, 0x2C, 0x34, 0x24, 0x30 };
        constexpr int kBarberField[4]   = { 0x34, 0x24, 0x30, 0x28 };
        constexpr int kFaceField        = 0x2C;

        /// BarberShopStyle type of each creation setting; -1: no names (face, hair color).
        constexpr int kCreationStyleType[5] = { 3, -1, 0, -1, 2 };

        /// The setting argument, as the originals read it: truncated, minus one.
        int Setting(void* L) { return int(int64_t(ToNumber(L, 1))) - 1; }

        /// A choice number, as the patch read it: rounded to the nearest, ties to even.
        int Choice(void* L, int i) { return int(std::nearbyint(ToNumber(L, i))); }

        using LuaFunction = int(__cdecl*)(void*);

        const uint8_t kCycleOriginal[] = {
            0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C, 0x57, 0x8B, 0x7D, 0x08, 0x6A, 0x01, 0x57, 0xE8, 0xBE, 0xD3,
            0x36, 0x00, 0x83, 0xC4, 0x08, 0x85, 0xC0, 0x74, 0x55, 0x6A, 0x02, 0x57, 0xE8, 0xAF, 0xD3, 0x36,
            0x00, 0x83, 0xC4, 0x08, 0x85, 0xC0, 0x74, 0x46, 0x56, 0x6A, 0x01, 0x57, 0xE8, 0xAF, 0xD4, 0x36,
            0x00, 0xD9, 0x7D, 0xFE, 0x0F, 0xB7, 0x45, 0xFE, 0x0D, 0x00, 0x0C, 0x00, 0x00, 0x89, 0x45, 0xF8,
            0x6A, 0x02, 0x57, 0xD9, 0x6D, 0xF8, 0xDF, 0x7D, 0xF4, 0x8B, 0x75, 0xF4, 0x83, 0xEE, 0x01, 0xD9,
            0x6D, 0xFE, 0xE8, 0x89, 0xD4, 0x36, 0x00, 0xE8, 0x14, 0xAE, 0x3A, 0x00, 0x50, 0x56, 0xE8, 0x3D,
            0xF6, 0xFF, 0xFF, 0x83, 0xC4, 0x18, 0x5E, 0x33, 0xC0, 0x5F, 0x8B, 0xE5, 0x5D, 0xC3
        };
        const uint8_t kBarberOriginal[] = {
            0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C, 0x80, 0x3D, 0xB8, 0x19, 0xBD, 0x00, 0x00, 0x75, 0x06, 0x33,
            0xC0, 0x8B, 0xE5, 0x5D, 0xC3, 0x56, 0x8B, 0x75, 0x08, 0x6A, 0x01, 0x56, 0xE8, 0xAF, 0xF6, 0x31,
            0x00, 0x83, 0xC4, 0x08, 0x85, 0xC0, 0x75, 0x15, 0x68, 0x50, 0x81, 0xA0, 0x00, 0x56, 0xE8, 0xFD,
            0x09, 0x32, 0x00, 0x83, 0xC4, 0x08, 0x33, 0xC0, 0x5E, 0x8B, 0xE5, 0x5D, 0xC3, 0x53, 0x6A, 0x01,
            0x56, 0xE8, 0x9A, 0xF7, 0x31, 0x00, 0xD9, 0x7D, 0xFE, 0x0F, 0xB7, 0x45, 0xFE, 0x0D, 0x00, 0x0C,
            0x00, 0x00, 0x89, 0x45, 0xF8, 0x83, 0xC4, 0x08, 0xD9, 0x6D, 0xF8, 0xDF, 0x7D, 0xF4, 0x8B, 0x5D,
            0xF4, 0x83, 0xEB, 0x01, 0x83, 0xFB, 0x03, 0xD9, 0x6D, 0xFE, 0x77, 0x0B, 0x75, 0x11, 0x83, 0x3D,
            0xB4, 0x19, 0xBD, 0x00, 0x00, 0x75, 0x4C, 0x5B, 0x33, 0xC0, 0x5E, 0x8B, 0xE5, 0x5D, 0xC3, 0x83,
            0xFB, 0x01, 0x75, 0x3F, 0x56, 0xE8, 0xA6, 0xF9, 0x31, 0x00, 0x56, 0xE8, 0xA0, 0xF9, 0x31, 0x00,
            0xE8, 0x0B, 0x50, 0xED, 0xFF, 0x05, 0xD0, 0x00, 0x00, 0x00, 0x8B, 0x00, 0x8B, 0x80, 0xC0, 0x00,
            0x00, 0x00, 0x6A, 0x00, 0x83, 0xC0, 0xFF, 0x50, 0x6A, 0x00, 0xE8, 0x91, 0x80, 0x2C, 0x00, 0xD8,
            0x0D, 0x4C, 0x81, 0xA0, 0x00, 0x83, 0xC4, 0x14, 0xD9, 0x5D, 0xF8, 0xD9, 0x45, 0xF8, 0xDB, 0x5D,
            0xFC, 0xEB, 0x4C, 0x57, 0x53, 0xE8, 0x76, 0xFB, 0xFF, 0xFF, 0x8B, 0xF8, 0x8B, 0x4F, 0x08, 0x51,
            0x56, 0xE8, 0x2A, 0xFA, 0x31, 0x00, 0x8B, 0x57, 0x0C, 0x52, 0x56, 0xE8, 0x20, 0xFA, 0x31, 0x00,
            0xE8, 0xBB, 0x4F, 0xED, 0xFF, 0x05, 0xD0, 0x00, 0x00, 0x00, 0x8B, 0x00, 0x8B, 0x80, 0xC0, 0x00,
            0x00, 0x00, 0x6A, 0x00, 0x83, 0xC0, 0xFF, 0x50, 0x6A, 0x00, 0xE8, 0x41, 0x80, 0x2C, 0x00, 0xD8,
            0x4F, 0x10, 0x83, 0xC4, 0x20, 0xD9, 0x5D, 0xF8, 0xD9, 0x45, 0xF8, 0xDB, 0x5D, 0xFC, 0x5F, 0x8B,
            0x45, 0xFC, 0x50, 0x56, 0xE8, 0x67, 0xF9, 0x31, 0x00, 0x53, 0xE8, 0x21, 0xFE, 0xFF, 0xFF, 0x83,
            0xC4, 0x0C, 0x84, 0xC0, 0x74, 0x1C, 0xD9, 0xE8, 0x83, 0xEC, 0x08, 0xDD, 0x1C, 0x24, 0x56, 0xE8,
            0x1C, 0xF9, 0x31, 0x00, 0x83, 0xC4, 0x0C, 0x5B, 0xB8, 0x04, 0x00, 0x00, 0x00, 0x5E, 0x8B, 0xE5,
            0x5D, 0xC3, 0x56, 0xE8, 0xE8, 0xF8, 0x31, 0x00, 0x83, 0xC4, 0x04, 0x5B, 0xB8, 0x04, 0x00, 0x00,
            0x00, 0x5E, 0x8B, 0xE5, 0x5D, 0xC3
        };
    }

    bool OriginalsUnchanged(const char** which)
    {
        if (std::memcmp(reinterpret_cast<const void*>(kCycleCharCustomization), kCycleOriginal, sizeof kCycleOriginal) != 0)
        {
            *which = "CycleCharCustomization (0x4E0B50)";
            return false;
        }
        if (std::memcmp(reinterpret_cast<const void*>(kGetBarberShopStyleInfo), kBarberOriginal, sizeof kBarberOriginal) != 0)
        {
            *which = "GetBarberShopStyleInfo (0x52E850)";
            return false;
        }
        return true;
    }

    int __cdecl CycleCharCustomization(void* L)
    {
        const int pushed = At<LuaFunction>(kCycleCharCustomization)(L);
        // The original raises an error without its two numbers, and changes nothing for a setting
        // it does not know.
        if (pushed != 0 || !IsNumber(L, 1) || !IsNumber(L, 2)) return pushed;
        const unsigned setting = unsigned(Setting(L));
        const uint8_t* appearance = CreationAppearance();
        if (setting > 4 || !appearance) return 0;

        PushNumber(L, Int(appearance, kCreationField[setting]));
        if (!IsNumber(L, 3)) return 1;

        // The creation screen has no barber lookup: the table is read for the race and sex the
        // player is being made with.
        const int type = kCreationStyleType[setting], number = Choice(L, 3);
        const int race = Int(appearance, 0x18), sex = Int(appearance, 0x1C);
        const uint8_t* rows = StyleRows();
        for (int i = 0, count = StyleCount(); i < count; ++i)
        {
            const uint8_t* row = rows + i * 0x20;
            if (Int(row, 0x14) == race && Int(row, 4) == type && (Int(row, 0x18) == -1 || Int(row, 0x18) == sex)
                && Int(row, 0x1C) == number)
            {
                PushString(L, *reinterpret_cast<const char* const*>(row + 8));
                return 2;
            }
        }
        PushNil(L);
        return 2;
    }

    int __cdecl GetBarberShopStyleInfo(void* L)
    {
        const LuaFunction original = At<LuaFunction>(kGetBarberShopStyleInfo);
        // Arguments the original refuses (barber closed, no setting, unknown setting, skin that
        // cannot change) keep its answer, with n given or not.
        if (!BarberOpen() || !IsNumber(L, 1)) return original(L);
        const int setting = Setting(L);
        if (unsigned(setting) > 3 || (setting == 3 && !BarberSkin())) return original(L);

        if (IsNumber(L, 2))
        {
            // the name of choice n alone, with the lookup the barber runs after each step
            const int number = Choice(L, 2);
            const uint8_t* player = ActivePlayer();
            const uint8_t* unit = player ? *reinterpret_cast<const uint8_t* const*>(player + 0xD0) : nullptr;
            const uint8_t* style = unit ? BarberStyle(setting, unit[0x44], unit[0x46], number) : nullptr;
            if (style) PushString(L, *reinterpret_cast<const char* const*>(style + 8));
            else PushNil(L);
            return 1;
        }

        int pushed = original(L);
        if (pushed != 4) return pushed;
        const uint8_t* player = ActivePlayer();
        const uint8_t* appearance = player ? *reinterpret_cast<const uint8_t* const*>(player + 0xB4C) : nullptr;
        if (!appearance) return pushed;
        PushNumber(L, Int(appearance, kBarberField[setting]));
        ++pushed;
        if (setting == 3)
        {
            PushNumber(L, Int(appearance, kFaceField));
            ++pushed;
        }
        return pushed;
    }

    int __cdecl GetCharacterRace(void* L)
    {
        // GetCharacterInfo (0x4E3170): the list at [0xB6B240], [0xB6B23C] entries of 0x198 bytes
        const double n = IsNumber(L, 1) ? ToNumber(L, 1) : 0;
        const uint32_t count = *reinterpret_cast<const uint32_t*>(0x00B6B23C);
        const uint8_t* list = *reinterpret_cast<const uint8_t* const*>(0x00B6B240);
        if (!list || !(n >= 1) || !(n <= double(count))) { PushNil(L); return 1; }
        PushNumber(L, list[(uint32_t(n) - 1) * 0x198 + 0x178]);
        return 1;
    }
}
