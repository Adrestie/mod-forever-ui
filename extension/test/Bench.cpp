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

// Out-of-game bench: runs the game's real code for the two functions, without the game.
//
//   bench.exe extension <Wow.exe>   the extension's functions over the original code
//   bench.exe patch     <Wow.exe>   the functions of a Wow.exe patched by ForeverUIPatcher
//   bench.exe framing   <Wow.exe>   the creation screen's framing (Framing.hpp) over the original code:
//                                   every case checks itself, the last line counts the failures
//
// The image is mapped at its own address (0x400000; this program lives at 0x20000000), the
// Lua calls and the routines around the two functions are sent to fakes (a jump written at
// their entry), the game data they read is filled in, and every case prints what the call
// handed back. The two outputs must be the same.

#include "../src/Framing.hpp"
#include "../src/FramingTable.hpp"
#include "../src/Functions.hpp"
#include "../src/Settings.hpp"
#include "../include/ForeverSettings.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    // --- a Lua state: the arguments of the call, what it pushed ------------------------------------
    struct Value { int kind; double number; std::string text; };   // kind: 0 nil, 3 number, 4 string
    struct State { std::vector<Value> args; std::string out; int errors = 0; };

    void Out(State* L, const char* s) { L->out += s; L->out += ' '; }

    int __cdecl IsNumber(State* L, int i)
    { return i >= 1 && i <= int(L->args.size()) && L->args[i - 1].kind == 3; }
    double __cdecl ToNumber(State* L, int i)
    { return IsNumber(L, i) ? L->args[i - 1].number : 0; }
    void __cdecl PushNumber(State* L, double v)
    { char b[64]; snprintf(b, sizeof b, "%.17g", v); Out(L, b); }
    void __cdecl PushInteger(State* L, int v)
    { char b[64]; snprintf(b, sizeof b, "int:%d", v); Out(L, b); }
    void __cdecl PushNil(State* L) { Out(L, "nil"); }
    int __cdecl IsString(State* L, int i)
    { return i >= 1 && i <= int(L->args.size()) && (L->args[i - 1].kind == 4 || L->args[i - 1].kind == 3); }
    const char* __cdecl ToLString(State* L, int i, size_t* len)
    {
        if (!IsString(L, i)) return nullptr;
        Value& v = L->args[i - 1];
        if (v.kind == 3) { char b[64]; snprintf(b, sizeof b, "%.14g", v.number); v.text = b; }
        if (len) *len = v.text.size();
        return v.text.c_str();
    }
    void __cdecl PushString(State* L, const char* s) { Out(L, (std::string("'") + (s ? s : "(null)") + "'").c_str()); }
    void __cdecl LuaError(State* L, const char*, ...) { ++L->errors; Out(L, "ERROR"); }

    // --- the game around the two functions ---------------------------------------------------------
    alignas(16) uint8_t g_creation[0x40];   // appearance object of the creation screen
    alignas(16) uint8_t g_appearance[0x40]; // the player's, at the barber
    alignas(16) uint8_t g_unit[0x100];      // the player's unit fields
    alignas(16) uint8_t g_player[0xC00];
    bool g_noAppearance = false;

    struct Row { int id, type; const char* name; int unused, flag, race, sex, number; };
    static_assert(sizeof(Row) == 0x20);
    std::vector<Row> g_rows;

    struct Record { int id, type; const char* name; const char* description; float cost; };
    Record g_records[4] = {
        { 1, 0, "Style", "style desc", 0.5f }, { 2, 1, "Color", "color desc", 0.25f },
        { 3, 2, "Beard", "beard desc", 0.75f }, { 4, 3, "Skin", "skin desc", 1.0f } };

    const uint8_t* __cdecl ActivePlayer()
    {
        *reinterpret_cast<uint8_t**>(g_player + 0xD0) = g_unit;
        *reinterpret_cast<uint8_t**>(g_player + 0xB4C) = g_noAppearance ? nullptr : g_appearance;
        return g_player;
    }
    float __cdecl Cost(int, int level, int) { return 100.0f + level; }
    const Record* __cdecl CurrentRecord(int setting) { return &g_records[setting & 3]; }
    bool __cdecl IsCurrent(int setting) { return setting % 2 == 0; }
    /// The barber's table hands back a node, the row at +8.
    struct Node { void* link; void* next; const Row* row; };
    Node g_node;
    const Node* __cdecl Lookup(int type, int race, int sex, int number)
    {
        for (const Row& r : g_rows)
            if (r.type == type && r.race == race && (r.sex == sex || r.sex == -1) && r.number == number)
            {
                g_node = { nullptr, nullptr, &r };
                return &g_node;
            }
        return nullptr;
    }
    /// The creation step: moves the setting by the offset.
    void __cdecl CreationStep(int setting, int offset)
    {
        static const int field[5] = { 0x28, 0x2C, 0x34, 0x24, 0x30 };
        if (unsigned(setting) < 5) *reinterpret_cast<int*>(g_creation + field[setting]) += offset;
    }

    // --- mapping the image ---------------------------------------------------------------------------
    void Jump(uintptr_t from, const void* to)
    {
        uint8_t* p = reinterpret_cast<uint8_t*>(from);
        p[0] = 0xE9;
        *reinterpret_cast<int32_t*>(p + 1) = int32_t(reinterpret_cast<uintptr_t>(to) - (from + 5));
    }

    // Windows maps files of its own low in a new process, sometimes at 0x400000: the bench starts
    // itself again suspended and reserves the image's range in that copy before it runs.
    constexpr SIZE_T kReserve = 0x01000000;
    void* g_reserved = reinterpret_cast<void*>(0x400000);

    int Relaunch()
    {
        std::wstring line = GetCommandLineW();
        line += L" --child";
        STARTUPINFOW si{ sizeof si };
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi))
        { printf("cannot start the bench again\n"); return 2; }
        if (!VirtualAllocEx(pi.hProcess, g_reserved, kReserve, MEM_RESERVE, PAGE_EXECUTE_READWRITE))
        { printf("0x400000 is taken in the new process too\n"); TerminateProcess(pi.hProcess, 2); return 2; }
        ResumeThread(pi.hThread);
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 2;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        return int(code);
    }

    bool Map(const char* path)
    {
        FILE* f = fopen(path, "rb");
        if (!f) return false;
        std::vector<uint8_t> d;
        fseek(f, 0, SEEK_END); d.resize(ftell(f)); fseek(f, 0, SEEK_SET);
        fread(d.data(), 1, d.size(), f); fclose(f);
        auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(d.data());
        auto* nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(d.data() + dos->e_lfanew);
        const uintptr_t base = nt->OptionalHeader.ImageBase;
        void* at = base == 0x400000 && nt->OptionalHeader.SizeOfImage <= kReserve
            ? VirtualAlloc(reinterpret_cast<void*>(base), nt->OptionalHeader.SizeOfImage, MEM_COMMIT, PAGE_EXECUTE_READWRITE)
            : nullptr;
        if (at != reinterpret_cast<void*>(base))
        {
            MEMORY_BASIC_INFORMATION m{};
            VirtualQuery(reinterpret_cast<void*>(base), &m, sizeof m);
            printf("cannot map at 0x%X (reserved %p, size 0x%X; there: base %p, size 0x%X, state 0x%X, type 0x%X)\n",
                   unsigned(base), g_reserved, unsigned(nt->OptionalHeader.SizeOfImage), m.AllocationBase,
                   unsigned(m.RegionSize), unsigned(m.State), unsigned(m.Type));
            return false;
        }
        memcpy(at, d.data(), nt->OptionalHeader.SizeOfHeaders);
        auto* s = IMAGE_FIRST_SECTION(nt);
        for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
            if (s[i].SizeOfRawData)
                memcpy(reinterpret_cast<void*>(base + s[i].VirtualAddress), d.data() + s[i].PointerToRawData,
                       std::min<size_t>(s[i].SizeOfRawData, d.size() - s[i].PointerToRawData));
        return true;
    }

    void Fakes()
    {
        Jump(0x0084DF20, reinterpret_cast<const void*>(&IsNumber));
        Jump(0x0084E030, reinterpret_cast<const void*>(&ToNumber));
        Jump(0x0084E2A0, reinterpret_cast<const void*>(&PushNumber));
        Jump(0x0084E2D0, reinterpret_cast<const void*>(&PushInteger));
        Jump(0x0084E280, reinterpret_cast<const void*>(&PushNil));
        Jump(0x0084E350, reinterpret_cast<const void*>(&PushString));
        Jump(0x0084DF60, reinterpret_cast<const void*>(&IsString));
        Jump(0x0084E0E0, reinterpret_cast<const void*>(&ToLString));
        Jump(0x0084F280, reinterpret_cast<const void*>(&LuaError));
        Jump(0x004038F0, reinterpret_cast<const void*>(&ActivePlayer));
        Jump(0x007F6990, reinterpret_cast<const void*>(&Cost));
        Jump(0x0052E490, reinterpret_cast<const void*>(&CurrentRecord));
        Jump(0x0052E790, reinterpret_cast<const void*>(&IsCurrent));
        Jump(0x0052F760, reinterpret_cast<const void*>(&Lookup));
        Jump(0x004E01F0, reinterpret_cast<const void*>(&CreationStep));
    }

    // --- the cases -------------------------------------------------------------------------------------
    using Fn = int(__cdecl*)(void*);

    Value N(double v) { return { 3, v, {} }; }
    Value S(const char* s) { return { 4, 0, s }; }

    void Call(const char* label, Fn fn, std::vector<Value> args)
    {
        State L; L.args = args;
        const int count = fn(&L);
        printf("%-44s -> %d : %s\n", label, count, L.out.c_str());
    }

    void SetCreation(int race, int sex)
    {
        memset(g_creation, 0, sizeof g_creation);
        *reinterpret_cast<int*>(g_creation + 0x18) = race;
        *reinterpret_cast<int*>(g_creation + 0x1C) = sex;
        const int fields[5] = { 0x28, 0x2C, 0x34, 0x24, 0x30 };
        for (int i = 0; i < 5; ++i) *reinterpret_cast<int*>(g_creation + fields[i]) = 2 + i;
    }

    void SetBarber(int race, int sex)
    {
        memset(g_unit, 0, sizeof g_unit);
        *reinterpret_cast<int*>(g_unit + 0xC0) = 80;
        g_unit[0x44] = uint8_t(race);
        g_unit[0x46] = uint8_t(sex);
        const int fields[5] = { 0x34, 0x24, 0x30, 0x28, 0x2C };
        for (int i = 0; i < 5; ++i) *reinterpret_cast<int*>(g_appearance + fields[i]) = 7 + i;
    }

    void Table()
    {
        static char names[400][24];
        int k = 0;
        for (int race : { 2, 10, 22 })
            for (int type : { 0, 2, 3 })
                for (int sex : { 0, 1, -1 })
                    for (int number = 0; number < 4; ++number, ++k)
                    {
                        if (sex == -1 && type != 2) continue;   // a few rows for both sexes
                        snprintf(names[k], sizeof names[k], "r%d t%d s%d n%d", race, type, sex, number);
                        g_rows.push_back({ k, type, names[k], 0, 0, race, sex, number });
                    }
        *reinterpret_cast<int*>(0x00AD3238) = int(g_rows.size());
        *reinterpret_cast<const Row**>(0x00AD324C) = g_rows.data();
    }

    // --- the framing -----------------------------------------------------------------------------------
    struct TransformCall { void* model; float position[3]; float facing, scale; };
    std::vector<TransformCall> g_transforms;
    struct FakeModel
    {
        static void __fastcall Transform(void* model, void*, const float* position, float facing, float scale)
        { g_transforms.push_back({ model, { position[0], position[1], position[2] }, facing, scale }); }
    };
    int g_fail = 0, g_pass = 0;
    /// Whether two cameras lie on one line from the origin (the game hands one back scaled)
    bool ScaleOf3(const float* a, const float* b)
    {
        const float bb = b[0] * b[0] + b[1] * b[1] + b[2] * b[2];
        const float k = (a[0] * b[0] + a[1] * b[1] + a[2] * b[2]) / bb;
        const float dx = a[0] - k * b[0], dy = a[1] - k * b[1], dz = a[2] - k * b[2];
        return k > 0.01f && std::sqrt(dx * dx + dy * dy + dz * dz) <= 0.001f * k * std::sqrt(bb) + 0.001f;
    }
    void Check(bool ok, const char* what)
    {
        if (ok) ++g_pass; else { ++g_fail; printf("FAIL %s\n", what); }
    }

    int Framing()
    {
        using namespace foreverui::framing;
        setvbuf(stdout, nullptr, _IONBF, 0);   // a crash leaves every line before it
        const char* which = "";
        Check(OriginalsUnchanged(&which), "originals unchanged in this Wow.exe");
        // a byte changed in each function: the framing stays out
        for (uintptr_t at : { kSetFacing + 0x2C, kCameraProperty + 0x0E, kModelTransform + 0x03, kCameraMatrix + 0x0C, kSelectFacing + 0x10 })
        {
            uint8_t* p = reinterpret_cast<uint8_t*>(at);
            const uint8_t keep = *p; *p ^= 0xFF;
            char what[96]; snprintf(what, sizeof what, "a changed byte at 0x%X is seen", unsigned(at));
            Check(!OriginalsUnchanged(&which), what);
            *p = keep;
        }
        Jump(kModelTransform, reinterpret_cast<const void*>(&FakeModel::Transform));
        g_setFacing = reinterpret_cast<SetFacingFn>(kSetFacing);          // the original as the next link
        g_cameraProperty = reinterpret_cast<CameraPropertyFn>(kCameraProperty);

        // the scale: every race and sex of the table, then races and sexes outside it
        alignas(16) static uint8_t creation[0x40], model[0x10];
        *reinterpret_cast<uint8_t**>(0x00B6B1A0) = creation;
        *reinterpret_cast<uint8_t**>(creation + 0x38) = model;
        char what[160];
        auto facingCase = [&](uint32_t race, uint32_t sex, float want)
        {
            *reinterpret_cast<uint32_t*>(creation + 0x18) = race;
            *reinterpret_cast<uint32_t*>(creation + 0x1C) = sex;
            g_transforms.clear();
            SetFacing(0.75f);
            const bool stored = *reinterpret_cast<float*>(0x00B6B188) == 0.75f;
            const bool first = !g_transforms.empty() && g_transforms[0].model == model && g_transforms[0].scale == 1.0f && g_transforms[0].facing == 0.75f;
            const bool second = want > 0
                ? g_transforms.size() == 2 && g_transforms[1].model == model && g_transforms[1].scale == want && g_transforms[1].facing == 0.75f
                  && g_transforms[1].position[0] == 0 && g_transforms[1].position[1] == 0 && g_transforms[1].position[2] == 0
                : g_transforms.size() == 1;
            snprintf(what, sizeof what, "scale race %u sex %u -> %g (calls %zu)", race, sex, want, g_transforms.size());
            Check(stored && first && second, what);
            printf("scale race %2u sex %u -> %s\n", race, sex, want > 0 ? std::to_string(want).c_str() : "unchanged");
        };
        int known = 0;
        for (const Race& r : kRaces)
            for (uint32_t sex : { 0u, 1u }) { facingCase(r.id, sex, r.scale[sex]); ++known; }
        Check(known == 64, "64 cases in the table (30 races, the four peoples 44 to 51 included, and the Visage 330 and 331)");
        for (uint32_t race : { 0u, 12u, 21u, 32u, 33u, 43u, 53u, 99u, 0xFFFFFFFFu }) facingCase(race, 0, 0);
        for (uint32_t sex : { 2u, 3u, 0xFFFFFFFFu }) facingCase(1, sex, 0);
        *reinterpret_cast<uint8_t**>(creation + 0x38) = nullptr;   // no model: the original sets nothing, nor do we
        g_transforms.clear(); SetFacing(0.5f);
        Check(g_transforms.empty(), "no model: no transform");

        // the view: a camera object whose properties hold the values the frame reads
        struct Property { void* vtable; uint8_t pad[8]; uint8_t type, flags; uint8_t pad2[14]; float value[3]; };
        static_assert(offsetof(Property, type) == 0x0C && offsetof(Property, value) == 0x1C);
        static Property props[10];
        static void* table[10];
        alignas(16) static uint8_t camera[0x200], other[0x200], frame[0x400], selframe[0x400];
        for (int i = 0; i < 10; ++i) { props[i] = {}; props[i].type = 3; table[i] = &props[i]; }
        for (uint8_t* c : { camera, other })
        {
            *reinterpret_cast<uint32_t*>(c + 0xC) = 10;
            *reinterpret_cast<void***>(c + 0x10) = table;
        }
        *reinterpret_cast<uint8_t**>(frame + 0x2A4) = camera;
        *reinterpret_cast<uint8_t**>(selframe + 0x2A4) = camera;
        // which frame holds the camera: the creation's (0xB6B184) or the character list's (0xB6B1FC)
        bool onSelect = false;
        auto setFrames = [&](bool frameSet)
        {
            *reinterpret_cast<uint8_t**>(0x00B6B184) = frameSet && !onSelect ? frame : nullptr;
            *reinterpret_cast<uint8_t**>(0x00B6B1FC) = frameSet && onSelect ? selframe : nullptr;
        };
        auto viewCase = [&](const char* label, void* object, uint32_t id, const float* value, float want, bool frameSet,
                            const float* move = nullptr)
        {
            const float none[3] = { 0, 0, 0 };
            const float* mv = move ? move : none;
            setFrames(frameSet);
            memcpy(props[id].value, value, sizeof props[id].value);
            float out[3] = { -1, -1, -1 };
            const uintptr_t expect = reinterpret_cast<CameraPropertyFn>(kCameraProperty)(object, id, out);
            float plain[3]; memcpy(plain, out, sizeof plain);
            out[0] = out[1] = out[2] = -1;
            const uintptr_t got = CameraProperty(object, id, out);
            const bool ok = got == expect && std::fabs(out[0] - (plain[0] + mv[0])) < 1e-5f && std::fabs(out[1] - (plain[1] + mv[1])) < 1e-5f
                && std::fabs(out[2] - (plain[2] - want + mv[2])) < 1e-5f;
            snprintf(what, sizeof what, "%s id %u: z %g -> %g, want -%g (x %g -> %g + %g, y %g -> %g + %g)", label, id, plain[2], out[2], want,
                     plain[0], out[0], mv[0], plain[1], out[1], mv[1]);
            Check(ok, what);
            printf("view %-30s id %u z %.4f -> %.4f\n", label, id, plain[2], out[2]);
        };
        // the view matrix (0x4BF0C0): the target's z lowered for the call only, given back after
        struct FakeMatrix
        {
            static float& SeenZ() { static float z; return z; }
            static int& Calls() { static int n; return n; }
            static uint8_t*& Camera() { static uint8_t* c; return c; }
            static uintptr_t __cdecl Call(void* cam, void*, uint32_t)
            {
                ++Calls();
                SeenZ() = *reinterpret_cast<float*>(static_cast<uint8_t*>(cam) + 0x6C);
                return 0x1234;
            }
        };
        g_cameraMatrix = &FakeMatrix::Call;
        // defect 2: a frame narrower than 16:9 sees through the 16:9 vertical angle, for the call only
        {
            struct SeenAngle
            {
                static float& Angle() { static float a; return a; }
                static uintptr_t __cdecl Call(void* cam, void*, uint32_t)
                { Angle() = *reinterpret_cast<float*>(static_cast<uint8_t*>(cam) + 0x114); return 0x1234; }
            };
            const CameraMatrixFn keepFn = g_cameraMatrix;
            g_cameraMatrix = &SeenAngle::Call;
            const float fov = 0.9f;
            *reinterpret_cast<float*>(camera + 0x114) = fov;
            struct Fmt { const char* name; float w, h; bool narrow; };
            for (const Fmt& f : { Fmt{ "994x795", 994, 795, true }, Fmt{ "1440x900", 1440, 900, true }, Fmt{ "4:3", 1024, 768, true },
                                  Fmt{ "16:9", 1920, 1080, false }, Fmt{ "3840x1600", 3840, 1600, false } })
            for (int scr = 0; scr < 3; ++scr)
            {
                onSelect = scr == 2;
                setFrames(scr != 0);
                const float rect[4] = { 0, 0, f.h, f.w };   // 0x4BECF0: (r[3] - r[1]) / (r[2] - r[0]), width over height
                const float a = f.w / f.h;
                const float want = scr != 0 && f.narrow ? fov * std::sqrt((1 + a * a) / (1 + (16.0f / 9) * (16.0f / 9))) : fov;
                SeenAngle::Angle() = -1;
                const uintptr_t got = CameraMatrix(camera, const_cast<float*>(rect), 0);
                // the vertical angle the game makes of it: seen / sqrt(1 + a^2)
                const float vertical = SeenAngle::Angle() / std::sqrt(1 + a * a);
                const float wide = fov / std::sqrt(1 + (16.0f / 9) * (16.0f / 9));
                snprintf(what, sizeof what, "field %s, %s: angle seen %.5f want %.5f, vertical %.5f (16:9 %.5f), given back", f.name,
                         scr == 0 ? "no screen frame" : scr == 1 ? "creation" : "list", SeenAngle::Angle(), want, vertical, wide);
                Check(got == 0x1234 && std::fabs(SeenAngle::Angle() - want) < 1e-6f && *reinterpret_cast<float*>(camera + 0x114) == fov
                      && (scr == 0 || !f.narrow || std::fabs(vertical - wide) < 1e-6f), what);
            }
            onSelect = false;
            SeenAngle::Angle() = -1; setFrames(true);
            CameraMatrix(camera, nullptr, 0);
            Check(SeenAngle::Angle() == fov, "field: no rectangle, the angle as it is");
            const float flat[4] = { 0, 0, 0, 0 };
            SeenAngle::Angle() = -1; CameraMatrix(camera, const_cast<float*>(flat), 0);
            Check(SeenAngle::Angle() == fov, "field: an empty rectangle, the angle as it is");
            setFrames(false);
            g_cameraMatrix = keepFn;
        }
        auto matrixCase = [&](const char* label, uint8_t* cam, const float* pos, const float* tgt, float want, bool frameSet)
        {
            setFrames(frameSet);
            memcpy(cam + 0x3C, pos, 12); memcpy(cam + 0x64, tgt, 12);
            FakeMatrix::Calls() = 0;
            const uintptr_t got = CameraMatrix(cam, nullptr, 0);
            const float* after = reinterpret_cast<float*>(cam + 0x64);
            const bool ok = got == 0x1234 && FakeMatrix::Calls() == 1 && after[0] == tgt[0] && after[1] == tgt[1] && after[2] == tgt[2]
                && std::fabs(FakeMatrix::SeenZ() - (tgt[2] - want)) < 1e-5f
                && reinterpret_cast<float*>(cam + 0x3C)[2] == pos[2];
            snprintf(what, sizeof what, "matrix %s: target z %g seen %g, want -%g", label, tgt[2], FakeMatrix::SeenZ(), want);
            Check(ok, what);
            printf("tilt %-30s z %.4f -> %.4f\n", label, tgt[2], FakeMatrix::SeenZ());
        };
        // what b4f2d02 showed for the scenes and races Maitre validated (23/12 03:08-03:14)
        struct Frozen { const char* name; float descent; };
        for (const Frozen& f : { Frozen{ "Dwarf", 0.1196f }, Frozen{ "BloodElf", 0.4660f } })
        {
            bool found = false;
            for (const Scene& s : kScenes)
                if (!strcmp(s.name, f.name)) found = s.frozen && s.descent == f.descent;
            snprintf(what, sizeof what, "frozen scene %s keeps b4f2d02's descent %g", f.name, f.descent);
            Check(found, what);
        }
        // the races Maitre validated keep their place and size in the decors of the modern game: their scale
        // changed with the camera; framing_table.py refuses a table whose feet or top move by more than 0.005
        const Race* humanRace = nullptr;
        for (const Race& r : kRaces) if (r.id == 1) humanRace = &r;
        *reinterpret_cast<uint32_t*>(creation + 0x18) = 1;   // the scene loop below runs as a human man
        *reinterpret_cast<uint32_t*>(creation + 0x1C) = 0;
        int decorScenes = 0, selectScenes = 0, turned = 0;
        for (const Scene& s : kScenes)
            for (float k : { 1.0f, 0.4104f })   // the game hands the camera back scaled with the scene
              for (bool sel : { false, true })
              {
                onSelect = sel;
                SetDecor(s.select ? s.name + 7 : nullptr);   // what the interface names when it shows the decor
                bool shared = false;   // a scene of the other screen with this camera (ui_goblin and ui_horde)
                for (const Scene& o : kScenes)
                    if (o.select != s.select && ScaleOf3(o.camera, s.camera)) shared = true;
                if (sel != s.select && shared) continue;
                if (sel != s.select)
                {
                    // a scene of the other screen: nothing changes on this one
                    const float cam[3] = { k * s.camera[0], k * s.camera[1], k * s.camera[2] };
                    const float tgt[3] = { k * s.target[0], k * s.target[1], k * s.target[2] };
                    viewCase(sel ? "creation scene on the list" : "list scene on the creation", camera, 7, cam, 0, true);
                    matrixCase(sel ? "creation scene on the list" : "list scene on the creation", camera, cam, tgt, 0, true);
                    continue;
                }
                if (s.select) ++selectScenes;
                const float cam[3] = { k * s.camera[0], k * s.camera[1], k * s.camera[2] };
                const float tgt[3] = { k * s.target[0], k * s.target[1], k * s.target[2] };
                snprintf(what, sizeof what, "%s x%g", s.name, k);
                const std::string name = what;
                Check(s.frozen ? s.tilt == 0 : s.descent == 0 && (s.select || s.tilt > 0), "frozen: descent only; others: tilt only");
                Check(s.turn == 0 || s.decor || s.select, "only a decor turns");
                Check(s.size == 1.0f || (s.select && s.size >= 0.45f && s.size <= 2.2f), "a list decor's size (its attachment bone undone, 1.3 at most kept): 0.45 to 2.2");
                // the eye: moved, then turned around the character (computed here on its own)
                float mv[3] = { k * s.move[0], k * s.move[1], k * s.move[2] };
                if (s.turn != 0)
                {
                    const float rel[3] = { cam[0] + mv[0] - k * s.attach[0], cam[1] + mv[1] - k * s.attach[1] };
                    const float c = std::cos(s.turn), sn = std::sin(s.turn);
                    mv[0] = k * s.attach[0] + c * rel[0] - sn * rel[1] - cam[0];
                    mv[1] = k * s.attach[1] + sn * rel[0] + c * rel[1] - cam[1];
                    ++turned;
                }
                viewCase(name.c_str(), camera, 7, cam, k * s.descent, true, mv);
                if (s.turn != 0 && !sel)
                {
                    // the character turns with the eye: facing + turn, back to the facing on another scene
                    *reinterpret_cast<uint8_t**>(creation + 0x38) = model;
                    g_transforms.clear(); SetFacing(0.5f);
                    snprintf(what, sizeof what, "turned decor: the character turns as much (%zu calls, facing %g)", g_transforms.size(),
                             g_transforms.empty() ? -1.0f : g_transforms.back().facing);
                    Check(g_transforms.size() == 2 && std::fabs(g_transforms[1].facing - (0.5f + s.turn)) < 1e-6f, what);
                    // the view direction turned too, its height and tilt kept
                    memcpy(camera + 0x3C, cam, 12); memcpy(camera + 0x64, tgt, 12);
                    struct Seen { static uintptr_t __cdecl Call(void* c, void*, uint32_t)
                    { memcpy(Dir(), static_cast<uint8_t*>(c) + 0x64, 12); for (int j = 0; j < 3; ++j) Dir()[j] -= reinterpret_cast<float*>(static_cast<uint8_t*>(c) + 0x3C)[j]; return 0x1234; }
                      static float* Dir() { static float d[3]; return d; } };
                    g_cameraMatrix = &Seen::Call;
                    CameraMatrix(camera, nullptr, 0);
                    const float d0[2] = { tgt[0] - cam[0], tgt[1] - cam[1] };
                    const float c = std::cos(s.turn), sn = std::sin(s.turn);
                    Check(std::fabs(Seen::Dir()[0] - (c * d0[0] - sn * d0[1])) < 1e-4f && std::fabs(Seen::Dir()[1] - (sn * d0[0] + c * d0[1])) < 1e-4f
                          && memcmp(camera + 0x64, tgt, 12) == 0, "turned decor: the view turns for the call only");
                    g_cameraMatrix = &FakeMatrix::Call;
                }
                if (s.decor)
                {
                    ++decorScenes;
                    Check(s.move[0] != 0 || s.move[1] != 0, "decor scene: the eye moves forward");
                    Check(s.move[2] == 0, "decor scene: the eye keeps its height");
                }
                viewCase((name + " target").c_str(), camera, 8, tgt, 0, true);   // the copy of the target is never used
                viewCase("other camera", other, 7, cam, 0, true);
                viewCase("no frame", camera, 7, cam, 0, false);
                viewCase("property 9", camera, 9, cam, 0, true);
                viewCase("target as position", camera, 7, tgt, 0, true);
                const float moved[3] = { cam[0], cam[1], cam[2] + 1.0f };   // off the line of the scene's camera
                viewCase("unknown place", camera, 7, moved, 0, true);
                matrixCase(name.c_str(), camera, cam, tgt, s.frozen ? 0 : k * (s.decor ? humanRace->tilt[0] : s.tilt), true);
                if (s.select)
                {
                    // the list: no creation, no race: the scene's own tilt whatever the creation holds
                    *reinterpret_cast<uint8_t**>(0x00B6B1A0) = nullptr;
                    matrixCase((name + " no creation").c_str(), camera, cam, tgt, k * s.tilt, true);
                    *reinterpret_cast<uint8_t**>(0x00B6B1A0) = creation;
                    Check(s.move[2] == 0 && (s.move[0] != 0 || s.move[1] != 0) || s.move[0] == 0 && s.move[1] == 0,
                          "list decor: the eye keeps its height");
                }
                if (s.decor)
                    for (const Race& r : kRaces)
                        for (uint32_t sex : { 0u, 1u })
                        {
                            *reinterpret_cast<uint32_t*>(creation + 0x18) = r.id;
                            *reinterpret_cast<uint32_t*>(creation + 0x1C) = sex;
                            matrixCase((name + " race").c_str(), camera, cam, tgt, k * r.tilt[sex], true);
                            Check(r.tilt[sex] > 0, "decor: every race tilts the view down");
                        }
                *reinterpret_cast<uint32_t*>(creation + 0x18) = 1;
                *reinterpret_cast<uint32_t*>(creation + 0x1C) = 0;
                matrixCase("matrix other camera", other, cam, tgt, 0, true);
                matrixCase("matrix no frame", camera, cam, tgt, 0, false);
                const float half[3] = { tgt[0] * 0.5f, tgt[1] * 0.5f, tgt[2] * 0.5f };   // target at another scale
                matrixCase("matrix mixed scales", camera, cam, half, 0, true);
                matrixCase("matrix unknown place", camera, moved, tgt, 0, true);
                matrixCase("matrix position as target", camera, cam, cam, 0, true);
                // feet setting: the tilt follows, by perScreen per screen height; nothing on frozen scenes
                Settings st; st.feet = s.feet + 0.05f;
                const float want = s.frozen ? 0 : k * ((s.decor ? humanRace->tilt[0] : s.tilt) + 0.05f * s.perScreen);
                Check(std::fabs(TiltOf(cam, tgt, st, 1, 0) - want) < 1e-4f && DescentOf(7, cam, st) == k * s.descent,
                      "feet setting moves the tilt only, never a frozen scene");
              }
        onSelect = false;
        Check(decorScenes == 4, "two decor scenes (Alliance, Horde), at both scales");
        int listed = 0;
        for (const Scene& s : kScenes) listed += s.select;
        Check(selectScenes == 2 * listed && (listed == 0 || listed == 26), "the decors of the character list (none, or 26), at both scales");
        int turnedScenes = 0;
        for (const Scene& s : kScenes) turnedScenes += s.turn != 0;
        Check(turned == 2 * turnedScenes, "every turned decor's eye turned, at both scales");
        // the list: the selected character placed at its decor's size, turned with the eye (0x4E2E70)
        {
            alignas(16) static uint8_t list[0x198 * 2], object[0x40], listModel[0x10];
            *reinterpret_cast<uint8_t**>(list + 0x198 + 0x188) = object;
            *reinterpret_cast<uint8_t**>(object + 0x38) = listModel;
            *reinterpret_cast<uint32_t*>(0x00B6B200) = 1;
            *reinterpret_cast<uint32_t*>(0x00B6B23C) = 2;
            *reinterpret_cast<uint32_t*>(0x00AC436C) = 1;
            *reinterpret_cast<uint8_t**>(0x00B6B240) = list;
            // ForeverUI_GetCharacterRace: the race byte GetCharacterInfo reads (+0x178), 1 for the first
            {
                Fakes();
                list[0x178] = 50; list[0x198 + 0x178] = 45;
                std::string got;
                for (const Value& v : { Value{ 3, 1, "" }, Value{ 3, 2, "" }, Value{ 3, 3, "" }, Value{ 3, 0, "" }, Value{ 0, 0, "" }, Value{ 4, 0, "1" } })
                {
                    State L; L.args = { v };
                    const int n = foreverui::GetCharacterRace(&L);
                    got += std::to_string(n) + ":" + L.out + "| ";
                }
                printf("ForeverUI_GetCharacterRace 1, 2, 3, 0, nil, '1' -> %s\n", got.c_str());
                Check(got == "1:50 | 1:45 | 1:nil | 1:nil | 1:nil | 1:nil | ", "ForeverUI_GetCharacterRace: the race of characters 1 and 2, nil beyond and without a number");
                list[0x178] = 0; list[0x198 + 0x178] = 0;
            }
            g_selectFacing = reinterpret_cast<SelectFacingFn>(kSelectFacing);
            auto sceneOf = [](const char* name) -> const Scene* { for (const Scene& s : kScenes) if (!strcmp(s.name, name)) return &s; return nullptr; };
            auto placed = [&](const char* label, float facing, float scale, size_t calls)
            {
                const bool ok = g_transforms.size() == calls && (calls == 0 || (g_transforms.back().model == listModel
                    && std::fabs(g_transforms.back().facing - facing) < 1e-5f && std::fabs(g_transforms.back().scale - scale) < 1e-5f))
                    && *reinterpret_cast<float*>(0x00B6B204) == 0.3f;
                snprintf(what, sizeof what, "list %s: %zu calls, facing %g scale %g", label, g_transforms.size(),
                         g_transforms.empty() ? -1.0f : g_transforms.back().facing, g_transforms.empty() ? -1.0f : g_transforms.back().scale);
                Check(ok, what);
            };
            // a drawing of the list's camera (CameraProperty, frame 2)
            alignas(16) static uint8_t listCamera[0x200], listFrame[0x400];
            *reinterpret_cast<uint8_t**>(listFrame + 0x2A4) = listCamera;
            TransformCall lastPlaced = {};
            auto draw = [&]()
            {
                uint8_t* keepFrame = *reinterpret_cast<uint8_t**>(0x00B6B1FC);
                *reinterpret_cast<uint8_t**>(0x00B6B1FC) = listFrame;
                float out[3] = {};
                const CameraPropertyFn keep = g_cameraProperty;   // the game's getter: not on this bare camera
                g_cameraProperty = [](void*, uint32_t, float*) -> uintptr_t { return 1; };
                CameraProperty(listCamera, 7, out);
                g_cameraProperty = keep;
                *reinterpret_cast<uint8_t**>(0x00B6B1FC) = keepFrame;
            };
            // Midnight's figure: no turn in any list decor, a size only where the head would leave the image;
            // naming and drawing touch the model of the resized decors only, once, at their size
            const Scene* kulS = sceneOf("Select_ui_kultiran"); const Scene* worS = sceneOf("Select_ui_worgen");
            const bool anyPlaced = kulS && worS && kulS->size != 1.0f && worS->turn != 0;
            if (!anyPlaced)
            {
                *reinterpret_cast<float*>(0x00B6B204) = 0.3f;
                SetDecor(nullptr);
                for (const Scene& sc : kScenes)
                {
                    if (!sc.select) continue;
                    const bool plain = sc.size == 1.0f && sc.turn == 0;
                    g_transforms.clear(); SelectFacing(0.3f); SetDecor(sc.name + 7); draw(); draw();
                    const bool ok = plain ? (g_transforms.empty() || g_transforms.back().scale == 1.0f)
                                          : !g_transforms.empty() && std::fabs(g_transforms.back().scale - sc.size) < 1e-6f && std::fabs(g_transforms.back().facing - 0.3f - sc.turn) < 1e-5f;
                    snprintf(what, sizeof what, "list, Midnight's figure: %s chosen and drawn at size %.3f", sc.name, sc.size);
                    Check(ok, what);
                }
                SetDecor(nullptr);
            }
            if (const Scene* kul = anyPlaced ? sceneOf("Select_ui_kultiran") : nullptr)
            {
                *reinterpret_cast<float*>(0x00B6B204) = 0.3f;
                const Scene* wor = sceneOf("Select_ui_worgen");
                g_transforms.clear(); SetDecor("ui_kultiran"); placed("named decor: no model touched", 0, 0, 0);
                g_transforms.clear(); draw(); placed("first drawing, larger", 0.3f, kul->size, 1);
                g_transforms.clear(); draw(); placed("next drawing: once only", 0, 0, 0);
                g_transforms.clear(); SelectFacing(0.3f); placed("game's facing, larger", 0.3f, kul->size, 2);
                Check(g_transforms.size() == 2 && g_transforms[0].scale == 1.0f, "list: the game's own placing first");
                g_transforms.clear(); SetDecor("ui_kultiran"); draw(); placed("same decor named again", 0, 0, 0);
                g_transforms.clear(); SetDecor("ui_worgen"); placed("turned decor named", 0, 0, 0);
                g_transforms.clear(); draw(); placed("turned decor drawn", 0.3f + wor->turn, wor->size, 1);
                g_transforms.clear(); SetDecor("ui_gnome"); draw(); placed("plain decor after ours: the game's size again", 0.3f, 1.0f, 1);
                g_transforms.clear(); SetDecor("ui_orcclan"); draw(); placed("plain after plain: nothing", 0, 0, 0);
                g_transforms.clear(); SelectFacing(0.3f); placed("plain decor facing: the game's only", 0.3f, 1.0f, 1);
                *reinterpret_cast<uint8_t**>(object + 0x38) = nullptr;   // the character has no model yet
                g_transforms.clear(); SetDecor("ui_kultiran"); draw(); SelectFacing(0.3f);
                Check(g_transforms.empty(), "list: no model, nothing placed");
                *reinterpret_cast<uint8_t**>(object + 0x38) = listModel;
                *reinterpret_cast<uint32_t*>(0x00AC436C) = 2;   // index past the list
                g_transforms.clear(); SetDecor("ui_worgen"); draw();
                Check(g_transforms.empty(), "list: index past the list, nothing placed");
                *reinterpret_cast<uint32_t*>(0x00AC436C) = 1;
                Check(kul->size != 1.0f && wor->turn != 0, "Kul Tiran resized, worgen turned");
                // The game's order (0x4E3CD0, then the interface): a character is chosen, the game places it
                // with 0x4E2E70(0) under the decor still named, then the interface names its decor; the next
                // drawing must show it at its decor's size and turn, as 1eae447b placed it at SetDecor (same
                // formula: facing + turn, size; the list has one size per decor, men and women alike)
                auto shown = [&](const char* label, const Scene* sc)
                {
                    const float turn = sc ? sc->turn : 0.0f, size = sc ? sc->size : 1.0f;
                    g_transforms.clear();
                    draw();
                    // what is drawn: the last placing of the model, ours this frame or an earlier one
                    const bool ok = (g_transforms.empty() ? lastPlaced.model == listModel && std::fabs(lastPlaced.facing - turn) < 1e-5f && std::fabs(lastPlaced.scale - size) < 1e-5f
                                                          : g_transforms.back().model == listModel && std::fabs(g_transforms.back().facing - turn) < 1e-5f && std::fabs(g_transforms.back().scale - size) < 1e-5f);
                    if (!g_transforms.empty()) lastPlaced = g_transforms.back();
                    snprintf(what, sizeof what, "list order: %s drawn at its decor's size %.3f and turn %.3f", label, size, turn);
                    Check(ok, what);
                };
                auto choose = [&](const char* stem)
                {
                    *reinterpret_cast<float*>(0x00B6B204) = 0.0f;
                    g_transforms.clear();
                    SelectFacing(0.0f);
                    if (!g_transforms.empty()) lastPlaced = g_transforms.back();
                    SetDecor(stem);
                    if (!g_transforms.empty()) lastPlaced = g_transforms.back();
                };
                const char* stems[] = { "ui_kultiran", "ui_zandalari", "ui_mechagnome", "ui_worgen", "ui_human", "ui_kultiran", "ui_worgen", "ui_zandalari" };
                SetDecor(nullptr);
                lastPlaced = {};
                for (const char* stem : stems)
                {
                    char name[64]; snprintf(name, sizeof name, "Select_%s", stem);
                    const Scene* sc = sceneOf(name);
                    choose(stem);
                    shown(stem, sc);   // first drawing after the choice
                    shown(stem, sc);   // and the next
                }
                // back from the creation screen: the list is made again, the same character chosen, the same
                // decor named (no change), then drawn
                choose("ui_zandalari");
                shown("ui_zandalari back from creation", sceneOf("Select_ui_zandalari"));
                // first display with the model not loaded yet: placed at the first drawing that has it
                *reinterpret_cast<uint8_t**>(object + 0x38) = nullptr;
                SetDecor(nullptr);
                choose("ui_mechagnome");
                g_transforms.clear(); draw();
                Check(g_transforms.empty(), "list order: no model yet, nothing placed");
                *reinterpret_cast<uint8_t**>(object + 0x38) = listModel;
                shown("ui_mechagnome once its model is there", sceneOf("Select_ui_mechagnome"));
                // the mouse turns it: the game's facing plus the decor's turn, at its size
                *reinterpret_cast<float*>(0x00B6B204) = 0.7f;
                choose("ui_worgen"); shown("ui_worgen", wor);
                g_transforms.clear(); SelectFacing(0.7f);
                Check(!g_transforms.empty() && std::fabs(g_transforms.back().facing - (0.7f + wor->turn)) < 1e-5f && g_transforms.back().scale == wor->size,
                      "list order: the mouse's turn keeps the worgen's turn and size");
                *reinterpret_cast<float*>(0x00B6B204) = 0.3f;
            }
            else Check(!anyPlaced && kulS && sceneOf("Select_ui_vulpera"), "list decors in the table");
            SetDecor(nullptr);
            *reinterpret_cast<uint32_t*>(0x00B6B200) = 0;
        }
        // the setting file's turn of a scene (degrees, -45 to 45)
        {
            Settings st;
            ParseSetting("tour.DecorAlliance = 17.5", st);
            ParseSetting("tour.DecorHorde = 60", st);
            int a = -1, h = -1;
            for (int i = 0; i < int(sizeof kScenes / sizeof kScenes[0]); ++i)
            {
                if (!strcmp(kScenes[i].name, "DecorAlliance")) a = i;
                if (!strcmp(kScenes[i].name, "DecorHorde")) h = i;
            }
            Check(std::fabs(st.TurnOf(a, 0) - 0.30543f) < 1e-4f && st.TurnOf(h, 0.0f) == 0.0f, "tour.<scene>: degrees, bounded");
        }
        // list decors that share one camera: each gets its own framing when the interface names it
        {
            int pairs = 0;
            for (const Scene& a : kScenes)
                for (const Scene& b : kScenes)
                    if (&a < &b && a.select && b.select && ScaleOf3(a.camera, b.camera))
                    {
                        onSelect = true;
                        const float cam[3] = { a.camera[0], a.camera[1], a.camera[2] };
                        const float tgt[3] = { a.target[0], a.target[1], a.target[2] };
                        SetDecor(a.name + 7);
                        matrixCase((std::string(a.name) + " named").c_str(), camera, cam, tgt, a.tilt, true);
                        SetDecor(b.name + 7);
                        matrixCase((std::string(b.name) + " named").c_str(), camera, cam, tgt, b.tilt, true);
                        ++pairs;
                    }
            printf("list decors sharing a camera: %d pairs\n", pairs);
            Check(pairs == (listed ? 6 : 0), "six pairs of list decors share a camera (none without list decors)");
            SetDecor(nullptr);
            onSelect = false;
            SetScreen(1);
        }
        // the zoom: 0 changes nothing (all the cases above ran at 0); at 100 the eye nears the
        // character's eyes but never closer than kNearest, and the view points at them
        // the form shown (ForeverUI_SetCreationForm): a worgen's human form takes the human's row, a
        // Visage 330 or 331 by camp; any other race or form keeps its own; 0 gives the character back
        {
            Check(ShownRace(22) == 22 && ShownRace(50) == 50, "form: none set, own race");
            SetForm(1); Check(ShownRace(22) == 1 && ShownRace(50) == 50 && ShownRace(1) == 1, "form: worgen's human form");
            SetForm(33); Check(ShownRace(50) == 330 && ShownRace(51) == 331 && ShownRace(22) == 22, "form: Visage by camp");
            Check(ScaleOf(330, 0) > 0 && ScaleOf(331, 1) > 0 && ScaleOf(1, 0) > 0, "form: the table has the Visage and the human");
            SetForm(7); Check(ShownRace(50) == 50 && ShownRace(22) == 22, "form: another race, own race");
            SetForm(0); Check(ShownRace(51) == 51, "form: back to the character");
        }
        {
            Check(Zoom() == 0, "zoom 0 at start");
            SetZoom(150); Check(Zoom() == 100, "zoom bounded to 100");
            SetZoom(-5); Check(Zoom() == 0, "zoom bounded to 0");
            int zoomed = 0;
            float nearest = 1e9f, farthest = 0;
            int creationScenes = 0;
            for (const Scene& s : kScenes) creationScenes += !s.select;
            for (const Scene& s : kScenes)
                if (!s.select)
                for (float k : { 1.0f, 0.4104f })
                    for (const Race& r : kRaces)
                        for (uint32_t sex : { 0u, 1u })
                        {
                            const float cam[3] = { k * s.camera[0], k * s.camera[1], k * s.camera[2] };
                            Settings st;
                            float eye[3], look[3];
                            Check(!ZoomView(cam, st, r.id, sex, 0, eye, look), "zoom 0: no change");
                            float prev = 1e9f;
                            for (float z : { 25.0f, 50.0f, 100.0f })
                            {
                                if (!ZoomView(cam, st, r.id, sex, z, eye, look)) { Check(false, "zoom on a known scene"); continue; }
                                const float size = r.scale[sex];
                                const float H[3] = { k * s.attach[0], k * s.attach[1], k * (s.attach[2] + r.aim[sex] * size) };
                                float d = 0, dot = 0, n1 = 0, n2 = 0;
                                for (int j = 0; j < 3; ++j)
                                {
                                    d += (eye[j] - H[j]) * (eye[j] - H[j]);
                                    const float a = look[j] - cam[j], c = H[j] - eye[j];
                                    dot += a * c; n1 += a * a; n2 += c * c;
                                }
                                d = std::sqrt(d);
                                Check(d < prev + 1e-5f, "the eye nears as the zoom grows");
                                prev = d;
                                Check(d >= k * kNearest - 1e-4f, "never nearer than kNearest");
                                if (z == 100)
                                {
                                    Check(dot / std::sqrt(n1 * n2) > 0.9999f, "full zoom points at the eyes");
                                    nearest = std::min(nearest, d / k); farthest = std::max(farthest, d / k);
                                    ++zoomed;
                                }
                            }
                        }
            Check(zoomed == creationScenes * 2 * int(std::size(kRaces)) * 2, "zoom computed for every creation scene, scale, race and sex");
            printf("zoom 100: eye at %.2f to %.2f M2 units from the eyes\n", nearest, farthest);
            const float cam[3] = { kScenes[0].camera[0], kScenes[0].camera[1], kScenes[0].camera[2] + 1.0f };
            float eye[3], look[3];
            Check(!ZoomView(cam, Settings(), 1, 0, 100, eye, look) && !ZoomView(kScenes[0].camera, Settings(), 99, 0, 100, eye, look)
                  && !ZoomView(kScenes[0].camera, Settings(), 1, 2, 100, eye, look), "zoom: unknown place, race or sex: no change");
            // through the hooks: the creation's race read, position and direction both moved, given back
            *reinterpret_cast<uint8_t**>(0x00B6B184) = frame;
            *reinterpret_cast<uint32_t*>(creation + 0x18) = 1;
            *reinterpret_cast<uint32_t*>(creation + 0x1C) = 0;
            const Scene& s = kScenes[0];
            const float c0[3] = { s.camera[0], s.camera[1], s.camera[2] }, t0[3] = { s.target[0], s.target[1], s.target[2] };
            SetZoom(100);
            ZoomView(c0, CurrentSettings(), 1, 0, 100, eye, look);
            memcpy(props[7].value, c0, 12);
            float out[3];
            CameraProperty(camera, 7, out);
            Check(std::fabs(out[0] - eye[0]) < 1e-4f && std::fabs(out[2] - eye[2]) < 1e-4f, "zoom: the position property is the zoomed eye");
            memcpy(camera + 0x3C, c0, 12); memcpy(camera + 0x64, t0, 12);
            CameraMatrix(camera, nullptr, 0);
            Check(std::fabs(FakeMatrix::SeenZ() - look[2]) < 1e-4f && memcmp(camera + 0x64, t0, 12) == 0, "zoom: direction for the call only");
            SetZoom(0);
        }
        {
            Settings st;
            ParseSetting("pieds.Human = 0.30", st);
            ParseSetting("taille.1.1 = 1.1", st);
            ParseSetting("taille.1.0 = 0.9", st);
            ParseSetting("taille.2.5 = 1.2", st);     // sex out of bounds
            ParseSetting("taille.3.0 = 3", st);       // size out of bounds
            ParseSetting("pieds.Nulle = 0.3", st);    // unknown scene
            ParseSetting("pieds.Orc = 0.9", st);      // out of bounds
            int human = -1, orc = -1;
            for (int i = 0; i < int(sizeof kScenes / sizeof kScenes[0]); ++i)
            {
                if (!strcmp(kScenes[i].name, "Human")) human = i;
                if (!strcmp(kScenes[i].name, "Orc")) orc = i;
            }
            Check(st.FeetOf(human, 0.23f) == 0.30f && st.FeetOf(orc, 0.23f) == 0.23f, "feet per scene, bounded");
            Check(st.SizeOf(1, 1) == 1.1f && st.SizeOf(1, 0) == 0.9f && st.SizeOf(2, 5) == 1.0f && st.SizeOf(3, 0) == 1.0f,
                  "size per race and sex, bounded");
        }

        // the setting file: bounds, unknown lines, missing values
        struct SettingCase { const char* line; float size, feet; };
        for (const SettingCase& c : { SettingCase{ "taille = 1.2", 1.2f, 0 }, { "pieds=0.30", 1.0f, 0.30f },
                                      { "taille = 2", 1.0f, 0 }, { "taille = 0.5", 1.0f, 0 }, { "pieds = 0.9", 1.0f, 0 },
                                      { "pieds = 0.1", 1.0f, 0 }, { "# taille = 1.3", 1.0f, 0 }, { "taille =", 1.0f, 0 },
                                      { "autre = 3", 1.0f, 0 }, { "", 1.0f, 0 } })
        {
            Settings st;
            ParseSetting(c.line, st);
            snprintf(what, sizeof what, "setting '%s' -> %g %g", c.line, st.size, st.feet);
            Check(st.size == c.size && st.feet == c.feet, what);
        }
        // the file beside the program, read at the rebuild: the scale follows it; without it, normal
        {
            char path[MAX_PATH]; GetModuleFileNameA(nullptr, path, MAX_PATH);
            strcpy(strrchr(path, '\\') + 1, "cadrage.txt");
            FILE* f = fopen(path, "w"); fputs("taille = 1.1\npieds = 0.35\n", f); fclose(f);
            *reinterpret_cast<uint8_t**>(creation + 0x38) = model;
            *reinterpret_cast<uint32_t*>(creation + 0x18) = 1;
            *reinterpret_cast<uint32_t*>(creation + 0x1C) = 0;
            g_transforms.clear(); SetFacing(0.25f);
            Check(g_transforms.size() == 2 && std::fabs(g_transforms[1].scale - kRaces[0].scale[0] * 1.1f) < 1e-6f
                  && CurrentSettings().feet == 0.35f, "setting file read at the rebuild");
            remove(path);
            g_transforms.clear(); SetFacing(0.25f);
            Check(g_transforms.size() == 2 && g_transforms[1].scale == kRaces[0].scale[0] && CurrentSettings().feet == 0,
                  "no setting file: normal values");
        }
        printf("%d checks passed, %d failed\n", g_pass, g_fail);
        return g_fail ? 1 : 0;
    }
}

namespace fake
{
    // a fake extension publishing "forever.settings.fog" v1: three settings, one refused value,
    // a status, a dependency, a derived quality, a list
    float g_v[4] = { 1, 1, 0, 2 };
    uint32_t g_rev = 7;
    int g_saves = 0;
    const char* const kChoices[3] = { "Basse", "Moyenne", "Haute" };
    const ForeverSetting kSet[4] = {
        { sizeof(ForeverSetting), "bloom", "Bloom (Forever)", "Lueur des sources", FOREVER_TYPE_BOOL, 0, 1, 1, 1, nullptr, 0, FOREVER_NOW, FOREVER_RENDER, "Brume et lumière", FOREVER_MAIN, nullptr, 0 },
        { sizeof(ForeverSetting), "bloom_force", "Force du bloom", nullptr, FOREVER_TYPE_FLOAT, 0, 3, 0.05f, 1, nullptr, 0, FOREVER_NOW, FOREVER_RENDER, "Brume et lumière", FOREVER_MAIN, "bloom", 0 },
        { sizeof(ForeverSetting), "ombres_terrain", "Ombres du terrain", nullptr, FOREVER_TYPE_BOOL, 0, 1, 1, 0, nullptr, 0, FOREVER_NOW, FOREVER_RENDER, "Ombres", FOREVER_MAIN, nullptr, 0 },
        { sizeof(ForeverSetting), "qualite", "Qualité générale", nullptr, FOREVER_TYPE_LIST, 0, 2, 1, 2, kChoices, 3, FOREVER_NOW, FOREVER_PERFORMANCE, "Qualité", FOREVER_MAIN, nullptr, FOREVER_FLAG_DERIVED },
    };
    int Index(const char* k) { for (int i = 0; i < 4; ++i) if (!strcmp(kSet[i].key, k)) return i; return -1; }
    int32_t __cdecl Count() { return 4; }
    const ForeverSetting* __cdecl Describe(int32_t i) { return i >= 0 && i < 4 ? &kSet[i] : nullptr; }
    float __cdecl Get(const char* k) { const int i = Index(k); return i < 0 ? 0 : g_v[i]; }
    int32_t __cdecl Set(const char* k, float v)
    {
        const int i = Index(k);
        if (i < 0 || v < kSet[i].min || v > kSet[i].max) return 0;   // refused: out of bounds
        g_v[i] = v; return 1;
    }
    void __cdecl Save() { ++g_saves; }
    const char* __cdecl Status(const char* k) { return !strcmp(k, "ombres_terrain") ? "Demande la qualité des ombres 5" : nullptr; }
    uint32_t __cdecl Revision() { return g_rev; }
    int32_t __cdecl Override(const char*, float) { return 0; }
    void __cdecl ClearOverrides() {}
    ForeverSettingsApi g_api = { sizeof(ForeverSettingsApi), "Brouillard et rayons (Forever)", Count, Describe, Get, Set, Save, Status, Revision, Override, ClearOverrides };
    ForeverSettingsApi g_old = { offsetof(ForeverSettingsApi, Save), "trop ancienne", Count, Describe, Get, Set, nullptr, nullptr, nullptr, nullptr, nullptr };
    int g_mode = 0;   // 0 published v1, 1 absent, 2 published with a short table
    void* __cdecl GetInterface(const char* name, uint32_t version)
    {
        if (g_mode == 1 || version != FOREVER_SETTINGS_VERSION) return nullptr;
        if (!strcmp(name, "forever.settings.fog")) return g_mode == 2 ? static_cast<void*>(&g_old) : static_cast<void*>(&g_api);
        return nullptr;
    }
}

int Settings()
{
    int failed = 0, passed = 0;
    auto run = [](foreverui::settings::GetInterfaceFn, int (__cdecl* fn)(void*), std::vector<Value> args) {
        State L; L.args = args; const int n = fn(&L); return std::to_string(n) + ":" + L.out;
    };
    auto check = [&](const std::string& got, const std::string& want, const char* what) {
        const bool ok = got == want;
        printf("%s %s -> %s\n", ok ? "ok  " : "FAIL", what, got.c_str());
        if (!ok) { printf("     want %s\n", want.c_str()); ++failed; } else ++passed;
    };
    using namespace foreverui::settings;
    Fakes();
    Init(nullptr);
    check(run(nullptr, &LuaInfo, { S("fog") }), "1:nil ", "no GetInterface: nil");
    Init(&fake::GetInterface);
    check(run(nullptr, &LuaInfo, { S("fog") }), "3:'Brouillard et rayons (Forever)' 4 7 ", "info: title, count, revision");
    check(run(nullptr, &LuaInfo, { S("eau") }), "1:nil ", "absent extension: nil");
    check(run(nullptr, &LuaInfo, { S("fog.x") }), "1:nil ", "bad id: nil");
    check(run(nullptr, &LuaInfo, { N(1) }), "1:nil ", "number id: nil");
    check(run(nullptr, &LuaInfo, {}), "1:nil ", "no id: nil");
    fake::g_mode = 1;
    check(run(nullptr, &LuaInfo, { S("fog") }), "1:nil ", "unpublished: nil");
    fake::g_mode = 2;
    check(run(nullptr, &LuaInfo, { S("fog") }), "1:nil ", "short table (older layout): nil");
    fake::g_mode = 0;
    check(run(nullptr, &LuaSetting, { S("fog"), N(2) }),
          "17:'bloom_force' 'Force du bloom' nil 1 0 3 0.05000000074505806 1 1 0 0 'Brume et lumière' 0 'bloom' nil nil 0 ",
          "setting 2: fields, dependency on bloom");
    check(run(nullptr, &LuaSetting, { S("fog"), N(3) }),
          "17:'ombres_terrain' 'Ombres du terrain' nil 0 0 1 1 0 0 0 0 'Ombres' 0 nil nil 'Demande la qualité des ombres 5' 0 ",
          "setting 3: status");
    check(run(nullptr, &LuaSetting, { S("fog"), N(4) }),
          "17:'qualite' 'Qualité générale' nil 3 0 2 1 2 2 0 1 'Qualité' 0 nil 1 nil 3 ",
          "setting 4: list, derived");
    check(run(nullptr, &LuaSetting, { S("fog"), N(0) }), "1:nil ", "setting 0: nil");
    check(run(nullptr, &LuaSetting, { S("fog"), N(5) }), "1:nil ", "setting 5: nil");
    check(run(nullptr, &LuaSetting, { S("fog"), N(1.5) }), "1:nil ", "setting 1.5: nil");
    check(run(nullptr, &LuaChoice, { S("fog"), N(4), N(3) }), "1:'Haute' ", "choice 3 of the list");
    check(run(nullptr, &LuaChoice, { S("fog"), N(4), N(4) }), "1:nil ", "choice 4: nil");
    check(run(nullptr, &LuaChoice, { S("fog"), N(1), N(1) }), "1:nil ", "choice of a checkbox: nil");
    check(run(nullptr, &LuaSet, { S("fog"), S("bloom_force"), N(2.35) }), "2:1 2.3499999046325684 ", "set accepted, value kept unrounded");
    check(run(nullptr, &LuaSet, { S("fog"), S("bloom_force"), N(4) }), "2:nil 2.3499999046325684 ", "set refused: nil, value kept");
    check(run(nullptr, &LuaSet, { S("fog"), S("inconnue"), N(1) }), "1:nil ", "unknown key: nil, Set not called");
    check(run(nullptr, &LuaSet, { S("fog"), S("bloom") }), "1:nil ", "no value: nil");
    fake::g_rev = 8;
    check(run(nullptr, &LuaInfo, { S("fog") }), "3:'Brouillard et rayons (Forever)' 4 8 ", "revision follows F9");
    { const std::string r = run(nullptr, &LuaSave, { S("fog") }); check(r + std::to_string(fake::g_saves), "1:1 1", "save calls Save once"); }
    fake::g_mode = 2;
    { const std::string r = run(nullptr, &LuaSave, { S("fog") }); check(r + std::to_string(fake::g_saves), "1:nil 1", "save on a short table: nil, Save not called"); }
    printf("%d checks passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}

int main(int argc, char** argv)
{
    if (argc < 3) { printf("bench.exe extension|patch <Wow.exe>\n"); return 2; }
    if (argc < 4 || strcmp(argv[3], "--child") != 0) { fflush(stdout); return Relaunch(); }
    if (argc < 3) { printf("bench.exe extension|patch <Wow.exe>\n"); return 2; }
    const bool patch = strcmp(argv[1], "patch") == 0;
    if (!Map(argv[2])) { printf("cannot read %s\n", argv[2]); return 2; }
    if (strcmp(argv[1], "settings") == 0)
    {
        setvbuf(stdout, nullptr, _IONBF, 0);
        return Settings();
    }
    if (strcmp(argv[1], "framing") == 0)
    {
        setvbuf(stdout, nullptr, _IONBF, 0);
        return Framing();
    }
    const char* which = "";
    const bool original = foreverui::OriginalsUnchanged(&which);
    fprintf(stderr, "originals unchanged: %s %s\n", original ? "yes" : "no", original ? "" : which);
    setvbuf(stdout, nullptr, _IONBF, 0);
    SetUnhandledExceptionFilter([](EXCEPTION_POINTERS* e) -> LONG {
        printf("CRASH code 0x%08X at %p, address %p, esp %08X\n", unsigned(e->ExceptionRecord->ExceptionCode),
               e->ExceptionRecord->ExceptionAddress, reinterpret_cast<void*>(e->ExceptionRecord->ExceptionInformation[1]),
               unsigned(e->ContextRecord->Esp));
        ExitProcess(4);
    });
    if (patch == original) { fprintf(stderr, "this Wow.exe does not match the mode\n"); return 3; }
    Fakes();
    Table();

    const Fn cycle = patch ? reinterpret_cast<Fn>(foreverui::kCycleCharCustomization) : &foreverui::CycleCharCustomization;
    const Fn barber = patch ? reinterpret_cast<Fn>(foreverui::kGetBarberShopStyleInfo) : &foreverui::GetBarberShopStyleInfo;
    char label[128];

    // creation
    *reinterpret_cast<uint8_t**>(0x00B6B1A0) = g_creation;
    for (int race : { 2, 10, 22, 5 })
        for (int sex : { 0, 1 })
            for (double setting : { 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 3.7 })
                for (double offset : { 0.0, 1.0, -1.0 })
                {
                    SetCreation(race, sex);
                    snprintf(label, sizeof label, "create r%d s%d set%g off%g", race, sex, setting, offset);
                    Call(label, cycle, { N(setting), N(offset) });
                    for (double n : { 0.0, 1.0, 3.0, 4.0, 2.5, 1.5 })
                    {
                        SetCreation(race, sex);
                        snprintf(label, sizeof label, "create r%d s%d set%g off%g n%g", race, sex, setting, offset, n);
                        Call(label, cycle, { N(setting), N(offset), N(n) });
                    }
                    SetCreation(race, sex);
                    snprintf(label, sizeof label, "create r%d s%d set%g off%g n'x'", race, sex, setting, offset);
                    Call(label, cycle, { N(setting), N(offset), S("x") });
                }
    Call("create no args", cycle, {});
    Call("create one arg", cycle, { N(1) });
    *reinterpret_cast<uint8_t**>(0x00B6B1A0) = nullptr;
    Call("create no appearance", cycle, { N(1), N(0) });
    Call("create no appearance n1", cycle, { N(1), N(0), N(1) });
    *reinterpret_cast<uint8_t**>(0x00B6B1A0) = g_creation;
    for (int i = 0; i < 2; ++i)   // the creation object is found through it
    {
        SetCreation(2, i);
        snprintf(label, sizeof label, "create via pointer s%d", i);
        Call(label, cycle, { N(3), N(1), N(2) });
    }

    // barber
    for (int open : { 0, 1 })
        for (int skin : { 0, 1 })
            for (int noAppearance : { 0, 1 })
                for (int race : { 2, 10, 22 })
                    for (int sex : { 0, 1 })
                        for (double setting : { 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 2.9 })
                        {
                            *reinterpret_cast<uint8_t*>(0x00BD19B8) = uint8_t(open);
                            *reinterpret_cast<uint32_t*>(0x00BD19B4) = uint32_t(skin);
                            g_noAppearance = noAppearance != 0;
                            SetBarber(race, sex);
                            snprintf(label, sizeof label, "barber o%d k%d a%d r%d s%d set%g", open, skin, !noAppearance, race, sex, setting);
                            Call(label, barber, { N(setting) });
                            for (double n : { 0.0, 1.0, 3.0, 9.0, 2.5, 0.5 })
                            {
                                snprintf(label, sizeof label, "barber o%d k%d a%d r%d s%d set%g n%g", open, skin, !noAppearance, race, sex, setting, n);
                                Call(label, barber, { N(setting), N(n) });
                            }
                            snprintf(label, sizeof label, "barber o%d k%d a%d r%d s%d set%g n'x'", open, skin, !noAppearance, race, sex, setting);
                            Call(label, barber, { N(setting), S("x") });
                        }
    *reinterpret_cast<uint8_t*>(0x00BD19B8) = 1;
    Call("barber no args", barber, {});
    Call("barber string", barber, { S("x") });
    return 0;
}
