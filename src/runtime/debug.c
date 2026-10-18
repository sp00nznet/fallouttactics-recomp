/*
 * Finding things in the running game (docs/debug.md).
 *
 *   --find 8,5,7,3,5,8,4@60    at 60 s, every place in memory holding those
 *                              int32s in a row, with the 64 dwords around it
 *   --dump 0x12345678+4096@60  at 60 s, that many bytes from there, as dwords
 *   --dump find-256+4096@61    the same from 256 bytes before the first --find hit
 *   --actors @60               at 60 s, every Actor: HP, max HP, SPECIAL, team words
 *   --damage-log               each hit through the damage function, and what
 *                              the debug mode made of it
 *   --hw-watch 0x12345678@60     from 60 s, a hardware write watch on that dword
 *                                 (find-0x363: that far before the first --find hit):
 *                              each write logs the lifted function doing it
 *
 * This is how the debug mode's hooks were found: a squad member's stats are
 * found by --find, and --hw-watch on his hit points during a fight names the
 * function that applies damage. Both run on a host thread and touch nothing
 * until their time comes.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "native32.h"
#include "debug.h"

static int g_find[16], g_nfind, g_find16;
static double g_find_t;
static uint32_t g_dump, g_dump_n, g_dump_rel;   /* g_dump_rel: before the first --find hit */
static double g_dump_t;
static uint32_t g_watch, g_watch_rel;                 /* g_watch_rel: before the first --find hit */
static double g_watch_t;
static double g_actors_t = -1;                        /* --actors: when, or -1 */
static HANDLE g_game_thread;
static volatile LONG g_watch_hits;

/* The debug mode: called by the lift's DEBUG_PATCHES (run_lift.py), set by
 * --god, --one-hit, --ap, --ammo or the presenter's F10 menu. */
int ft_god, ft_one_hit, ft_inf_ap, ft_inf_ammo;
static int g_damage_log;                              /* --damage-log */
static int readable(uint32_t a, uint32_t n);

/* The damage function, about to subtract dmg from the actor's HP: what to
 * subtract instead. The squad is player 1 (Actor+0x163). */
uint32_t ft_damage(uint32_t actor, uint32_t dmg) {
    int32_t hp = *(int32_t*)(uintptr_t)(actor + 0x281), d = (int32_t)dmg;
    int squad = *(uint32_t*)(uintptr_t)(actor + 0x163) == 1u;
    if (squad && ft_god) d = 0;
    else if (!squad && ft_one_hit && d < hp) d = hp;
    if (g_damage_log)
        fprintf(stderr, "[damage] actor %08X player %d hp %d: %d%s\n", actor,
                *(int32_t*)(uintptr_t)(actor + 0x163), hp, (int32_t)dmg,
                d == (int32_t)dmg ? "" : d ? " (one hit kills: all of it)" : " (squad takes no damage: none)");
    return (uint32_t)d;
}

/* After any change to an actor's action points (float, +0x289): the squad's
 * filled back up to their most (int, +0xCAE). */
void ft_ap(uint32_t actor) {
    if (ft_inf_ap && *(uint32_t*)(uintptr_t)(actor + 0x163) == 1u)
        *(float*)(uintptr_t)(actor + 0x289) = (float)*(int32_t*)(uintptr_t)(actor + 0xCAE);
}

/* The developers' infinite-ammunition switch (byte 0x008BDD98), as the
 * weapon code reads it: at the start of a shot (shot = 1) or of a has-ammo
 * test. --damage-log prints each shot with the rounds loaded: the loaded
 * Ammo item is a handle at Weapon+0x830 (serial) / +0x832 (index), its
 * count at +0x1AD. */
int ft_ammo_switch(uint32_t weapon, int shot) {
    if (shot && g_damage_log) {
        uint32_t world = *(uint32_t*)(uintptr_t)0x008BC564u, table, e;
        uint16_t serial = *(uint16_t*)(uintptr_t)(weapon + 0x830), idx = *(uint16_t*)(uintptr_t)(weapon + 0x832);
        int rounds = -1;
        if (idx && readable(world + 0x743, 4)) {
            table = *(uint32_t*)(uintptr_t)(world + 0x743);
            e = table + 8u * idx;
            if (readable(e, 8) && *(uint16_t*)(uintptr_t)(e + 6) == serial && readable(*(uint32_t*)(uintptr_t)e + 0x1AD, 4))
                rounds = *(int32_t*)(uintptr_t)(*(uint32_t*)(uintptr_t)e + 0x1AD);
        }
        fprintf(stderr, "[ammo] weapon %08X fires, %d rounds loaded%s\n", weapon, rounds,
                ft_inf_ammo ? " (guns never run out: none used)" : "");
    }
    return ft_inf_ammo != 0;
}

int debug_arg(int argc, char** argv, int i) {
    if (!strcmp(argv[i], "--god")) { ft_god = 1; return 1; }
    if (!strcmp(argv[i], "--one-hit")) { ft_one_hit = 1; return 1; }
    if (!strcmp(argv[i], "--ap")) { ft_inf_ap = 1; return 1; }
    if (!strcmp(argv[i], "--ammo")) { ft_inf_ammo = 1; return 1; }
    if (!strcmp(argv[i], "--damage-log")) { g_damage_log = 1; return 1; }
    if (i + 1 >= argc) return 0;
    if (!strcmp(argv[i], "--find")) {
        char* p = argv[i + 1];
        g_nfind = 0;
        if (!strncmp(p, "w:", 2)) g_find16 = 1, p += 2;     /* 16-bit values at any even address */
        while (*p && *p != '@' && g_nfind < 16) {
            g_find[g_nfind++] = (int)strtol(p, &p, 0);
            if (*p == ',') p++;
        }
        g_find_t = *p == '@' ? atof(p + 1) : 0;
        return 2;
    }
    if (!strcmp(argv[i], "--actors")) {
        g_actors_t = argv[i + 1][0] == '@' ? atof(argv[i + 1] + 1) : atof(argv[i + 1]);
        return 2;
    }
    if (!strcmp(argv[i], "--dump")) {
        char* p;
        if (!strncmp(argv[i + 1], "find-", 5)) g_dump_rel = strtoul(argv[i + 1] + 5, &p, 0), g_dump = 1;
        else g_dump = strtoul(argv[i + 1], &p, 0);
        g_dump_n = *p == '+' ? strtoul(p + 1, &p, 0) : 256;
        g_dump_t = *p == '@' ? atof(p + 1) : 0;
        return 2;
    }
    if (!strcmp(argv[i], "--hw-watch")) {
        char* p;
        if (!strncmp(argv[i + 1], "find-", 5)) g_watch_rel = strtoul(argv[i + 1] + 5, &p, 0), g_watch = 1;
        else g_watch = strtoul(argv[i + 1], &p, 0);
        g_watch_t = *p == '@' ? atof(p + 1) : 0;
        return 2;
    }
    return 0;
}

static void find_now(void) {
    MEMORY_BASIC_INFORMATION mi;
    int hits = 0;
    for (uint8_t* a = (uint8_t*)0x10000; VirtualQuery(a, &mi, sizeof mi) && hits < 32; a = (uint8_t*)mi.BaseAddress + mi.RegionSize) {
        if (mi.State != MEM_COMMIT || (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
            !(mi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE | PAGE_WRITECOPY)))
            continue;
        if (g_find16) {                                     /* --find w:...: words, context as words */
            uint16_t* w = (uint16_t*)mi.BaseAddress;
            size_t nw = mi.RegionSize / 2;
            for (size_t k = 0; k + (size_t)g_nfind <= nw && hits < 32; k++) {
                int j = 0;
                while (j < g_nfind && w[k + j] == (uint16_t)g_find[j]) j++;
                if (j < g_nfind) continue;
                fprintf(stderr, "[find] 0x%08X:", (uint32_t)(uintptr_t)(w + k));
                for (int r = -12; r < 24; r++)
                    if ((size_t)(k + r) < nw) fprintf(stderr, "%s%04X", r ? " " : " [", w[k + r]), r == 0 ? fprintf(stderr, "]") : 0;
                fprintf(stderr, "\n");
                hits++;
            }
            continue;
        }
        int32_t* p = (int32_t*)mi.BaseAddress;
        size_t n = mi.RegionSize / 4;
        for (size_t k = 0; k + (size_t)g_nfind <= n && hits < 32; k++) {
            int j = 0;
            while (j < g_nfind && p[k + j] == g_find[j]) j++;
            if (j < g_nfind) continue;
            uint32_t at = (uint32_t)(uintptr_t)(p + k);
            fprintf(stderr, "[find] 0x%08X\n", at);
            if (g_dump_rel && !hits) g_dump = at - g_dump_rel;
            if (g_watch_rel && !hits) g_watch = at - g_watch_rel;
            for (int r = -16; r < 48; r += 8) {
                if ((size_t)(k + r) >= n) continue;      /* (also below the region: wraps) */
                fprintf(stderr, "  %+4d:", r * 4);
                for (int c = 0; c < 8 && k + r + c < n; c++) fprintf(stderr, " %08X", (uint32_t)p[k + r + c]);
                fprintf(stderr, "\n");
            }
            hits++;
        }
    }
    fprintf(stderr, "[find] %d match%s\n", hits, hits == 1 ? "" : "es");
}

/* n bytes at a can be read without a fault. No __try: the host's vectored
 * crash handler sees a fault before any frame handler and ends the run. */
static int readable(uint32_t a, uint32_t n) {
    MEMORY_BASIC_INFORMATION mi;
    if (a < 0x10000 || !VirtualQuery((void*)(uintptr_t)a, &mi, sizeof mi) || mi.State != MEM_COMMIT ||
        (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
        !(mi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE)))
        return 0;
    return a + n <= (uint32_t)(uintptr_t)mi.BaseAddress + (uint32_t)mi.RegionSize;
}

/* --actors@S: every Actor (its vtable, 0x0080C1D0, at the start), with the
 * fields the damage code reads: HP +0x281, max HP +0xCA6, AP +0x289 (float)
 * and their most +0xCAE, SPECIAL +0x5E4,
 * and the two words its player test compares, +0x1033 and +0x1035. */


static void actors_now(void) {
    MEMORY_BASIC_INFORMATION mi;
    int n = 0;
    /* FT_ACTORS_DUMP=FILE: each actor's address and first 0x1100 bytes, for
     * finding a field by comparing actors offline. */
    const char* path = getenv("FT_ACTORS_DUMP");
    FILE* bin = path ? fopen(path, "wb") : NULL;
    for (uint8_t* a = (uint8_t*)0x10000; VirtualQuery(a, &mi, sizeof mi); a = (uint8_t*)mi.BaseAddress + mi.RegionSize) {
        if (mi.State != MEM_COMMIT || (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mi.Protect & PAGE_READWRITE))
            continue;
        uint32_t* p = (uint32_t*)mi.BaseAddress;
        size_t words = mi.RegionSize / 4;
        for (size_t k = 0; k < words; k++) {
            if (p[k] != 0x0080C1D0u || (k + 0x1100 / 4) > words) continue;
            uint8_t* o = (uint8_t*)(p + k);
            const int32_t* s = (const int32_t*)(o + 0x5E4);
            fprintf(stderr, "[actor] %08X idx %04X player %d hp %d/%d ap %.1f/%d  1033=%04X 1035=%04X  SPECIAL %d %d %d %d %d %d %d\n",
                    (uint32_t)(uintptr_t)o, *(uint16_t*)(o + 4), *(int32_t*)(o + 0x163), *(int32_t*)(o + 0x281), *(int32_t*)(o + 0xCA6),
                    *(float*)(o + 0x289), *(int32_t*)(o + 0xCAE), *(uint16_t*)(o + 0x1033), *(uint16_t*)(o + 0x1035), s[0], s[1], s[2], s[3], s[4], s[5], s[6]);
            /* FT_ACTORS_PTRS=1: each field (any alignment) pointing at an
             * object with a vtable in .rdata: offset and that vtable. */
            if (getenv("FT_ACTORS_PTRS")) {
                for (int off = 8; off + 4 <= 0x1100; off++) {
                    uint32_t v = *(uint32_t*)(o + off), vt;
                    if (v == (uint32_t)(uintptr_t)o || !readable(v, 4)) continue;
                    vt = *(uint32_t*)(uintptr_t)v;
                    if (vt >= 0x007FC000u && vt < 0x00894000u)
                        fprintf(stderr, "[ptr] %08X +%X -> %08X vt %08X\n", (uint32_t)(uintptr_t)o, off, v, vt);
                }
            }
            if (bin) {
                uint32_t at = (uint32_t)(uintptr_t)o;
                fwrite(&at, 4, 1, bin);
                fwrite(o, 1, 0x1100, bin);
            }
            n++;
        }
    }
    if (bin) fclose(bin);
    fprintf(stderr, "[actor] %d actors\n", n);
    /* The HUD's squad panels (WSquadMember, vtable 0x0080805C): each dword
     * of the first 0x200 bytes that is an actor's address. */
    for (uint8_t* a = (uint8_t*)0x10000; VirtualQuery(a, &mi, sizeof mi); a = (uint8_t*)mi.BaseAddress + mi.RegionSize) {
        if (mi.State != MEM_COMMIT || (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mi.Protect & PAGE_READWRITE))
            continue;
        uint32_t* p = (uint32_t*)mi.BaseAddress;
        size_t words = mi.RegionSize / 4;
        for (size_t k = 0; k + 0x80 <= words; k++) {
            if (p[k] != 0x0080805Cu) continue;
            fprintf(stderr, "[squad] WSquadMember %08X:", (uint32_t)(uintptr_t)(p + k));
            /* entity handles: (serial, index) words, resolved through the
             * world's table as the damage code does (0x0054C986) */
            uint32_t world = *(uint32_t*)(uintptr_t)0x008BC564u;
            uint32_t table = readable(world + 0x743, 4) ? *(uint32_t*)(uintptr_t)(world + 0x743) : 0;
            for (int off = 0; table && off < 0x200; off++) {
                uint16_t serial = *(uint16_t*)((uint8_t*)(p + k) + off), idx = *(uint16_t*)((uint8_t*)(p + k) + off + 2);
                if (!idx || idx > 4096) continue;
                uint32_t e = table + 8u * idx, ent;
                if (!readable(e, 8)) continue;
                ent = *(uint32_t*)(uintptr_t)e;
                if (*(uint16_t*)(uintptr_t)(e + 6) == serial && readable(ent, 0x290) &&
                    *(uint32_t*)(uintptr_t)ent == 0x0080C1D0u)
                    fprintf(stderr, " +%X handle(%04X,%04X)->actor %08X (hp %d)", off, serial, idx, ent,
                            *(int32_t*)(uintptr_t)(ent + 0x281));
            }
            for (int off = 0; off < 0x200; off++) {
                uint32_t v = *(uint32_t*)((uint8_t*)(p + k) + off);
                if (readable(v, 0x290) && *(uint32_t*)(uintptr_t)v == 0x0080C1D0u)
                    fprintf(stderr, " +%X->actor %08X (hp %d)", off, v, *(int32_t*)(uintptr_t)(v + 0x281));
            }
            fprintf(stderr, "\n");
        }
    }
}

static void dump_now(void) {
    MEMORY_BASIC_INFORMATION mi;
    for (uint32_t a = g_dump & ~31u; a < g_dump + g_dump_n; a += 32) {
        if (!VirtualQuery((void*)(uintptr_t)a, &mi, sizeof mi) || mi.State != MEM_COMMIT) continue;
        fprintf(stderr, "[dump] %08X:", a);
        for (int c = 0; c < 8; c++) fprintf(stderr, " %08X", *(uint32_t*)(uintptr_t)(a + 4 * c));
        fprintf(stderr, "\n");
    }
}

/* A write to the watched dword: the lifted function running (native32 keeps
 * it per machine) and the new value. Execution carries on. */
static LONG CALLBACK watch_hit(EXCEPTION_POINTERS* ep) {
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP || !(ep->ContextRecord->Dr6 & 1))
        return EXCEPTION_CONTINUE_SEARCH;
    ep->ContextRecord->Dr6 = 0;
    if (InterlockedIncrement(&g_watch_hits) <= 64)
        fprintf(stderr, "[watch] 0x%08X = %d (0x%08X) in lifted sub_%08X\n", g_watch,
                *(volatile int32_t*)(uintptr_t)g_watch, *(volatile uint32_t*)(uintptr_t)g_watch, g_cur_func);
    return EXCEPTION_CONTINUE_EXECUTION;
}

static void watch_now(void) {
    CONTEXT c;
    memset(&c, 0, sizeof c);
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    fprintf(stderr, "[watch] arming 0x%08X\n", g_watch);
    DWORD sc = SuspendThread(g_game_thread);
    BOOL got = GetThreadContext(g_game_thread, &c), set = FALSE;
    if (got) {
        c.Dr0 = g_watch;
        c.Dr7 = (c.Dr7 & ~0xF0003u) | 1u | (1u << 16) | (3u << 18);   /* L0, write, 4 bytes */
        set = SetThreadContext(g_game_thread, &c);
    }
    ResumeThread(g_game_thread);
    fprintf(stderr, "[watch] writes to 0x%08X watched (game thread: suspend %ld, get %d, set %d)\n",
            g_watch, (long)sc, got, set);
}

static DWORD WINAPI debug_thread(LPVOID unused) {
    DWORD t0 = GetTickCount();
    int found = !g_nfind, watched = !g_watch, dumped = !g_dump, listed = g_actors_t < 0;
    (void)unused;
    while (!found || !watched || !dumped || !listed) {
        double s = (GetTickCount() - t0) / 1000.0;
        if (!found && s >= g_find_t) find_now(), found = 1;
        if (!watched && s >= g_watch_t) watch_now(), watched = 1;
        if (!dumped && s >= g_dump_t) dump_now(), dumped = 1;
        if (!listed && s >= g_actors_t) actors_now(), listed = 1;
        Sleep(100);
    }
    return 0;
}

void debug_start(void) {
    if (!g_nfind && !g_watch && !g_dump && g_actors_t < 0) return;
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_game_thread,
                    0, FALSE, DUPLICATE_SAME_ACCESS);
    if (g_watch) AddVectoredExceptionHandler(1, watch_hit);
    CloseHandle(CreateThread(NULL, 0, debug_thread, NULL, 0, NULL));
}
