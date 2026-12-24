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

// wxl-forever-ui: the WarcraftXL extension that gives ForeverUI the appearance indexes and
// names (see Functions.hpp). No byte of the game is changed: the two functions are registered
// under the names of the originals, which they call, through two points WarcraftXL chains
// between extensions:
//   * FrameXML_CreateFrames (0x814340), the last call before an interface is loaded on a fresh
//     script context: the glue screens', the game's, again after each /reload and each return to
//     the character list. The client registered its own functions just before, so ours replace
//     them for the whole life of the context.
//   * the check of script callbacks (0x86B5A0), which refuses any function outside Wow.exe: ours
//     pass, every other pointer goes on to the next link.

#include "Framing.hpp"
#include "Functions.hpp"
#include "Settings.hpp"
#include "wxl/PluginApi.h"

#include <cstddef>
#include <cstring>

namespace
{
    constexpr const char* kName = "wxl-forever-ui";

    constexpr uintptr_t kInterfaceLoad      = 0x00814340;  ///< FrameXML_CreateFrames
    constexpr uintptr_t kValidateCallback   = 0x0086B5A0;  ///< the callback check
    constexpr uintptr_t kRegisterFunction   = 0x00817F90;  ///< FrameScript_RegisterFunction

    using InterfaceLoadFn = int(__cdecl*)(const char* toc, const char* addOn, void* md5, void* status);
    using ValidateFn      = void(__cdecl*)(uintptr_t function);
    using RegisterFn      = void(__cdecl*)(const char* name, int(__cdecl* function)(void*));

    const WXL_Api*  g_api = nullptr;
    InterfaceLoadFn g_load = nullptr;
    ValidateFn      g_validate = nullptr;
    bool            g_framing = false;   ///< the three framing hooks are in place

    bool Ours(uintptr_t function)
    {
        return function == reinterpret_cast<uintptr_t>(&foreverui::CycleCharCustomization)
            || function == reinterpret_cast<uintptr_t>(&foreverui::GetBarberShopStyleInfo)
            || function == reinterpret_cast<uintptr_t>(&foreverui::GetCharacterRace)
            || function == reinterpret_cast<uintptr_t>(&foreverui::settings::LuaInfo)
            || function == reinterpret_cast<uintptr_t>(&foreverui::settings::LuaSetting)
            || function == reinterpret_cast<uintptr_t>(&foreverui::settings::LuaChoice)
            || function == reinterpret_cast<uintptr_t>(&foreverui::settings::LuaSet)
            || function == reinterpret_cast<uintptr_t>(&foreverui::settings::LuaSave)
            || (g_framing && (function == reinterpret_cast<uintptr_t>(&foreverui::framing::LuaSetZoom)
                              || function == reinterpret_cast<uintptr_t>(&foreverui::framing::LuaSetDecor)
                              || function == reinterpret_cast<uintptr_t>(&foreverui::framing::LuaSetForm)));
    }

    void __cdecl OnValidate(uintptr_t function)
    {
        if (Ours(function)) return;
        g_validate(function);
    }

    bool Names(const char* toc, const char* file) { return toc && std::strstr(toc, file); }

    int __cdecl OnInterfaceLoad(const char* toc, const char* addOn, void* md5, void* status)
    {
        const RegisterFn reg = reinterpret_cast<RegisterFn>(kRegisterFunction);
        // Each function goes only where the client has its original: the creation screen is a
        // glue screen, the barber is in the game.
        if (Names(toc, "GlueXML.toc"))
        {
            reg("CycleCharCustomization", &foreverui::CycleCharCustomization);
            reg("ForeverUI_GetCharacterRace", &foreverui::GetCharacterRace);
            if (g_framing)
            {
                reg("ForeverUI_SetCreationZoom", &foreverui::framing::LuaSetZoom);
                reg("ForeverUI_SetDecor", &foreverui::framing::LuaSetDecor);
                reg("ForeverUI_SetCreationForm", &foreverui::framing::LuaSetForm);
            }
        }
        else if (Names(toc, "FrameXML.toc"))
        {
            reg("GetBarberShopStyleInfo", &foreverui::GetBarberShopStyleInfo);
            // the Rendu tab of the Video window (Settings.hpp): the settings other extensions publish
            reg("ForeverUI_SettingsInfo", &foreverui::settings::LuaInfo);
            reg("ForeverUI_Setting", &foreverui::settings::LuaSetting);
            reg("ForeverUI_SettingChoice", &foreverui::settings::LuaChoice);
            reg("ForeverUI_SetSetting", &foreverui::settings::LuaSet);
            reg("ForeverUI_SaveSettings", &foreverui::settings::LuaSave);
        }
        return g_load(toc, addOn, md5, status);
    }

    /// The creation screen's framing (Framing.hpp), on its own: the two functions do not depend on it.
    void AttachFraming(const WXL_Api* api)
    {
        const char* which = nullptr;
        if (!foreverui::framing::OriginalsUnchanged(&which))
        {
            api->Log(WXL_LOG_WARN, kName, "framing not active: %s is not the original code", which);
            return;
        }
        if (!api->HookAttach("ForeverUI.CreationFacing", foreverui::framing::kSetFacing,
                             reinterpret_cast<void*>(&foreverui::framing::SetFacing),
                             reinterpret_cast<void**>(&foreverui::framing::g_setFacing), WXL_HOOK_DEFAULT_PRIORITY))
        {
            api->Log(WXL_LOG_ERROR, kName, "framing not active: the creation facing could not be hooked");
            return;
        }
        if (!api->HookAttach("ForeverUI.CameraProperty", foreverui::framing::kCameraProperty,
                             reinterpret_cast<void*>(&foreverui::framing::CameraProperty),
                             reinterpret_cast<void**>(&foreverui::framing::g_cameraProperty), WXL_HOOK_DEFAULT_PRIORITY))
        {
            // the scale alone: the characters fit the screen, their feet may stay behind the class frame
            api->Log(WXL_LOG_ERROR, kName, "framing: the camera property could not be hooked, scale only");
            return;
        }
        if (!api->HookAttach("ForeverUI.CameraMatrix", foreverui::framing::kCameraMatrix,
                             reinterpret_cast<void*>(&foreverui::framing::CameraMatrix),
                             reinterpret_cast<void**>(&foreverui::framing::g_cameraMatrix), WXL_HOOK_DEFAULT_PRIORITY))
        {
            api->Log(WXL_LOG_ERROR, kName, "framing: the camera matrix could not be hooked, no tilt");
            return;
        }
        if (!api->HookAttach("ForeverUI.SelectFacing", foreverui::framing::kSelectFacing,
                             reinterpret_cast<void*>(&foreverui::framing::SelectFacing),
                             reinterpret_cast<void**>(&foreverui::framing::g_selectFacing), WXL_HOOK_DEFAULT_PRIORITY))
            api->Log(WXL_LOG_WARN, kName, "framing: the list facing could not be hooked, list decors at scale 1, not turned");
        g_framing = true;
        api->Log(WXL_LOG_INFO, kName, "framing ready: creation scale per race and sex, view tilted per scene, zoom");
    }
}

extern "C" __declspec(dllexport) const WXL_PluginInfo* __cdecl WXL_Query(void)
{
    static const WXL_PluginInfo info = { sizeof(WXL_PluginInfo), WXL_API_VERSION, kName, 1, WXL_CLIENT_BUILD };
    return &info;
}

extern "C" __declspec(dllexport) int __cdecl WXL_Load(const WXL_Api* api)
{
    g_api = api;
    if (api->structSize >= offsetof(WXL_Api, GetInterface) + sizeof(void*))
        foreverui::settings::Init(api->GetInterface);
    if (api->structSize < offsetof(WXL_Api, HookAttach) + sizeof(void*))
    {
        api->Log(WXL_LOG_ERROR, kName, "not active: WarcraftXL too old (no HookAttach)");
        return 1;
    }
    AttachFraming(api);
    const char* which = nullptr;
    if (!foreverui::OriginalsUnchanged(&which))
    {
        // a Wow.exe patched by ForeverUIPatcher (it already gives these values), another build,
        // or a hook already placed there
        api->Log(WXL_LOG_WARN, kName, "not active: %s is not the original code (Wow.exe patched by ForeverUIPatcher, other build, or already hooked)", which);
        return 1;
    }
    if (!api->HookAttach("ForeverUI.ValidateFunction", kValidateCallback, reinterpret_cast<void*>(&OnValidate),
                         reinterpret_cast<void**>(&g_validate), WXL_HOOK_DEFAULT_PRIORITY))
    {
        api->Log(WXL_LOG_ERROR, kName, "not active: the callback check could not be hooked");
        return 1;
    }
    if (!api->HookAttach("ForeverUI.LoadInterface", kInterfaceLoad, reinterpret_cast<void*>(&OnInterfaceLoad),
                         reinterpret_cast<void**>(&g_load), WXL_HOOK_DEFAULT_PRIORITY))
    {
        // the callback check lets our two pointers through, but nothing registers them: harmless
        api->Log(WXL_LOG_ERROR, kName, "not active: the interface load could not be hooked");
        return 1;
    }
    api->Log(WXL_LOG_INFO, kName, "ready: CycleCharCustomization and GetBarberShopStyleInfo give the appearance indexes and names");
    return 1;
}
