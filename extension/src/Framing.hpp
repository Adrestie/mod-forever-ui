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

// The creation screen's framing (Maitre, 23/12/2026): each race and sex at a size that grows with
// its height, the feet above the class frame, the head under the top of the screen. Client
// 3.3.5a build 12340; FramingTable.hpp gives the values (extension/framing/framing_table.py).
//
//   * The character's scale. 0x4E0160 (the creation screen's "set facing": SetCharacterCreateFacing,
//     and each rebuild of the character in 0x4E13A0, race, sex, class or appearance) stores the
//     angle in 0xB6B188 and sets the character model's transform ([[0xB6B1A0]+0x38], 0x8251D0:
//     position 0, angle, scale 1). After it, the transform is set again with the same angle and
//     the scale of the race ([0xB6B1A0]+0x18) and sex (+0x1C). The scale is around the model's
//     origin, its feet; the scene does not move.
//   * The setting file cadrage.txt (see Settings) lets the size and the feet be tuned game open.
//   * The view (v3, 23/12/2026). The model frame (0x95FC30) points its view through 0x4BF0C0 ->
//     0x4BECF0, which takes the direction from the camera's own fields (target +0x64 minus position
//     +0x3C) with the eye at the origin, then places it with the position read through 0x4C1290
//     (property 7; the copy of the target, property 8, is never used). For the creation frame's
//     camera (SetCharCustomizeFrame: [0xB6B184], camera at +0x2A4): the scenes Maitre validated
//     (frozen: Dwarf, BloodElf) keep b4f2d02's lowered position and no tilt; the others keep their
//     camera's height and tilt: the target's z is lowered for the 0x4BF0C0 call only, then put back.
//
// Nothing changes for a race or sex outside the table, a scene that is not known by its camera's
// place, a null pointer, or code that is not the original (another build, a patch, a hook already
// placed there): then the extension leaves the framing as the game has it.

#pragma once

#include <cstdint>

namespace foreverui::framing
{
    constexpr uintptr_t kSetFacing       = 0x004E0160;
    constexpr uintptr_t kCameraProperty  = 0x004C1290;
    constexpr uintptr_t kModelTransform  = 0x008251D0;
    constexpr uintptr_t kCameraMatrix    = 0x004BF0C0;
    constexpr uintptr_t kSelectFacing    = 0x004E2E70;   ///< the character list's facing: places the selected model

    /// The five functions are the original code.
    bool OriginalsUnchanged(const char** which);

    using SetFacingFn = void(__cdecl*)(float facing);
    using SelectFacingFn = void(__cdecl*)(float facing);
    using CameraPropertyFn = uintptr_t(__cdecl*)(void* object, uint32_t id, float* out);
    using CameraMatrixFn = uintptr_t(__cdecl*)(void* camera, void* out, uint32_t flag);

    /// The next link of each hook (set by HookAttach).
    extern SetFacingFn g_setFacing;
    extern SelectFacingFn g_selectFacing;
    extern CameraPropertyFn g_cameraProperty;
    extern CameraMatrixFn g_cameraMatrix;

    void __cdecl SetFacing(float facing);
    /// The list's facing (radians; [0xB6B204]): the original places the selected character at scale 1, then
    /// in a list decor that has them the character is placed again at its size and turned with the eye.
    void __cdecl SelectFacing(float facing);
    uintptr_t __cdecl CameraProperty(void* object, uint32_t id, float* out);
    uintptr_t __cdecl CameraMatrix(void* camera, void* out, uint32_t flag);
    /// The camera angle the screens' frames draw with: the 16:9 vertical angle kept in a frame narrower than 16:9
    /// (rect: the frame's rectangle as 0x4BECF0 reads it, width r[3]-r[1] over height r[2]-r[0]); else angle.
    float WideAngle(float angle, const void* rect);

    /// The scale of a race and sex, or 0 when the table has none.
    float ScaleOf(uint32_t race, uint32_t sex);
    /// The setting file, Extensions\\wxl-forever-ui\\cadrage.txt, read at each rebuild of the
    /// character; every line is optional, a missing file, line or value out of bounds keeps the
    /// table's value:
    ///   taille = 1.0          all scales times this (0.7 to 1.4)
    ///   taille.<race>.<sex> = 1.0   one race (ChrRaces id) and sex (0 male, 1 female), times this
    ///                         on top (0.5 to 2.0); the last line for it wins
    ///   pieds = 0.235         the feet's height on screen in every scene (0.15 to 0.45)
    ///   pieds.<Scene> = 0.235 the same for one scene (Human, Orc, Dwarf, NightElf, Scourge, Tauren,
    ///                         BloodElf, Draenei): the view tilts, the camera keeps its height
    ///   tour.<Scene> = 0      a decor's turn (degrees, -45 to 45; DecorAlliance, DecorHorde, Select_ui_<race>):
    ///                         the eye turns around the character, the character with it (DecorAlliance = 17.5
    ///                         was the ledge angle of 23/12/2026)
    struct Settings
    {
        static constexpr int kMaxRaces = 128, kMaxScenes = 64;
        struct RaceSize { uint32_t race, sex; float size; };
        float size = 1.0f;
        float feet = 0;                     ///< 0: the table's
        float sceneFeet[kMaxScenes] = {};   ///< 0: none
        float sceneTurn[kMaxScenes] = {};   ///< radians, when sceneTurnSet
        bool sceneTurnSet[kMaxScenes] = {}; ///< tour.<scene> = degrees (-45 to 45)
        RaceSize races[kMaxRaces] = {};
        int raceCount = 0;
        float SizeOf(uint32_t race, uint32_t sex) const;
        float FeetOf(int scene, float normal) const;
        float TurnOf(int scene, float normal) const;
    };
    void ParseSetting(const char* line, Settings& settings);

    /// The descent of the camera's position (property 7) whose value is out (a known scene's camera,
    /// at any scale): frozen scenes only; 0 for anything else.
    float DescentOf(uint32_t id, const float* out, const Settings& settings);
    /// The target's descent (the tilt) for a camera at position and target (a known scene's, at the
    /// same scale, not frozen), with these settings; in a decor scene, race and sex's own; 0 for anything else.
    float TiltOf(const float* position, const float* target, const Settings& settings, uint32_t race = 0, uint32_t sex = 0);
    /// The whole move of the camera's position (property 7) whose value is out: a decor's eye moved
    /// forward (Scene::move), a frozen scene's descent; false (and 0) for anything else.
    bool MoveOf(uint32_t id, const float* out, const Settings& settings, float* move);
    /// The turn (radians) of the scene whose camera is at position, 0 for anything else; the creation
    /// character is turned by the last one seen (CurrentTurn).
    float TurnOf(const float* position);
    float CurrentTurn();
    /// The screen whose camera is read: 1 creation, 2 the character list (SetCharSelectModelFrame:
    /// [0xB6B1FC], camera at +0x2A4). Each screen sees only its own scenes (Scene::select).
    void SetScreen(int screen);
    /// The list decor shown (its stem, "ui_goblin"; null or unknown: none): decors that share one
    /// camera are told apart by it. Lua: ForeverUI_SetDecor(stem), called by the interface.
    void SetDecor(const char* stem);
    int __cdecl LuaSetDecor(void* L);
    /// True when position and target are a known scene's camera at the same scale.
    bool TargetKnown(const float* position, const float* target);

    /// The zoom (0 to 100, ForeverUI_SetCreationZoom): 0 leaves the view exactly as above. Otherwise
    /// the eye slides toward the character's eyes (aim x scale) down to the distance that shows the
    /// view height at full zoom, never nearer than kNearest, and the view turns to the eyes.
    constexpr float kNearest = 0.6f;   ///< M2 units; the cameras' near plane is 0.222
    void SetZoom(float zoom);
    float Zoom();
    /// For a camera at position (a known scene's, any scale): the eye and the value of the camera's
    /// target field that make the view of race and sex at this zoom; false at zoom 0 or for
    /// anything unknown.
    bool ZoomView(const float* position, const Settings& settings, uint32_t race, uint32_t sex, float zoom,
                  float* eye, float* look);
    int __cdecl LuaSetZoom(void* L);
    /// The form shown on the creation screen (Maitre, 24/12/2026 15:36: a button for the races of two
    /// forms): the race of the model shown, as wxl-modern-char's ModernLook_Form gives it (1 for a
    /// worgen's human form, 33 for a dracthyr's Visage; 0 or anything else: the character's own). The
    /// creation structure keeps the character's race (22, 50, 51): the size and the zoom then follow
    /// the race shown, a Visage in the table as 330 (Alliance, from 50) or 331 (Horde, from 51).
    /// Lua: ForeverUI_SetCreationForm(race), called by the interface.
    void SetForm(uint32_t race);
    uint32_t ShownRace(uint32_t race);
    int __cdecl LuaSetForm(void* L);
    const Settings& CurrentSettings();
}
