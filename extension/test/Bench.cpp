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
//
// The image is mapped at its own address (0x400000; this program lives at 0x20000000), the
// Lua calls and the routines around the two functions are sent to fakes (a jump written at
// their entry), the game data they read is filled in, and every case prints what the call
// handed back. The two outputs must be the same.

#include "../src/Functions.hpp"

#include <windows.h>

#include <algorithm>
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
}

int main(int argc, char** argv)
{
    if (argc < 3) { printf("bench.exe extension|patch <Wow.exe>\n"); return 2; }
    if (argc < 4 || strcmp(argv[3], "--child") != 0) { fflush(stdout); return Relaunch(); }
    if (argc < 3) { printf("bench.exe extension|patch <Wow.exe>\n"); return 2; }
    const bool patch = strcmp(argv[1], "patch") == 0;
    if (!Map(argv[2])) { printf("cannot read %s\n", argv[2]); return 2; }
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
