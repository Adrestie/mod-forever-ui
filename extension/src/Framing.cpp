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
    CameraMatrixFn g_cameraMatrix = nullptr;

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
        const uint8_t kCameraMatrixOriginal[] = {
            0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0x85, 0xC9, 0x75, 0x09, 0x6A, 0x57, 0xE8, 0x9F, 0x27, 0x2B,
            0x00, 0x5D, 0xC3, 0x8B, 0x45, 0x10, 0x8B, 0x55, 0x0C, 0x50, 0x52, 0xE8, 0x10, 0xFC, 0xFF, 0xFF,
            0x5D, 0xC3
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
        char scene[32] = {};
        unsigned race = 0, sex = 0;
        if (std::sscanf(line, " taille.%u.%u = %f", &race, &sex, &v) == 3)
        {
            if (sex <= 1 && v >= 0.5f && v <= 2.0f && s.raceCount < Settings::kMaxRaces)
                s.races[s.raceCount++] = { race, sex, v };
        }
        else if (std::sscanf(line, " pieds.%31[A-Za-z] = %f", scene, &v) == 2)
        {
            for (int i = 0; i < int(sizeof kScenes / sizeof kScenes[0]) && i < Settings::kMaxScenes; ++i)
                if (_stricmp(scene, kScenes[i].name) == 0 && v >= 0.15f && v <= 0.45f) s.sceneFeet[i] = v;
        }
        else if (std::sscanf(line, " taille = %f", &v) == 1 && v >= 0.7f && v <= 1.4f) s.size = v;
        else if (std::sscanf(line, " pieds = %f", &v) == 1 && v >= 0.15f && v <= 0.45f) s.feet = v;
    }

    float Settings::SizeOf(uint32_t race, uint32_t sex) const
    {
        for (int i = raceCount - 1; i >= 0; --i)
            if (races[i].race == race && races[i].sex == sex) return size * races[i].size;
        return size;
    }

    float Settings::FeetOf(int scene, float normal) const
    {
        if (scene >= 0 && scene < kMaxScenes && sceneFeet[scene] > 0) return sceneFeet[scene];
        return feet > 0 ? feet : normal;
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
        if (std::memcmp(reinterpret_cast<const void*>(kCameraMatrix), kCameraMatrixOriginal, sizeof kCameraMatrixOriginal) != 0)
        { *which = "camera matrix (0x4BF0C0)"; return false; }
        return true;
    }

    float ScaleOf(uint32_t race, uint32_t sex)
    {
        if (sex > 1) return 0;
        for (const Race& r : kRaces)
            if (r.id == race) return r.scale[sex];
        return 0;
    }

    float DescentOf(uint32_t id, const float* out, const Settings&)
    {
        if (id != 7) return 0;   // the frame's copy of the target (8) is never used by the game
        for (const Scene& s : kScenes)
            if (const float k = ScaleTo(out, s.camera)) return k * s.descent;
        return 0;
    }

    bool TargetKnown(const float* position, const float* target)
    {
        for (const Scene& s : kScenes)
        {
            const float k = ScaleTo(position, s.camera);
            if (!k) continue;
            const float kt = ScaleTo(target, s.target);
            return kt && std::fabs(kt - k) <= 0.01f * k;
        }
        return false;
    }

    float TiltOf(const float* position, const float* target, const Settings& settings)
    {
        for (int i = 0; i < int(sizeof kScenes / sizeof kScenes[0]); ++i)
        {
            const Scene& s = kScenes[i];
            const float k = ScaleTo(position, s.camera);
            if (!k) continue;
            const float kt = ScaleTo(target, s.target);
            if (!kt || std::fabs(kt - k) > 0.01f * k || s.frozen) return 0;
            const float feet = settings.FeetOf(i, s.feet);
            return k * (s.tilt + (feet - s.feet) * s.perScreen);
        }
        return 0;
    }

    float g_zoom = 0;

    void SetZoom(float zoom) { g_zoom = zoom < 0 ? 0 : zoom > 100 ? 100 : zoom; }
    float Zoom() { return g_zoom; }

    bool ZoomView(const float* position, const Settings& settings, uint32_t race, uint32_t sex, float zoom,
                  float* eye, float* look)
    {
        if (!(zoom > 0) || sex > 1) return false;
        const Race* r = nullptr;
        for (const Race& x : kRaces) if (x.id == race) r = &x;
        if (!r) return false;
        for (int i = 0; i < int(sizeof kScenes / sizeof kScenes[0]); ++i)
        {
            const Scene& s = kScenes[i];
            const float k = ScaleTo(position, s.camera);
            if (!k) continue;
            const float f = (zoom > 100 ? 100 : zoom) / 100.0f;
            const float size = r->scale[sex] * settings.SizeOf(race, sex);
            const float tilt = s.frozen ? 0 : k * (s.tilt + (settings.FeetOf(i, s.feet) - s.feet) * s.perScreen);
            float P[3], Pe[3], T[3], H[3];
            for (int j = 0; j < 3; ++j)
            {
                P[j] = k * s.camera[j];
                Pe[j] = P[j];
                T[j] = k * s.target[j];
                H[j] = k * s.attach[j];
            }
            Pe[2] -= k * s.descent;          // where the eye is (frozen scenes: lowered)
            T[2] -= tilt;                    // where the view points (other scenes: tilted)
            H[2] += k * r->aim[sex] * size;  // the eyes of the character
            float d0 = 0;
            for (int j = 0; j < 3; ++j) d0 += (Pe[j] - H[j]) * (Pe[j] - H[j]);
            d0 = std::sqrt(d0);
            if (!(d0 > 0)) return false;
            float full = k * r->view[sex] * size / (2 * s.tanHalf);
            if (full < k * kNearest) full = k * kNearest;   // never into the face
            if (full > d0) full = d0;
            const float d = d0 + (full - d0) * f;
            for (int j = 0; j < 3; ++j)
            {
                eye[j] = H[j] + (Pe[j] - H[j]) * (d / d0);
                const float point = (Pe[j] + T[j] - P[j]) + (H[j] - (Pe[j] + T[j] - P[j])) * f;   // looked at
                look[j] = P[j] + (point - eye[j]);   // 0x4BECF0 takes the direction from the camera's own place
            }
            return true;
        }
        return false;
    }

    namespace
    {
        bool CreationRaceSex(uint32_t* race, uint32_t* sex)
        {
            const uintptr_t creation = Read<uintptr_t>(kCreation);
            if (!creation) return false;
            *race = Read<uint32_t>(creation + 0x18);
            *sex = Read<uint32_t>(creation + 0x1C);
            return true;
        }
    }

    int __cdecl LuaSetZoom(void* L)
    {
        using IsNumberFn = int(__cdecl*)(void*, int);
        using ToNumberFn = double(__cdecl*)(void*, int);
        if (reinterpret_cast<IsNumberFn>(0x0084DF20)(L, 1)) SetZoom(float(reinterpret_cast<ToNumberFn>(0x0084E030)(L, 1)));
        else SetZoom(0);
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
        reinterpret_cast<TransformFn>(kModelTransform)(model, origin, facing, scale * g_settings.SizeOf(Read<uint32_t>(creation + 0x18), Read<uint32_t>(creation + 0x1C)));
    }

    uintptr_t __cdecl CameraProperty(void* object, uint32_t id, float* out)
    {
        const uintptr_t result = g_cameraProperty(object, id, out);
        if ((id != 7 && id != 8) || !object || !out) return result;
        const uintptr_t frame = Read<uintptr_t>(kCreationFrame);
        if (!frame || Read<void*>(frame + 0x2A4) != object) return result;
        float eye[3], look[3];
        uint32_t race, sex;
        if (id == 7 && g_zoom > 0 && CreationRaceSex(&race, &sex) && ZoomView(out, g_settings, race, sex, g_zoom, eye, look))
        {
            out[0] = eye[0]; out[1] = eye[1]; out[2] = eye[2];
            return result;
        }
        const float descent = DescentOf(id, out, g_settings);
        out[2] -= descent;
        return result;
    }

    uintptr_t __cdecl CameraMatrix(void* camera, void* out, uint32_t flag)
    {
        const uintptr_t frame = camera ? Read<uintptr_t>(kCreationFrame) : 0;
        if (!frame || Read<void*>(frame + 0x2A4) != camera) return g_cameraMatrix(camera, out, flag);
        // 0x4BECF0 points the view from the camera's fields: position +0x3C, target +0x64
        float* position = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(camera) + 0x3C);
        float* target = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(camera) + 0x64);
        float eye[3], look[3];
        uint32_t race, sex;
        if (g_zoom > 0 && TargetKnown(position, target) && CreationRaceSex(&race, &sex)
            && ZoomView(position, g_settings, race, sex, g_zoom, eye, look))
        {
            const float keep[3] = { target[0], target[1], target[2] };
            target[0] = look[0]; target[1] = look[1]; target[2] = look[2];   // for this call only
            const uintptr_t result = g_cameraMatrix(camera, out, flag);
            target[0] = keep[0]; target[1] = keep[1]; target[2] = keep[2];
            return result;
        }
        const float tilt = TiltOf(position, target, g_settings);
        if (tilt == 0) return g_cameraMatrix(camera, out, flag);
        const float keep = target[2];
        target[2] = keep - tilt;          // for this call only: the camera is given back as it was
        const uintptr_t result = g_cameraMatrix(camera, out, flag);
        target[2] = keep;
        return result;
    }
}
