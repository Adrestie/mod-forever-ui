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
    SelectFacingFn g_selectFacing = nullptr;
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
        const uint8_t kSelectFacingOriginal[] = {
            0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C, 0x83, 0x3D, 0x00, 0xB2, 0xB6, 0x00, 0x00, 0x74, 0x60, 0x83,
            0x3D, 0x3C, 0xB2, 0xB6, 0x00, 0x00, 0xD9, 0x45, 0x08, 0xD9, 0x15, 0x04, 0xB2, 0xB6, 0x00, 0x76,
            0x4C, 0xA1, 0x6C, 0x43, 0xAC, 0x00, 0x8B, 0x0D, 0x40, 0xB2, 0xB6, 0x00, 0x69, 0xC0, 0x98, 0x01,
            0x00, 0x00, 0x8B, 0x94, 0x08, 0x88, 0x01, 0x00, 0x00, 0x83, 0x7A, 0x38, 0x00, 0x8D, 0x84, 0x08,
            0x88, 0x01, 0x00, 0x00, 0x74, 0x27, 0xD9, 0xEE, 0x83, 0xEC, 0x08, 0xD9, 0x55, 0xF4, 0x8D, 0x4D,
            0xF4, 0xD9, 0x55, 0xF8, 0xD9, 0x5D, 0xFC, 0xD9, 0xE8, 0xD9, 0x5C, 0x24, 0x04, 0xD9, 0x1C, 0x24,
            0x51, 0x8B, 0x4A, 0x38, 0xE8, 0xF7, 0x22, 0x34, 0x00, 0x8B, 0xE5, 0x5D, 0xC3
        };
        const uint8_t kTransformOriginal[] = {
            0x55, 0x8B, 0xEC, 0xD9, 0xE8, 0x56, 0x57, 0x8B, 0xF9, 0x8D, 0xB7, 0xB4, 0x00, 0x00, 0x00, 0xD9
        };

        constexpr uintptr_t kCreation = 0x00B6B1A0;      ///< the character being made, or null
        constexpr uintptr_t kCreationFrame = 0x00B6B184; ///< SetCharCustomizeFrame's model frame, or null
        constexpr uintptr_t kSelectFrame = 0x00B6B1FC;   ///< SetCharSelectModelFrame's model frame, or null (0x4E2F60)

        /// 1 if camera is the creation frame's camera, 2 if the character list's, else 0
        int FrameOf(const void* camera)
        {
            if (!camera) return 0;
            const uintptr_t creation = Read<uintptr_t>(kCreationFrame);
            if (creation && Read<void*>(creation + 0x2A4) == camera) return 1;
            const uintptr_t select = Read<uintptr_t>(kSelectFrame);
            if (select && Read<void*>(select + 0x2A4) == camera) return 2;
            return 0;
        }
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

        constexpr int kSceneCount = int(sizeof kScenes / sizeof kScenes[0]);
        int g_screen = 1;   ///< the screen of the camera being read: 1 creation, 2 character list
        int g_hint = -1;    ///< the list decor the interface last named (ForeverUI_SetDecor), or -1

        /// The scene of this screen whose camera is at position (its scale in *k), or -1. Decors of the
        /// list can share one camera (ui_goblin and ui_worgen): the one the interface named wins.
        int Find(const float* position, float* k)
        {
            int found = -1;
            for (int i = 0; i < kSceneCount; ++i)
            {
                const Scene& s = kScenes[i];
                if (s.select != (g_screen == 2)) continue;
                const float ki = ScaleTo(position, s.camera);
                if (!ki) continue;
                if (found < 0 || i == g_hint) { found = i; *k = ki; }
                if (i == g_hint || g_screen != 2) break;
            }
            return found;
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
        else if (std::sscanf(line, " tour.%31[A-Za-z_] = %f", scene, &v) == 2)
        {
            for (int i = 0; i < int(sizeof kScenes / sizeof kScenes[0]) && i < Settings::kMaxScenes; ++i)
                if (_stricmp(scene, kScenes[i].name) == 0 && v >= -45.0f && v <= 45.0f)
                { s.sceneTurn[i] = v * 0.017453293f; s.sceneTurnSet[i] = true; }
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

    float Settings::TurnOf(int scene, float normal) const
    {
        return scene >= 0 && scene < kMaxScenes && sceneTurnSet[scene] ? sceneTurn[scene] : normal;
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
        if (std::memcmp(reinterpret_cast<const void*>(kSelectFacing), kSelectFacingOriginal, sizeof kSelectFacingOriginal) != 0)
        { *which = "list facing (0x4E2E70)"; return false; }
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
        float k = 0;
        const int i = Find(out, &k);
        return i < 0 ? 0 : k * kScenes[i].descent;
    }

    namespace
    {
        /// Scene s's turn: the setting file's (tour.<scene>), else the table's
        float TurnAt(const Scene& s) { return g_settings.TurnOf(int(&s - kScenes), s.turn); }
        /// v turned by a around the vertical
        void Turn(float a, const float* v, float* out)
        {
            const float c = std::cos(a), s = std::sin(a);
            out[0] = c * v[0] - s * v[1]; out[1] = s * v[0] + c * v[1]; out[2] = v[2];
        }
        /// Scene s's eye at scale k: its camera moved (move, descent), then turned around the character
        void SceneEye(const Scene& s, float k, float* eye)
        {
            float rel[3];
            for (int j = 0; j < 3; ++j) rel[j] = k * (s.camera[j] + s.move[j] - s.attach[j]);
            rel[2] -= k * s.descent;
            float t[3]; Turn(TurnAt(s), rel, t);
            for (int j = 0; j < 3; ++j) eye[j] = k * s.attach[j] + t[j];
        }
        /// Scene s's view direction at scale k (target minus camera), turned
        void SceneView(const Scene& s, float k, float* view)
        {
            const float d[3] = { k * (s.target[0] - s.camera[0]), k * (s.target[1] - s.camera[1]), k * (s.target[2] - s.camera[2]) };
            Turn(TurnAt(s), d, view);
        }
        float g_turn = 0;   ///< the turn of the last creation scene seen (the character turns as much)
    }

    bool MoveOf(uint32_t id, const float* out, const Settings& settings, float* move)
    {
        move[0] = move[1] = move[2] = 0;
        if (id != 7) return false;
        (void)settings;
        float k = 0;
        const int i = Find(out, &k);
        if (i < 0) return false;
        const Scene& s = kScenes[i];
        if (TurnAt(s) == 0)
        {
            move[0] = k * s.move[0]; move[1] = k * s.move[1]; move[2] = k * s.move[2] - k * s.descent;
        }
        else
        {
            float eye[3]; SceneEye(s, k, eye);
            for (int j = 0; j < 3; ++j) move[j] = eye[j] - out[j];
        }
        return move[0] != 0 || move[1] != 0 || move[2] != 0;
    }

    void SetScreen(int screen) { g_screen = screen == 2 ? 2 : 1; }

    namespace
    {
        bool g_placePending = false;   ///< the list's decor changed: place its character at the next drawing
        bool g_placedByUs = false;     ///< the list's character is at our size or turn, not the game's
    }

    /// Only notes the decor (23/12/2026): no model is touched here, as the interface names it during the
    /// change of screen; the character is placed by the game's own call (SelectFacing) or at the first
    /// drawing of the list's camera (CameraProperty, frame 2)
    void SetDecor(const char* stem)
    {
        const int before = g_hint;
        g_hint = -1;
        if (stem)
            for (int i = 0; i < kSceneCount; ++i)
                if (kScenes[i].select && !std::strncmp(kScenes[i].name, "Select_", 7) && !_stricmp(kScenes[i].name + 7, stem)) g_hint = i;
        if (g_hint != before) g_placePending = true;
    }

    float TurnOf(const float* position)
    {
        float k = 0;
        const int i = Find(position, &k);
        return i < 0 ? 0 : TurnAt(kScenes[i]);
    }

    bool TargetKnown(const float* position, const float* target)
    {
        float k = 0;
        const int i = Find(position, &k);
        if (i < 0) return false;
        const float kt = ScaleTo(target, kScenes[i].target);
        return kt && std::fabs(kt - k) <= 0.01f * k;
    }

    namespace
    {
        /// The tilt of scene i at scale k for race and sex (a decor's: the race's own, else the scene's)
        float SceneTilt(int i, float k, const Settings& settings, uint32_t race, uint32_t sex)
        {
            const Scene& s = kScenes[i];
            if (s.frozen) return 0;
            float base = s.tilt;
            if (s.decor && sex <= 1)
                for (const Race& r : kRaces)
                    if (r.id == race) base = r.tilt[sex];
            return k * (base + (settings.FeetOf(i, s.feet) - s.feet) * s.perScreen);
        }
    }

    float TiltOf(const float* position, const float* target, const Settings& settings, uint32_t race, uint32_t sex)
    {
        float k = 0;
        const int i = Find(position, &k);
        if (i < 0) return 0;
        const float kt = ScaleTo(target, kScenes[i].target);
        if (!kt || std::fabs(kt - k) > 0.01f * k) return 0;
        return SceneTilt(i, k, settings, race, sex);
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
        float k = 0;
        const int i = Find(position, &k);
        if (i >= 0 && g_screen == 1)
        {
            const Scene& s = kScenes[i];
            const float f = (zoom > 100 ? 100 : zoom) / 100.0f;
            const float size = r->scale[sex] * settings.SizeOf(race, sex);
            const float tilt = SceneTilt(i, k, settings, race, sex);
            float P[3], Pe[3], T[3], H[3], view[3];
            SceneEye(s, k, Pe);              // where the eye is (frozen scenes: lowered; decors: moved forward, turned)
            SceneView(s, k, view);
            for (int j = 0; j < 3; ++j)
            {
                P[j] = k * s.camera[j];
                T[j] = P[j] + view[j];       // the camera's own target field, turned
                H[j] = k * s.attach[j];
            }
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
        uint32_t g_form = 0;   ///< the race of the form shown (ForeverUI_SetCreationForm), 0: the character's
    }

    void SetForm(uint32_t race) { g_form = race; }

    uint32_t ShownRace(uint32_t race)
    {
        if (g_form == 1 && race == 22) return 1;
        if (g_form == 33 && (race == 50 || race == 51)) return race == 50 ? 330 : 331;
        return race;
    }

    namespace
    {
        bool CreationRaceSex(uint32_t* race, uint32_t* sex)
        {
            const uintptr_t creation = Read<uintptr_t>(kCreation);
            if (!creation) return false;
            *race = ShownRace(Read<uint32_t>(creation + 0x18));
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

    int __cdecl LuaSetForm(void* L)
    {
        using IsNumberFn = int(__cdecl*)(void*, int);
        using ToNumberFn = double(__cdecl*)(void*, int);
        SetForm(reinterpret_cast<IsNumberFn>(0x0084DF20)(L, 1) ? uint32_t(reinterpret_cast<ToNumberFn>(0x0084E030)(L, 1)) : 0);
        return 0;
    }

    int __cdecl LuaSetDecor(void* L)
    {
        using IsStringFn = int(__cdecl*)(void*, int);
        using ToStringFn = const char*(__cdecl*)(void*, int, size_t*);
        SetDecor(reinterpret_cast<IsStringFn>(0x0084DF60)(L, 1) ? reinterpret_cast<ToStringFn>(0x0084E0E0)(L, 1, nullptr) : nullptr);
        return 0;
    }

    namespace
    {
        float g_facing = 0;   ///< the last facing the game set
        bool g_faced = false;

        /// The creation character's place: the scale of its race and sex, turned with the scene
        void Place(float facing)
        {
            const uintptr_t creation = Read<uintptr_t>(kCreation);
            if (!creation) return;
            void* model = Read<void*>(creation + 0x38);
            const uint32_t race = ShownRace(Read<uint32_t>(creation + 0x18)), sex = Read<uint32_t>(creation + 0x1C);
            const float scale = ScaleOf(race, sex);
            if (!model || !(scale > 0)) return;
            const float origin[3] = { 0, 0, 0 };
            reinterpret_cast<TransformFn>(kModelTransform)(model, origin, facing + g_turn, scale * g_settings.SizeOf(race, sex));
        }
    }

    void __cdecl SetFacing(float facing)
    {
        g_setFacing(facing);
        g_facing = facing; g_faced = true;
        if (!Read<uintptr_t>(kCreation)) return;
        ReadSettings();
        Place(facing);
    }

    float CurrentTurn() { return g_turn; }

    namespace
    {
        /// The list's selected character placed at its decor's size, turned with the eye; at the game's
        /// own size and facing again when a plain decor follows ours; nothing else (the game's placing stays)
        /// true when done (placed, or nothing to place); false while the character has no model yet
        bool PlaceSelect()
        {
            const bool ours = g_hint >= 0 && kScenes[g_hint].select;
            const float turn = ours ? TurnAt(kScenes[g_hint]) : 0.0f;
            const float size = ours ? kScenes[g_hint].size : 1.0f;
            const bool plain = size == 1.0f && turn == 0;
            if (plain && !g_placedByUs) return true;
            if (!Read<uint32_t>(0x00B6B200) || !Read<uint32_t>(0x00B6B23C)) return false;
            const uint32_t index = Read<uint32_t>(0x00AC436C);
            if (index >= Read<uint32_t>(0x00B6B23C)) return false;
            const uintptr_t list = Read<uintptr_t>(0x00B6B240);
            const uintptr_t object = list ? Read<uintptr_t>(list + index * 0x198 + 0x188) : 0;
            void* model = object ? Read<void*>(object + 0x38) : nullptr;
            if (!model) return false;
            const float origin[3] = { 0, 0, 0 };
            reinterpret_cast<TransformFn>(kModelTransform)(model, origin, Read<float>(0x00B6B204) + turn, size);
            g_placedByUs = !plain;
            return true;
        }
    }

    void __cdecl SelectFacing(float facing)
    {
        g_selectFacing(facing);
        g_placedByUs = false;   // the game placed it at scale 1 (when it had a model)
        g_placePending = !PlaceSelect();
    }

    uintptr_t __cdecl CameraProperty(void* object, uint32_t id, float* out)
    {
        const uintptr_t result = g_cameraProperty(object, id, out);
        if ((id != 7 && id != 8) || !object || !out) return result;
        const int frame = FrameOf(object);
        if (!frame) return result;
        SetScreen(frame);
        if (frame == 2)
        {
            // the list's camera is being drawn: its character is live; a decor named since is placed now
            // (kept pending while the character has no model: it is placed at the first drawing that has one)
            if (id == 7 && g_placePending) g_placePending = !PlaceSelect();
            // the character list: a decor's eye moves forward (MoveOf), the view tilts (CameraMatrix)
            float move[3];
            if (MoveOf(id, out, g_settings, move))
                for (int j = 0; j < 3; ++j) out[j] += move[j];
            return result;
        }
        // a turned decor: the character turns with the eye (once, when the scene changes)
        if (id == 7)
        {
            const float turn = TurnOf(out);
            if (turn != g_turn)
            {
                g_turn = turn;
                if (g_faced) Place(g_facing);
            }
        }
        float eye[3], look[3];
        uint32_t race, sex;
        if (id == 7 && g_zoom > 0 && CreationRaceSex(&race, &sex) && ZoomView(out, g_settings, race, sex, g_zoom, eye, look))
        {
            out[0] = eye[0]; out[1] = eye[1]; out[2] = eye[2];
            return result;
        }
        float move[3];
        if (MoveOf(id, out, g_settings, move))
            for (int j = 0; j < 3; ++j) out[j] += move[j];
        return result;
    }

    float WideAngle(float angle, const void* rect)
    {
        if (!rect || !(angle > 0 && angle < 3.1f)) return angle;
        const float* r = static_cast<const float*>(rect);
        const float across = r[3] - r[1], up = r[2] - r[0];   // as 0x4BECF0 reads the frame's rectangle
        if (!(across > 0) || !(up > 0)) return angle;
        const float a = across / up;               // the frame's width over its height
        constexpr float kWide = 16.0f / 9.0f;
        if (!(a > 0.2f) || a >= kWide - 1e-4f) return angle;
        return angle * std::sqrt((1 + a * a) / (1 + kWide * kWide));
    }

    namespace
    {
        uintptr_t FramedMatrix(void* camera, void* out, uint32_t flag, int frame);
    }

    /// The screens' frames see through the 16:9 vertical angle when they are narrower (defect 2, 23/12/2026):
    /// 0x4BECF0 gives 0x6BFE00 the camera's angle (+0x114) and the frame's width over height a, and the
    /// projection's vertical angle is that angle / sqrt(1 + a^2): a narrow window (994x795: 1.25) saw higher
    /// than 16:9 and showed the decors' edges. For this call only the angle becomes angle x sqrt(1 + a^2) /
    /// sqrt(1 + (16/9)^2): the vertical angle of 16:9, the sides cut; 16:9 and wider frames are left alone,
    /// and 0xAC0CB8 (the interface's) is not touched. Character and decor are drawn by the same camera.
    uintptr_t __cdecl CameraMatrix(void* camera, void* out, uint32_t flag)
    {
        const int frame = FrameOf(camera);
        if (!frame) return g_cameraMatrix(camera, out, flag);
        float* angle = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(camera) + 0x114);
        const float keep = *angle;
        const float wide = WideAngle(keep, out);
        if (wide == keep) return FramedMatrix(camera, out, flag, frame);
        *angle = wide;
        const uintptr_t result = FramedMatrix(camera, out, flag, frame);
        *angle = keep;
        return result;
    }

    namespace
    {
    uintptr_t FramedMatrix(void* camera, void* out, uint32_t flag, int frame)
    {
        // 0x4BECF0 points the view from the camera's fields: position +0x3C, target +0x64
        float* position = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(camera) + 0x3C);
        float* target = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(camera) + 0x64);
        SetScreen(frame);
        float eye[3], look[3];
        uint32_t race, sex;
        if (frame == 1 && g_zoom > 0 && TargetKnown(position, target) && CreationRaceSex(&race, &sex)
            && ZoomView(position, g_settings, race, sex, g_zoom, eye, look))
        {
            const float keep[3] = { target[0], target[1], target[2] };
            target[0] = look[0]; target[1] = look[1]; target[2] = look[2];   // for this call only
            const uintptr_t result = g_cameraMatrix(camera, out, flag);
            target[0] = keep[0]; target[1] = keep[1]; target[2] = keep[2];
            return result;
        }
        if (frame == 2 || !CreationRaceSex(&race, &sex)) race = sex = 0;   // the list: the scene's own tilt
        const float tilt = TiltOf(position, target, g_settings, race, sex);
        float turned[3] = { target[0], target[1], target[2] };
        bool turns = false;
        float k = 0;
        const int i = TargetKnown(position, target) ? Find(position, &k) : -1;
        if (i >= 0 && TurnAt(kScenes[i]) != 0)
        {
            float view[3]; SceneView(kScenes[i], k, view);
            for (int j = 0; j < 3; ++j) turned[j] = position[j] + view[j];
            turns = true;
        }
        if (tilt == 0 && !turns) return g_cameraMatrix(camera, out, flag);
        const float keep[3] = { target[0], target[1], target[2] };
        target[0] = turned[0]; target[1] = turned[1];
        target[2] = turned[2] - tilt;     // for this call only: the camera is given back as it was
        const uintptr_t result = g_cameraMatrix(camera, out, flag);
        target[0] = keep[0]; target[1] = keep[1]; target[2] = keep[2];
        return result;
    }
    }
}
