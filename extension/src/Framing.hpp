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
//   * The view. The model frame (0x95FC30) reads its camera's position (property 7) and target
//     (property 8) through 0x4C1290 each time it draws. When the camera is the one of the creation
//     frame (SetCharCustomizeFrame: [0xB6B184], camera at +0x2A4), the values handed back are
//     lowered by the scene's descent; the camera object itself is never written, so nothing adds
//     up and nothing is left behind on another screen.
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

    /// The three functions are the original code.
    bool OriginalsUnchanged(const char** which);

    using SetFacingFn = void(__cdecl*)(float facing);
    using CameraPropertyFn = uintptr_t(__cdecl*)(void* object, uint32_t id, float* out);

    /// The next link of each hook (set by HookAttach).
    extern SetFacingFn g_setFacing;
    extern CameraPropertyFn g_cameraProperty;

    void __cdecl SetFacing(float facing);
    uintptr_t __cdecl CameraProperty(void* object, uint32_t id, float* out);

    /// The scale of a race and sex, or 0 when the table has none.
    float ScaleOf(uint32_t race, uint32_t sex);
    /// The descent of a camera property (7 position, 8 target) whose value is out (a known scene's
    /// camera, at any scale), for the feet at that height on screen; 0 when the value is no known
    /// scene's.
    float DescentOf(uint32_t id, const float* out, float feet);

    /// The setting file, Extensions\\wxl-forever-ui\\cadrage.txt, read at each rebuild of the
    /// character: "taille = 1.0" (all scales times this, 0.7 to 1.4) and "pieds = 0.33" (feet height
    /// on screen, 0.20 to 0.45). A missing file, line or value out of bounds keeps the normal value.
    struct Settings { float size = 1.0f; float feet = 0.33f; };
    void ParseSetting(const char* line, Settings& settings);
    const Settings& CurrentSettings();
}
