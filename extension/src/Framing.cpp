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

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include "Framing.hpp"
#include "FramingTable.hpp"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace foreverui::framing
{
    SetFacingFn g_setFacing = nullptr;
    CameraPropertyFn g_cameraProperty = nullptr;

    namespace
    {
        template <class T> T Read(uintptr_t address) { return *reinterpret_cast<const T*>(address); }

        using TransformFn = void(__thiscall*)(void* model, const float* position, float facing, float scale);

        const uint8_t kSetFacingOriginal[] = {
            0x55, 0x8B, 0xEC, 0xD9, 0x45, 0x08, 0xA1, 0xA0, 0xB1, 0xB6, 0x00, 0xD9, 0x15, 0x88, 0xB1, 0xB6,
            0x00, 0x83, 0xEC, 0x0C, 0x83, 0x78, 0x38, 0x00, 0x74, 0x27, 0xD9, 0xEE, 0x83, 0xEC, 0x08, 0xD9,
            0x55, 0xF4, 0x8D, 0x4D, 0xF4, 0xD9, 0x55, 0xF8, 0xD9, 0x5D, 0xFC, 0xD9, 0xE8, 0xD9, 0x5C, 0x24,
            0x04, 0xD9, 0x1C, 0x24, 0x51, 0x8B, 0x48, 0x38, 0xE8, 0x33, 0x50, 0x34, 0x00, 0x8B, 0xE5, 0x5D,
            0xC3, 0xDD, 0xD8, 0x8B, 0xE5, 0x5D, 0xC3
        };
        const uint8_t kCameraPropertyOriginal[] = {
            0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x0C, 0x8B, 0x45, 0x08, 0x57, 0x8B, 0x7D, 0x10, 0x6A, 0x03, 0xE8,
            0x7C, 0xFF, 0xFF, 0xFF, 0x83, 0xC4, 0x04, 0x5F, 0x5D, 0xC3
        };
        const uint8_t kTransformOriginal[] = {
            0x55, 0x8B, 0xEC, 0xD9, 0xE8, 0x56, 0x57, 0x8B, 0xF9, 0x8D, 0xB7, 0xB4, 0x00, 0x00, 0x00, 0xD9
        };

        constexpr uintptr_t kCreation = 0x00B6B1A0;      ///< the character being made, or null
        constexpr uintptr_t kCreationFrame = 0x00B6B184; ///< SetCharCustomizeFrame's model frame, or null
        /// The scale s at which value is ref (value = s x ref, to 1/1000 of its length), or 0. The
        /// game hands the camera back scaled with the scene (0.41 at 23/12/2026), never moved.
        float ScaleTo(const float* value, const float* ref)
        {
            const float rr = ref[0] * ref[0] + ref[1] * ref[1] + ref[2] * ref[2];
            if (rr <= 0) return 0;
            const float s = (value[0] * ref[0] + value[1] * ref[1] + value[2] * ref[2]) / rr;
            if (!(s > 0.01f && s < 100.0f)) return 0;
            const float dx = value[0] - s * ref[0], dy = value[1] - s * ref[1], dz = value[2] - s * ref[2];
            return std::sqrt(dx * dx + dy * dy + dz * dz) <= 0.001f * s * std::sqrt(rr) + 0.001f ? s : 0;
        }

        // --- the setting file: cadrage.txt beside the DLL, read at each rebuild of the character -----
        Settings g_settings;

        void ReadSettings()
        {
            Settings s;
            static char path[MAX_PATH] = {};
            if (!path[0])
            {
                HMODULE self = nullptr;
                if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                        reinterpret_cast<LPCSTR>(&ReadSettings), &self)
                    || !GetModuleFileNameA(self, path, MAX_PATH))
                { path[0] = 0; g_settings = s; return; }
                char* slash = std::strrchr(path, '\\');
                if (slash) std::strcpy(slash + 1, "cadrage.txt"); else path[0] = 0;
            }
            FILE* f = path[0] ? std::fopen(path, "r") : nullptr;
            if (f)
            {
                char line[128];
                while (std::fgets(line, sizeof line, f)) ParseSetting(line, s);
                std::fclose(f);
            }
            g_settings = s;
        }
    }

    void ParseSetting(const char* line, Settings& s)
    {
        float v = 0;
        if (std::sscanf(line, " taille = %f", &v) == 1 && v >= 0.7f && v <= 1.4f) s.size = v;
        else if (std::sscanf(line, " pieds = %f", &v) == 1 && v >= 0.20f && v <= 0.45f) s.feet = v;
    }

    const Settings& CurrentSettings() { return g_settings; }

    bool OriginalsUnchanged(const char** which)
    {
        if (std::memcmp(reinterpret_cast<const void*>(kSetFacing), kSetFacingOriginal, sizeof kSetFacingOriginal) != 0)
        { *which = "set facing (0x4E0160)"; return false; }
        if (std::memcmp(reinterpret_cast<const void*>(kCameraProperty), kCameraPropertyOriginal, sizeof kCameraPropertyOriginal) != 0)
        { *which = "camera property (0x4C1290)"; return false; }
        if (std::memcmp(reinterpret_cast<const void*>(kModelTransform), kTransformOriginal, sizeof kTransformOriginal) != 0)
        { *which = "model transform (0x8251D0)"; return false; }
        return true;
    }

    float ScaleOf(uint32_t race, uint32_t sex)
    {
        if (sex > 1) return 0;
        for (const Race& r : kRaces)
            if (r.id == race) return r.scale[sex];
        return 0;
    }

    float DescentOf(uint32_t id, const float* out, float feet)
    {
        for (const Scene& s : kScenes)
        {
            const float k = ScaleTo(out, id == 7 ? s.camera : s.target);
            if (!k) continue;
            // feet higher on screen than the table's: camera and target lower together
            const float common = s.descent + (feet - kFeet) * s.perScreen;
            return k * (id == 7 ? common : common + s.targetDescent);
        }
        return 0;
    }

    void __cdecl SetFacing(float facing)
    {
        g_setFacing(facing);
        const uintptr_t creation = Read<uintptr_t>(kCreation);
        if (!creation) return;
        ReadSettings();
        void* model = Read<void*>(creation + 0x38);
        const float scale = ScaleOf(Read<uint32_t>(creation + 0x18), Read<uint32_t>(creation + 0x1C));
        if (!model || !(scale > 0)) return;
        const float origin[3] = { 0, 0, 0 };
        reinterpret_cast<TransformFn>(kModelTransform)(model, origin, facing, scale * g_settings.size);
    }

    uintptr_t __cdecl CameraProperty(void* object, uint32_t id, float* out)
    {
        const uintptr_t result = g_cameraProperty(object, id, out);
        if ((id != 7 && id != 8) || !object || !out) return result;
        const uintptr_t frame = Read<uintptr_t>(kCreationFrame);
        if (!frame || Read<void*>(frame + 0x2A4) != object) return result;
        const float descent = DescentOf(id, out, g_settings.feet);
        out[2] -= descent;
        return result;
    }
}
