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

#include "Framing.hpp"
#include "FramingTable.hpp"

#include <cmath>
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
        constexpr float kSame = 0.01f;                   ///< a camera at its scene's place, to this much

        bool Near(const float* a, const float* b)
        {
            return std::fabs(a[0] - b[0]) < kSame && std::fabs(a[1] - b[1]) < kSame && std::fabs(a[2] - b[2]) < kSame;
        }
    }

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

    float DescentOf(uint32_t id, const float* out)
    {
        for (const Scene& s : kScenes)
        {
            if (id == 7 && Near(out, s.camera)) return s.descent;
            if (id == 8 && Near(out, s.target)) return s.descent + s.targetDescent;
        }
        return 0;
    }

    void __cdecl SetFacing(float facing)
    {
        g_setFacing(facing);
        const uintptr_t creation = Read<uintptr_t>(kCreation);
        if (!creation) return;
        void* model = Read<void*>(creation + 0x38);
        const float scale = ScaleOf(Read<uint32_t>(creation + 0x18), Read<uint32_t>(creation + 0x1C));
        if (!model || !(scale > 0)) return;
        const float origin[3] = { 0, 0, 0 };
        reinterpret_cast<TransformFn>(kModelTransform)(model, origin, facing, scale);
    }

    uintptr_t __cdecl CameraProperty(void* object, uint32_t id, float* out)
    {
        const uintptr_t result = g_cameraProperty(object, id, out);
        if ((id != 7 && id != 8) || !object || !out) return result;
        const uintptr_t frame = Read<uintptr_t>(kCreationFrame);
        if (!frame || Read<void*>(frame + 0x2A4) != object) return result;
        const float descent = DescentOf(id, out);
        if (descent > 0) out[2] -= descent;
        return result;
    }
}
