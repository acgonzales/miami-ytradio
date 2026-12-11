/* VI-Patch Payload -- applies VI-Patch patches to Miami Simulator (PPSA38500 v01.002.001) without PS Patch System.
 *
 * Patches: 60 FPS, First person (R3 + D-pad Right), No Vignette, No depth of field, No Motion Blur, Skip intro logos, Weather fix.
 *
 * Send it BEFORE starting the game (needed for Skip intro logos). 1.6 stays running (until rest mode / power off):
 * at every Miami Simulator launch it reads vipatch.txt, checks the original 01.002.001 bytes of every line, writes each patch
 * only if all its lines match (cave code first, the jump into it last) and reads it back. A patch already in place is
 * left alone; anything else is skipped and logged. Sending it again only shows "already running".
 * Log: /data/vi-patch/payload.log
 *
 * 60 FPS here does not need 120 Hz forced: the game's own frame-rate setters are set to 60 (RVA 0x3f73e51, 0x40d2be1),
 * plus the frame-time floor fix. Research: HSgod's PS5 FPS unlocker (offsets and how the cap works).
 * Code writes go through the game's page tables and the kernel direct map (code pages are not writable otherwise).
 *
 * FOV (1.6, group on by default): while the game runs and the FOV view cave is in it (payload group "FOV", or an
 * XML FOV / Ultrawide v0.4 entry) it reads /data/vi-patch/fov.txt once a second: fov=<30..400> (third person,
 * percent of tan(FOV/2)); first person comes from the VI-PATCH > Camera > First Person FOV row (fpfov_tick, 0 = Off =
 * game setting only; fov_fp in fov.txt is not read any more). A change is written live as two u32 values
 * (RVA 0xE7C7F80 / 0xE7C7F88), 4 bytes each.
 * The FOV cave (fov\fov.asm) uses the method of Kemerd / VIctory-NVIDIA-RT (GPL-3).
 */
#include <dirent.h>
#include <signal.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/user.h>
#include <sys/mman.h>
#include <ps5/kernel.h>
#include <ps5/klog.h>
#include "colorfilter.h"   /* before patches.h: Color filter types (PR #105, SoftCastleCode) */
#ifdef PRIVATE
#include "patches_private.h"
#else
#include "patches.h"
#endif

#define VERSION   "1.9.2"
#define DIR_      "/data/vi-ytm"
#define TITLE     "PPSA38500"
#define LOCK_PORT 47991
#define FPS       60

typedef struct { char pad[45]; char msg[3075]; } notify_t;
int sceKernelSendNotificationRequest(int, notify_t *, size_t, int);
int sceKernelGetAppInfo(pid_t pid, void *info);

static FILE *g_log;
static void lg(const char *fmt, ...) {
    char b[1024]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    if (g_log) { fprintf(g_log, "%s\n", b); fflush(g_log); }
    klog_printf("[vi-patch] %s\n", b);
}
static void notify(const char *fmt, ...) {
    notify_t n; va_list ap; memset(&n, 0, sizeof n);
    strcpy(n.msg, "VI-Patch: ");
    va_start(ap, fmt); vsnprintf(n.msg + strlen(n.msg), 2000, fmt, ap); va_end(ap);
    lg("NOTE %s", n.msg);
    sceKernelSendNotificationRequest(0, &n, sizeof n, 0);
}

/* ------------------------------------------------------------ game process */
static int title_of(pid_t pid, char out[16]) {
    uint8_t info[0x100]; size_t i, k;
    memset(info, 0, sizeof info);
    if (sceKernelGetAppInfo(pid, info)) return -1;
    for (i = 0; i + 9 <= sizeof info; i++) {
        for (k = 0; k < 9; k++) {
            uint8_t c = info[i + k];
            if (k < 4 ? (c < 'A' || c > 'Z') : (c < '0' || c > '9')) break;
        }
        if (k == 9) { memcpy(out, info + i, 9); out[9] = 0; return 0; }
    }
    return -1;
}
static pid_t find_game(void) {
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t sz = 0; uint8_t *buf, *p; pid_t found = -1; char tid[16];
    if (sysctl(mib, 4, NULL, &sz, NULL, 0) || !(buf = malloc(sz))) return -1;
    if (sysctl(mib, 4, buf, &sz, NULL, 0)) { free(buf); return -1; }
    for (p = buf; p < buf + sz;) {
        struct kinfo_proc *ki = (struct kinfo_proc *)p;
        if (ki->ki_structsize <= 0) break;
        p += ki->ki_structsize;
        if (ki->ki_pid <= 0 || strncmp(ki->ki_comm, "eboot.bin", 9)) continue;
        if (!title_of(ki->ki_pid, tid) && !strcmp(tid, TITLE)) { found = ki->ki_pid; break; }
    }
    free(buf);
    return found;
}
static uint64_t eboot_base(pid_t pid) {
    uint32_t h;
    if (kernel_dynlib_handle(pid, "eboot.bin", &h)) return 0;
    intptr_t b = kernel_dynlib_mapbase_addr(pid, h);
    return b > 0 ? (uint64_t)b : 0;
}

/* ------------------------------------------------------------ physical memory access (page walk + direct map) */
static uint64_t g_dmap, g_cr3, g_proc;
static uint64_t proc_cr3(pid_t pid) {
    intptr_t proc = kernel_get_proc(pid);
    if (!proc || !KERNEL_OFFSET_VMSPACE_VM_PMAP) return 0;
    uint64_t vms = (uint64_t)kernel_getlong(proc + KERNEL_OFFSET_PROC_P_VMSPACE);
    uint64_t d[2];
    if (!vms || kernel_copyout((intptr_t)(vms + KERNEL_OFFSET_VMSPACE_VM_PMAP + 32), d, sizeof d)) return 0;
    g_dmap = d[0] - d[1];
    return d[1];
}
/* vi-ytm 1.0.5: the game's page tables are still the ones we walk. Console 2026-12-05: twice a kernel panic right after
   the game closed (once on closing it with the radio playing). On exit the kernel moves the game to the kernel's own
   vmspace and frees its page-table pages; our audio writer (every few ms) and the 50 ms loop kept walking them from
   the cached cr3 until find_game() noticed, reading freed pages as page tables and writing where they pointed. Now
   every access first reads the game's current vmspace (cached proc pointer: two kernel reads, no allproc walk) and
   stops when its cr3 is not ours any more; a write checks again right before it writes. */
static uint64_t game_cr3(pid_t pid) {   /* the game's cr3, kept with its proc for cr3_live() */
    uint64_t c = proc_cr3(pid);
    g_proc = c ? (uint64_t)kernel_get_proc(pid) : 0;
    return c;
}
static int cr3_live(void) {
    if (!g_proc || !g_cr3) return 0;
    uint64_t vms = (uint64_t)kernel_getlong((intptr_t)(g_proc + KERNEL_OFFSET_PROC_P_VMSPACE)), d[2];
    if (!vms || kernel_copyout((intptr_t)(vms + KERNEL_OFFSET_VMSPACE_VM_PMAP + 32), d, sizeof d)) return 0;
    if (d[1] != g_cr3) { g_cr3 = 0; return 0; }   /* gone for good: nothing walks it again until the next attach */
    return 1;
}
static uint64_t v2p(uint64_t va, uint64_t *lim) {
    uint64_t e = g_cr3 & 0x000ffffffffff000ull;
    for (int sh = 39; sh >= 12; sh -= 9) {
        e = (uint64_t)kernel_getlong((intptr_t)(g_dmap + e + ((va >> sh) & 0x1ff) * 8));
        if (!(e & 1)) return (uint64_t)-1;
        if ((e & 0x80) || sh == 12) {
            e &= (1ull << 52) - (1ull << sh);
            e |= va & ((1ull << sh) - 1);
            if (lim) *lim = (e | ((1ull << sh) - 1)) + 1;
            return e;
        }
        e &= 0x000ffffffffff000ull;
    }
    return (uint64_t)-1;
}
#ifdef WTRACK   /* diagnostic build only: logs every distinct write range inside the eboot image (RVA) */
static uint64_t g_base;
static void wtrack(uint64_t va, size_t len) {
    static uint32_t seen[512][2]; static int n;
    if (!g_base || va < g_base || va >= g_base + 0xE840000u) return;
    uint32_t r = (uint32_t)(va - g_base);
    for (int i = 0; i < n; i++) if (seen[i][0] == r && seen[i][1] == len) return;
    if (n < 512) { seen[n][0] = r; seen[n][1] = (uint32_t)len; n++; }
    lg("WTRACK %x %x", r, (unsigned)len);
}
#endif
static int phys_rw(uint64_t va, void *buf, size_t len, int wr) {
#ifdef WTRACK
    if (wr) wtrack(va, len);
#endif
    uint8_t *p = buf;
    if (!cr3_live()) return -1;
    while (len) {
        uint64_t lim = 0, pa = v2p(va, &lim);
        if (pa == (uint64_t)-1) return -1;
        size_t c = (size_t)(lim - pa); if (c > len) c = len;
        if (!c || lim <= pa) return -1;                       /* odd page entry: never loop forever */
        if (wr && !cr3_live()) return -1;
        int r = wr ? kernel_copyin(p, (intptr_t)(g_dmap + pa), c) : kernel_copyout((intptr_t)(g_dmap + pa), p, c);
        if (r) return -1;
        va += c; p += c; len -= c;
    }
    return 0;
}

/* ------------------------------------------------------------ config: /data/vi-patch/vipatch.txt */
#define CFG DIR_ "/vipatch.txt"
static int g_on[32];
static void load_config(int n) {
    for (int i = 0; i < n; i++) g_on[i] = GROUPS[i].def;
    FILE *f = fopen(CFG, "r");
    if (!f) {
        f = fopen(CFG, "w");
        if (f) {
            fprintf(f, "# VI-Patch Payload " VERSION ": 1 = on, 0 = off. Edit over FTP; it is read again\n"
                       "# every time Miami Simulator starts (the payload stays running until rest mode / power off).\n"
                       "# 1080p = render at 1080p instead of 1440p (use with 60 FPS for a steadier frame rate).\n"
                       "# 40 FPS needs 120 Hz output (the 120 Hz switch does it; on a 60 Hz TV it gives 20).\n"
                       "# Use 60 FPS OR 40 FPS, not both.\n"
                       "# 120 Hz = the payload switches the video output to 120 Hz itself (no PS Patch System needed; the display must support it).\n"
                       "# First person: R3 + D-pad Right. No clothing: R3 + D-pad Down. Freecam: R3 + D-pad Left.\n"
                       "# Radio: L3 + D-pad Right/Left = next/previous song on Custom.\n"
                       "# Gyro aim: VI-PATCH tab > Camera > Gyro Aim (hold L2 on foot, turn the controller); more in gyro.txt.\n"
                       "# FOV: field of view from fov.txt (third person, fov=150), changed live while you play.\n"
                       "# Radio: music in /data/vi-patch/radio or USB:/radio plays on the Custom station of the radio wheel.\n"
                       "# Color filter: Color Filter and Filter Strength rows in the VI-PATCH tab (colorfilter.txt).\n\n");
            for (int i = 0; i < n; i++) fprintf(f, "%s=%d\n", GROUPS[i].name, GROUPS[i].def);
            fclose(f);
        }
        lg("no config: wrote defaults to " CFG);
        return;
    }
    char b[256]; int seen[32] = {0}, lastnl = 1;
    while (fgets(b, sizeof b, f)) {
        size_t bl = strlen(b); lastnl = bl && b[bl - 1] == '\n';
        char *eq = strchr(b, '=');
        if (b[0] == '#' || !eq) continue;
        *eq = 0;
        char *k = b, *e = eq - 1;
        while (*k == ' ' || *k == '\t') k++;
        while (e >= k && (*e == ' ' || *e == '\t')) *e-- = 0;
        int i;
        if (!strcasecmp(k, "No Dynamic Gradient")) k = "No Dark Edges";   /* old name from 1.6 test builds */
        for (i = 0; i < n; i++) if (!strcasecmp(k, GROUPS[i].name)) { g_on[i] = atoi(eq + 1) != 0; seen[i] = 1; break; }
        if (i == n) lg("config: unknown patch '%s'", k);
    }
    fclose(f);
    /* a newer payload has patches the file does not list yet: add them with their default */
    for (int i = 0; i < n; i++) {
        if (seen[i]) continue;
        if ((f = fopen(CFG, "a"))) {
            if (!lastnl) { fputc('\n', f); lastnl = 1; }
            fprintf(f, "%s=%d\n", GROUPS[i].name, GROUPS[i].def);
            fclose(f);
        }
        lg("config: added new patch line '%s=%d'", GROUPS[i].name, GROUPS[i].def);
    }
}

/* ------------------------------------------------------------ patching */
static int hexb(const char *h, uint8_t *o, int max) {
    int n = 0; unsigned v;
    while (h[0] && h[1] && n < max && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; }
    return n;
}
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
static int group_state(uint64_t base, const struct pgroup *g) {
    int orig = 0, done = 0;
    for (int i = 0; i < g->n; i++) {
        static uint8_t cur[2048], o[2048], nw[2048];
        const struct pline *l = &g->l[i];
        hexb(l->orig, o, sizeof o); hexb(l->new_, nw, sizeof nw);
        if (phys_rw(base + l->rva, cur, l->n, 0)) return S_FAIL;
        if (!memcmp(cur, o, l->n)) orig++;
        else if (!memcmp(cur, nw, l->n)) done++;
    }
    return orig == g->n ? S_ORIG : done == g->n ? S_DONE : S_MIXED;
}
static int apply_group(uint64_t base, const struct pgroup *g) {
    for (int i = 0; i < g->n; i++) {           /* table order: caves first, then the jumps into them */
        static uint8_t nw[2048], chk[2048];
        const struct pline *l = &g->l[i];
        hexb(l->new_, nw, sizeof nw);
        if (phys_rw(base + l->rva, nw, l->n, 1) || phys_rw(base + l->rva, chk, l->n, 0) || memcmp(chk, nw, l->n)) {
            lg("  %s: write at rva %x FAILED", g->name, l->rva);
            return -1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------ FOV: /data/vi-patch/fov.txt, applied live */
#define FOVCFG   DIR_ "/fov.txt"
#define FOV_S    0xe7c7f80u     /* u32 percent, third person (0 = not set) */
#define FOV_SFP  0xe7c7f88u     /* u32 percent, first person */
#define FOV_MIN  30
#define FOV_MAX  400
static int keyis(const char *k, const char *w) {   /* case-insensitive prefix match (no strncasecmp import) */
    for (; *w; k++, w++) {
        char c = *k; if (c >= 'A' && c <= 'Z') c |= 0x20;   /* fold letters only ('_' | 0x20 broke "fov_fp") */
        if (c != *w) return 0;
    }
    return *k == '=' || *k == ' ' || *k == '	';              /* whole word: "fov" must not match "fov_fp" */
}
static int fov_clamp(int v) { return v < FOV_MIN ? FOV_MIN : v > FOV_MAX ? FOV_MAX : v; }
/* first-person percent for S+8, set by the VI-PATCH > Camera > "First Person FOV" row (fpfov_tick, FP-FOV-ROW.md).
   100 = neutral: the cave leaves the game's own first-person FOV (Settings > Camera > First Person) as it is. */
static int g_fp_pct = 100;
static int fov_read(int *tp, int *fp) {
    FILE *f = fopen(FOVCFG, "r");
    if (!f) {
        if ((f = fopen(FOVCFG, "w"))) {
            fprintf(f, "# VI-Patch third person FOV: percent of the normal view (100 = game), 30 to 400.\n"
                       "# Save the file and the view changes within about a second while you play.\n"
                       "# 100 = 80 deg wide, 120 = 90, 150 = 103, 200 = 118, 300 = 137, 400 = 147.\n"
                       "# First person FOV: the game's own slider (Settings > Camera > First Person), and on top of it\n"
                       "# Settings > VI-PATCH > Camera > First Person FOV (wider range).\n"
                       "fov=100\n");
            fclose(f);
        }
        *tp = 100; *fp = fov_clamp(g_fp_pct);
        return 0;
    }
    char b[128]; int t = -1, p = -1;
    while (fgets(b, sizeof b, f)) {
        char *k = b; while (*k == ' ' || *k == '\t') k++;
        if (*k == '#') continue;
        if (keyis(k, "fov") && strchr(k, '=')) t = atoi(strchr(k, '=') + 1);
    }
    fclose(f);
    if (t <= 0) t = 100;
    p = g_fp_pct;                    /* first person: the VI-PATCH row on top of the game's own FOV slider; 100 (row Off) = cave neutral */
    *tp = fov_clamp(t); *fp = fov_clamp(p);
    return 0;
}
static int g_cave, g_game, g_mem_t, g_mem_p;   /* g_mem = last value written to the game (0 = none) */
static pid_t g_pid; static uint64_t g_base;
static int fov_write(int t, int p) {               /* two u32 writes + read back; 0 = ok */
    uint32_t vt = (uint32_t)t, vp = (uint32_t)p, ct = 0, cp = 0;
    if (!g_cave) return -1;
    int r = phys_rw(g_base + FOV_S, &vt, 4, 1) | phys_rw(g_base + FOV_SFP, &vp, 4, 1);
    phys_rw(g_base + FOV_S, &ct, 4, 0); phys_rw(g_base + FOV_SFP, &cp, 4, 0);
    if (r || ct != vt || cp != vp) { lg("FOV: write FAILED (rc %d, read back %u/%u)", r, ct, cp); return -1; }
    g_mem_t = t; g_mem_p = p;
    return 0;
}
static int64_t now_ms(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* ------------------------------------------------------------ the game's code padding (vi-ytm 1.0.5)
   Our two pieces of code that must sit in the eboot text (the one-shot own-block loader below, the radio icon hook) go
   in the padding after the last code byte, 0x8F69300..0x8F6C000, which other mods use too: VI-Patch / Patch Manager
   code entries, and ps5-mvfg (frame generation), which places its launch hook, world-wait counters and module loader
   there at game launch and moves them when their usual place is taken. Fixed addresses lost that race (issue: with
   VI-Patch's Weather fix at 0x8f6a400, mvfg moved its launch hook to 0x8f69300..0x8f6a225, over our loader at
   0x8F69380: "loader cave not free", no radio that launch; ps5-mvfg's own loader log said so). Now each piece takes a
   place that is all zero with PAD_MARGIN zeros around it and that nobody is known to want: mvfg's usual places (its
   module loader is written only when the game world loads, after us), every padding range mvfg's loader log names
   this launch, VI-Patch's known pieces. Tried: the old address first (unchanged where it was free), then from the top
   down (mvfg's moved pieces fill from the bottom). */
#define PAD_LO     0x8F69300u
#define PAD_HI     0x8F6C000u
#define PAD_MARGIN 32u
#define MVFG_LOG   "/data/ps5-framegen-logs/ps5-fg-loader.txt"
static uint8_t g_pad[PAD_HI - PAD_LO], g_pad_res[PAD_HI - PAD_LO];
static void pad_reserve(uint64_t a, uint64_t b) {
    if (a < PAD_LO) a = PAD_LO;
    if (b > PAD_HI) b = PAD_HI;
    for (; a < b; a++) g_pad_res[a - PAD_LO] = 1;
}
static int pad_scan(uint64_t base) {
    static const uint32_t KEEP[][2] = {
        { 0x8F6A000u, 0x8F6AF80u },   /* ps5-mvfg launch hook (m2inj), usual place (0xF25 B) */
        { 0x8F6AF80u, 0x8F6AFC0u },   /* ps5-mvfg world-wait counters */
        { 0x8F6B000u, 0x8F6B880u },   /* ps5-mvfg module loader (m3b3c, 0x814 B), written when the world loads */
        { 0x8F6A220u, 0x8F6A26Cu }, { 0x8F6A270u, 0x8F6A39Eu }, { 0x8F6A400u, 0x8F6A5FAu },   /* VI-Patch: Ultrawide, FOV, Weather fix */
        { 0x8F6B880u, 0x8F6B8CFu }, { 0x8F6BFA8u, 0x8F6BFF8u },                              /* VI-Patch: Unlock hidden settings, FOV */
        { 0x8F6BE00u, 0x8F6BEF0u },   /* VI-Patch 120 Hz cave (HZ_CAVE) */
    };
    if (phys_rw(base + PAD_LO, g_pad, sizeof g_pad, 0)) return -1;
    memset(g_pad_res, 0, sizeof g_pad_res);
    for (size_t i = 0; i < sizeof KEEP / sizeof KEEP[0]; i++) pad_reserve(KEEP[i][0], KEEP[i][1]);
    FILE *f = fopen(MVFG_LOG, "r");            /* "code area: the launch hook (m2inj) at 0x8f69300..0x8f6a225 (moved...)" */
    int n = 0;
    if (f) {
        char ln[512];
        while (fgets(ln, sizeof ln, f))
            for (char *q = ln; (q = strstr(q, "0x")); q += 2) {
                unsigned long long a, b;
                if (sscanf(q, "0x%llx..0x%llx", &a, &b) != 2 || b <= a) continue;
                if (a >= base + PAD_LO && a < base + PAD_HI) { a -= base; b -= base; }   /* absolute -> RVA */
                if (a < PAD_HI && b > PAD_LO && b - a < 0x3000) { pad_reserve(a, b + 1); n++; }
            }
        fclose(f);
    }
    if (n) lg("Code padding: %d range(s) from ps5-mvfg's loader log kept free", n);
    return 0;
}
static int pad_free(uint32_t va, uint32_t len) {
    if (va < PAD_LO + PAD_MARGIN || va + len + PAD_MARGIN > PAD_HI) return 0;
    for (uint32_t x = va - PAD_MARGIN; x < va + len + PAD_MARGIN; x++) if (g_pad[x - PAD_LO] || g_pad_res[x - PAD_LO]) return 0;
    return 1;
}
static void pad_why(uint32_t va, uint32_t len, const char *what) {   /* the log line for a place that is not free */
    if (va < PAD_LO || va + len > PAD_HI) return;
    char hx[3 * 16 + 1] = "";
    for (int i = 0; i < 16 && va + i < PAD_HI; i++) sprintf(hx + 3 * i, "%02x ", g_pad[va + i - PAD_LO]);
    int res = 0; for (uint32_t x = va; x < va + len; x++) res |= g_pad_res[x - PAD_LO];
    lg("Code padding: %s's usual place %x is taken (%s; bytes there: %s)", what, va, res ? "kept for ps5-mvfg / VI-Patch" : "in use, or other code within 32 B", hx);
}
/* a place for len bytes: pref if free, else the highest free one (16-aligned); 0 = no room */
static uint32_t pad_alloc(uint32_t len, uint32_t pref, const char *what) {
    if (pref && pad_free(pref, len)) return pref;
    if (pref) pad_why(pref, len, what);
    for (uint32_t va = (PAD_HI - PAD_MARGIN - len) & ~15u; va >= PAD_LO + PAD_MARGIN; va -= 16)
        if (pad_free(va, len)) { lg("Code padding: %s at %x (%u B)", what, va, len); return va; }
    lg("Code padding: no room for %s (%u B)", what, len);
    return 0;
}

/* ------------------------------------------------------------ own memory block (src/caves.map zone "own")
   The eboot caves are full, so mods that only the payload installs live in a block mapped into the game right after
   the eboot image: RVA 0xE800000 (nothing is mapped from 0xE7C8000 to 0x10000000), in rel32 reach of every hook site,
   so caves keep their 5-byte jmps. The game makes it itself: a one-shot loader (asm/ownload.asm) on the CPad::Update
   site calls the game's own libkernel mmap (MAP_FIXED | MAP_EXCL, RWX) from the pad thread, then the site is put
   back. Then every page is written once so phys_rw finds it.
   Console, 2026-12-02: a block made by ptrace from a stopped game thread worked, but the next
   save load never finished (black screen), with or without the block kept: the hijacked thread was left broken.
   Made once the game has finished starting (own_tick: timecycle modifier table loaded and stable, i.e. main menu).
   A payload sent again while the game runs finds the block and keeps it. */
#define OWN_RVA   0xE800000u
#define OWN_SZ    0x40000u
#define OL_CAVE   0x8F69380u                  /* asm/ownload.asm (outside LPZ Framegen's 0x8F6A600..0x8F6BD31) */
#define OL_SITE   0x8412402u                  /* CPad::Update after scePadReadState (the Gyro aim site) */
#define OL_S      0xE7C54E8u                  /* {u64 mmap, u32 req, u32 prot, u64 result} */
static const char OL_HEX[] = "5051b801000000b903000000f00fb10d5cc185055958755b50515256574150415141524153554889e54883e4f0488d3d4c6c8905be000004008b1535c18505b9125000004983c8ff4531c9ff1517c1850548890520c18505c7050ec18505020000004889ec5d415b415a415941585f5e5a595883bbb005000000e90a904aff";
static const uint8_t OL_ORIG[7] = { 0x83, 0xbb, 0xb0, 0x05, 0x00, 0x00, 0x00 };   /* cmp dword [rbx+0x5b0], 0 */
static int g_own;                             /* 1 = the block is in this game process */
static int g_own_pending;                     /* 1 = not made yet: own_tick waits for the game to finish starting */
/* one call fn(OWN, OWN_SZ, prot, flags, -1, 0) through the loader on the pad thread (fn = mmap, or the exec test);
   0 = the game ran it (*res = rax), -1 = not run */
static const uint8_t OL_REL[] = { 0x10, 0x30, 0x3b, 0x4d, 0x54, 0x5a, 0x7b };   /* the loader's rel32 fields (built at OL_CAVE) */
static int own_load(uint64_t base, uint64_t mm, uint32_t prot, uint64_t *res) {
    uint8_t cave[sizeof OL_HEX / 2], cur[sizeof cave], site[7];
    int n = hexb(OL_HEX, cave, sizeof cave);
    if (phys_rw(base + OL_SITE, site, 7, 0)) return -1;
    /* vi-ytm 1.0.5: the loader goes where the padding is free (pad_alloc), moved by the difference; our own leftover
       at OL_CAVE (an older version) counts as free there */
    uint32_t at = 0;
    if (!phys_rw(base + OL_CAVE, cur, (size_t)n, 0) && !memcmp(cur, cave, (size_t)n)) at = OL_CAVE;
    else if (pad_scan(base) || !(at = pad_alloc((uint32_t)n, OL_CAVE, "own-block loader"))) { lg("Own block: no free place for the loader: radio off this launch"); return -1; }
    for (size_t i = 0; i < sizeof OL_REL; i++) { int32_t d; memcpy(&d, cave + OL_REL[i], 4); d -= (int32_t)(at - OL_CAVE); memcpy(cave + OL_REL[i], &d, 4); }
    if (memcmp(site, OL_ORIG, 7)) {
        /* vi-ytm 1.0.3: Gyro aim (Patch Manager) puts "jmp its cave; nop; nop" on this site, and its cave runs the
           original instruction and comes back. The loader then ends with a jump to that cave instead of the original
           instruction + jmp back (the last 12 bytes), and the site gets Gyro's jump back afterwards. */
        int32_t gr; memcpy(&gr, site + 1, 4); uint64_t gt = (uint64_t)((int64_t)OL_SITE + 5 + gr);
        if (site[0] != 0xe9 || site[5] != 0x90 || site[6] != 0x90 || gt < 0x1000u || gt >= 0x8F6C000u) {
            lg("Own block: pad site %x is not original or a jump (another tool): no block", OL_SITE); return -1;
        }
        int32_t r2 = (int32_t)(gt - (at + (uint32_t)n - 12 + 5));
        uint8_t tail[12] = { 0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 }; memcpy(tail + 1, &r2, 4);
        memcpy(cave + n - 12, tail, 12);
        lg("Own block: pad site has a jump to %llx (Gyro aim): the loader chains to it", (unsigned long long)gt);
    }
    if (phys_rw(base + at, cur, (size_t)n, 0)) return -1;
    for (int i = 0; i < n; i++) if (cur[i] && cur[i] != cave[i]) { lg("Own block: loader place %x not free", at); return -1; }
    struct { uint64_t fn; uint32_t req, prot; uint64_t res; } st = { mm, 0, prot, 0 };
    uint32_t req = 1;
    uint8_t jmp[7] = { 0xe9, 0, 0, 0, 0, 0x90, 0x90 }; int32_t rel = (int32_t)(at - (OL_SITE + 5)); memcpy(jmp + 1, &rel, 4);
    if (phys_rw(base + at, cave, (size_t)n, 1) || phys_rw(base + OL_S, &st, sizeof st, 1) ||
        phys_rw(base + OL_S + 8, &req, 4, 1) || phys_rw(base + OL_SITE, jmp, 7, 1)) {
        phys_rw(base + OL_SITE, site, 7, 1); lg("Own block: loader write failed"); return -1;
    }
    int64_t t0 = now_ms();
    while (now_ms() - t0 < 5000 && !phys_rw(base + OL_S + 8, &req, 4, 0) && req != 2) usleep(10000);
    phys_rw(base + OL_SITE, site, 7, 1);           /* site back; let threads already inside get out */
    usleep(100000);
    if (phys_rw(base + OL_S + 8, &req, 4, 0)) return -1;
    if (req == 1) { uint32_t z = 0; phys_rw(base + OL_S + 8, &z, 4, 1); }
    if (req != 3) { memset(cur, 0, (size_t)n); phys_rw(base + at, cur, (size_t)n, 1); }   /* vi-ytm 1.0.5: loader gone, its place free again */
    if (req != 2) { lg("Own block: the pad thread did not run the loader (state %u, %lld ms)", req, (long long)(now_ms() - t0)); return -1; }
    phys_rw(base + OL_S + 16, res, 8, 0);
    lg("Own block: pad thread called %llx (prot %u) -> %llx (%lld ms)", (unsigned long long)mm, prot, (unsigned long long)*res, (long long)(now_ms() - t0));
    return 0;
}
/* kernel_mprotect finds the map entry by walking the process's vm_map splay tree without its lock; the game's own
   mmap/munmap calls re-splay it all the time, so a walk can miss the entry and fail (console, 2026-12-03: mprotect -1
   once after a reboot, every earlier launch 0). Tried again a few times before the block is given up. */
static int own_mprotect(pid_t pid, uint64_t blk) {
    int mp = -1;
    for (int i = 0; i < 40 && mp; i++) { mp = kernel_mprotect(pid, (intptr_t)blk, OWN_SZ, PROT_READ | PROT_WRITE | PROT_EXEC); if (mp) usleep(25000); }
    return mp;
}
/* 1 = block ready, 0 = not (mods in it are skipped), -1 = libkernel not loaded yet (try again) */
static int own_ensure(pid_t pid, uint64_t base) {
    static uint8_t page[0x4000];
    uint64_t blk = base + OWN_RVA, mm = 0, r = (uint64_t)-1;
    g_own = 0;
    /* an earlier payload run made it: every page of the block is present (written once at creation). Checked with the
       page walk: kernel_proc_copyout also "succeeds" on an unmapped address (console, 2026-12-02). */
    int present = 1; uint8_t b;
    for (uint64_t o = 0; o < OWN_SZ && present; o += sizeof page) present = !phys_rw(blk + o, &b, 1, 0);
    if (present) {
        int mp = own_mprotect(pid, blk);
        lg("Own block: already in the game at %llx (mprotect %d)", (unsigned long long)blk, mp);
        if (mp) { lg("Own block: not made executable: mods in the block are off"); return 0; }
        return g_own = 1;
    }
    static const char *const kl[] = { "libkernel.sprx", "libkernel_web.sprx", "libkernel_sys.sprx" };
    uint32_t h;
    for (int i = 0; i < 3 && !mm; i++) if (!kernel_dynlib_handle(pid, kl[i], &h) && h) mm = (uint64_t)kernel_dynlib_dlsym(pid, h, "mmap");
    if (!mm || (int64_t)mm < 0) return -1;
    if (own_load(base, mm, PROT_READ | PROT_WRITE | PROT_EXEC, &r)) return 0;
    if (r != blk) {                                /* RWX refused: RW, then kernel_mprotect */
        lg("Own block: RWX mmap refused (%llx): RW + kernel_mprotect", (unsigned long long)r);
        if (own_load(base, mm, PROT_READ | PROT_WRITE, &r)) return 0;
    }
    if (r != blk) { lg("Own block: mmap at %llx gave %llx: mods in the block are off", (unsigned long long)blk, (unsigned long long)r); return 0; }
    int mp = own_mprotect(pid, blk);   /* always: RWX from mmap may not be executable */
    int wr = 0;
    memset(page, 0, sizeof page);
    for (uint64_t o = 0; o < OWN_SZ; o += sizeof page) wr |= kernel_proc_copyin(pid, page, (intptr_t)(blk + o), sizeof page);
    uint32_t chk = 1;
    int pr = phys_rw(blk + OWN_SZ - 4, &chk, 4, 0);
    lg("Own block: %llx..%llx (RVA %x), mprotect %d, touch %d, phys_rw %d", (unsigned long long)blk,
       (unsigned long long)(blk + OWN_SZ), OWN_RVA, mp, wr, pr);
    if (mp || wr || pr || chk) return 0;
    /* exec test: the pad thread runs a stub from the block (mov eax, MAGIC; lock inc dword [counter]; ret) before any
       mod is put there. A crash right after "exec test" in the log = the block's pages are not executable. */
    static const uint8_t T[] = { 0xb8, 0x32, 0x50, 0x49, 0x56, 0xf0, 0xff, 0x05, 0xf4, 0x00, 0x00, 0x00, 0xc3 };
    uint64_t ta = blk + OWN_SZ - 0x1000, tr = 0; uint32_t cnt = 0;
    if (phys_rw(ta, (void *)T, sizeof T, 1)) return 0;
    lg("Own block: exec test at %llx...", (unsigned long long)ta);
    if (own_load(base, ta, 0, &tr) || phys_rw(ta + 0x100, &cnt, 4, 0) || (uint32_t)tr != 0x56495032u || cnt != 1) {
        lg("Own block: exec test FAILED (rax %llx, counter %u): mods in the block are off", (unsigned long long)tr, cnt); return 0;
    }
    lg("Own block: exec test OK (code in the block runs on the pad thread)");
    return g_own = 1;
}
static int in_own(const struct pgroup *g) {
    for (int i = 0; i < g->n; i++) if (g->l[i].rva >= OWN_RVA && g->l[i].rva < OWN_RVA + OWN_SZ) return 1;
    return 0;
}

/* Settings > Camera > VI-Patch > "Third Person Field of View" (our own menu row, group Unlock hidden settings):
   value v 0..74 -> 30 + 5*v percent (14 = 100 %). While the row is in the game it drives the FOV, fov.txt is ignored. */
static uint32_t g_own_last = 0xffffffffu;
/* The game does not keep this (PC) field on PS5: at every launch it comes back as the stock value 2.
   So the payload keeps the slider value in /data/vi-patch/fovrow.txt and puts it back (14 = 100 % the first time). */
static uint32_t fovrow_saved(void) {
    FILE *m = fopen(DIR_ "/fovrow.txt", "r"); int s = 14;
    if (m) { if (fscanf(m, "%d", &s) != 1) s = 14; fclose(m); }
    return s < 0 || s > (int)OWN_FOV_MAX ? 14u : (uint32_t)s;
}
static void fovrow_save(uint32_t s) { FILE *m = fopen(DIR_ "/fovrow.txt", "w"); if (m) { fprintf(m, "%u\n", s); fclose(m); } }
__attribute__((unused)) static int ownrows_tick(void) {
    uint32_t w = 0, v = 0; uint64_t p = 0, obj = 0;
    if (!g_game || !g_cave) return 0;
    if (phys_rw(g_base + OWN_FOV_TITLE_RVA, &w, 4, 0) || w != OWN_FOV_TITLE) return 0;
    if (phys_rw(g_base + 0xE76F510u, &p, 8, 0) || !p || phys_rw(p + 8, &obj, 8, 0) || !obj) return 0;
    if (phys_rw(obj + OWN_FOV_FIELD, &v, 4, 0)) return 0;
    uint32_t s = fovrow_saved();
    if (v == 2 && s != 2) {                              /* stock value from the game: restore the player's value */
        if (!phys_rw(obj + OWN_FOV_FIELD, &s, 4, 1)) { v = s; if (g_own_last == 0xffffffffu) lg("FOV row: restored %u", s); }
    }
    if (v > OWN_FOV_MAX) return 0;
    if (v != g_own_last) {
        uint32_t pct = 30 + 5 * v;
        if (!phys_rw(g_base + FOV_S, &pct, 4, 1)) {
            if (g_own_last != 0xffffffffu) notify("FOV %u%%", pct);
            g_own_last = v; g_mem_t = (int)pct; lg("FOV: menu row %u -> third person %u%%", v, pct);
            if (v != s) fovrow_save(v);
        }
    }
    return 1;
}
#define RQ_WEATHER 0xE7C7F20u
#define RQ_TIME    0xE7C7F24u
#define RQ_SEASON  0xE7C7F28u
#define RQ_CYCLE   0xE7C7F2Cu
#define WFIX_KEY   0xE7C7F00u          /* Weather fix 3.3 state: key byte 0 = re-apply the chapter season next tick */
#define W_         0xD796A00u

static uint64_t settings_obj(void) {
    uint64_t p = 0, o = 0;
    if (phys_rw(g_base + 0xE76F510u, &p, 8, 0) || !p || phys_rw(p + 8, &o, 8, 0)) return 0;
    return o;
}
static int file_exists(const char *f) { FILE *x = fopen(f, "r"); if (x) fclose(x); return x != 0; }
static void file_touch(const char *f) { FILE *x = fopen(f, "w"); if (x) fclose(x); }
static int row_here(uint32_t rva, uint32_t key) { uint32_t w = 0; return !phys_rw(g_base + rva, &w, 4, 0) && w == key; }
static int vireq_here(void) {                                     /* site 0x151BF2C = e9 <rel32 to 0x8F69400> */
    uint8_t b[5] = {0}; int32_t rel = 0x8F69400 - (0x151BF2C + 5);
    return !phys_rw(g_base + 0x151BF2Cu, b, 5, 0) && b[0] == 0xE9 && !memcmp(b + 1, &rel, 4);
}
static void rq(uint32_t rva, uint32_t v) { phys_rw(g_base + rva, &v, 4, 1); }
/* first run: the donor fields hold stock values of other settings (0xC60 = 30, 0x854 = ?), so start at 0 once */
static uint32_t field_u32(uint64_t obj, uint32_t off, const char *init, uint32_t max) {
    uint32_t v = 0;
    if (!file_exists(init)) { phys_rw(obj + off, &v, 4, 1); file_touch(init); return 0; }
    phys_rw(obj + off, &v, 4, 0);
    if (v > max) { v = max; phys_rw(obj + off, &v, 4, 1); }   /* the slider has no upper limit of its own: snap it back */
    return v;
}

/* ---- Weather: 0 normal, 1..13 (see VIP_WEATHER_DESC) */
static const char *WXN[17] = { "am_sunny", "am_clear", "am_scattered_clouds", "am_clouds", "am_overcast", "am_haze",
    "am_misty", "am_fog", "am_drizzle", "am_shower", "am_rain", "am_heavyrain", "am_thunder_storm",
    "am_tropical_storm", "am_hurricane", "hail", "sandstorm" };
static const uint8_t WXI[17] = { 0x15, 0x13, 0x1a, 0x1b, 0x1f, 0x20, 0x16, 0x18, 0x28, 0x25, 0x24, 0x23, 0x2b, 0x2c, 0x2d, 0x0d, 0x0e };
static uint32_t joaat_l(const char *s) { uint32_t h = 0; for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static int wx_index(int v) {
    uint32_t n = 0, h = joaat_l(WXN[v - 1]), x = 0; uint64_t arr = 0;
    if (!phys_rw(g_base + W_, &n, 4, 0) && !phys_rw(g_base + W_ + 0x38, &arr, 8, 0) && arr && n && n < 1024)
        for (uint32_t i = 0; i < n; i++) if (!phys_rw(arr + (uint64_t)i * 0x38, &x, 4, 0) && x == h) return (int)i;
    return WXI[v - 1] < n ? WXI[v - 1] : -1;
}
static uint32_t g_wx_last = 0; static int64_t g_wx_next = 0;
static void wx_tick(uint64_t obj) {
    float f = 0;
    if (!row_here(WXROW_TITLE_RVA, WXROW_TITLE)) return;
    if (!file_exists("/data/vi-patch/wxrow.init")) { phys_rw(obj + WXROW_FIELD, &f, 4, 1); file_touch("/data/vi-patch/wxrow.init"); }
    if (phys_rw(obj + WXROW_FIELD, &f, 4, 0)) return;
    uint32_t v = f < 0.5f ? 0 : f > 16.5f ? 17 : (uint32_t)(f + 0.5f);
    if (v == 0) { if (g_wx_last) { rq(RQ_WEATHER, 0xFFFFFFFFu); lg("Weather row: released"); } g_wx_last = 0; return; }
    int idx = wx_index((int)v); if (idx < 0) return;
    int32_t p = -1; phys_rw(g_base + W_ + 0x34C, &p, 4, 0);
    if (v != g_wx_last || (p != idx && now_ms() >= g_wx_next)) {  /* new value, or a mission took it: ask again (max every 2 s) */
        rq(RQ_WEATHER, (uint32_t)idx + 1); g_wx_next = now_ms() + 2000;
        if (v != g_wx_last) lg("Weather row: %u -> type %d (request)", v, idx);
    }
    g_wx_last = v;
}

/* ---- Time of Day: 0 off, 1..24 = hour (24 = 00:00). Set once per change; the clock keeps running. */
static uint32_t g_td_last = 0;
static void td_tick(uint64_t obj) {
    if (!row_here(TDROW_TITLE_RVA, TDROW_TITLE)) return;
    uint32_t v = field_u32(obj, TDROW_FIELD, "/data/vi-patch/tdrow.init", 24);
    if (v > 24) v = 24;
    if (v && v != g_td_last) { uint32_t h = v % 24; rq(RQ_TIME, h + 1); lg("Time row: %02u:00 (request)", h); }
    g_td_last = v;
}

/* ---- Season: 0 game (Weather fix), 1 winter, 2 spring, 3 summer, 4 autumn. Held: re-asked when the active pair differs. */
static const uint32_t SN_SET[4] = { 0x3EAC282Au, 0x6A4FDBC9u, 0x91F6D955u, 0x6C51F409u };
static const uint32_t SN_CYC[4] = { 0xD74C17E3u, 0x6F9D6D8Au, 0xE402EEEAu, 0xB0F34E0Cu };   /* chapter cycles (Weather fix table) */
static int season_active(uint32_t *set, uint32_t *cyc) {          /* sets[[0xD7970C8]].hash / .subs[[0xD7970CC]].hash */
    uint64_t sets = 0, subs = 0; uint32_t si = 0, ci = 0; uint16_t ns = 0, nc = 0;
    if (phys_rw(g_base + 0xD7970B8u, &sets, 8, 0) || !sets || phys_rw(g_base + 0xD7970C0u, &ns, 2, 0) ||
        phys_rw(g_base + 0xD7970C8u, &si, 4, 0) || phys_rw(g_base + 0xD7970CCu, &ci, 4, 0) || si >= ns) return 0;
    if (phys_rw(sets + si * 0x18ull, set, 4, 0) || phys_rw(sets + si * 0x18ull + 8, &subs, 8, 0) ||
        phys_rw(sets + si * 0x18ull + 0x10, &nc, 2, 0) || !subs || ci >= nc) return 0;
    return !phys_rw(subs + ci * 0x28ull, cyc, 4, 0);
}
static uint32_t g_sn_last = 0, g_sn_save_set = 0, g_sn_save_cyc = 0; static int64_t g_sn_next = 0;
__attribute__((unused)) static void sn_tick(uint64_t obj, int weatherfix_on) {
    if (!row_here(SNROW_TITLE_RVA, SNROW_TITLE)) return;
    uint32_t v = field_u32(obj, SNROW_FIELD, "/data/vi-patch/snrow.init", 4), s = 0, c = 0;
    if (v > 4) v = 4;
    int have = season_active(&s, &c);
    if (v == 0) {
        if (g_sn_last) {                                            /* release */
            if (weatherfix_on) { uint8_t z = 0; phys_rw(g_base + WFIX_KEY, &z, 1, 1); lg("Season row: back to the Weather fix"); }
            else if (g_sn_save_set) { rq(RQ_CYCLE, g_sn_save_cyc); rq(RQ_SEASON, g_sn_save_set); lg("Season row: back to %08x/%08x", g_sn_save_set, g_sn_save_cyc); }
        }
        g_sn_last = 0; return;
    }
    if (!g_sn_last && have) { g_sn_save_set = s; g_sn_save_cyc = c; }   /* what to restore without the Weather fix */
    uint32_t ws = SN_SET[v - 1], wc = SN_CYC[v - 1];
    if (v != g_sn_last || (have && c != wc && now_ms() >= g_sn_next)) {
        rq(RQ_CYCLE, wc); rq(RQ_SEASON, ws); g_sn_next = now_ms() + 5000;   /* cycle first, set hash last (the trigger) */
        if (v != g_sn_last) lg("Season row: %u -> %08x/%08x (request)", v, ws, wc);
    }
    g_sn_last = v;
}

/* Weather / Time of Day are NOT kept between launches (user 2026-11-29). Their donor fields are real game settings the
   game saves itself, so at every launch: clear them, and for 2 minutes clear them again if the game's saved value comes back. */
static int64_t g_rows_t0; static uint32_t g_td0; static float g_wx0; static int g_rows_reset;
static void rows_reset(uint64_t obj) {
    int64_t t = now_ms(); uint32_t z = 0; float fz = 0, f = 0; uint32_t v = 0;
    if (!g_rows_reset) {
        g_rows_reset = 1; g_rows_t0 = t;
        if (row_here(TDROW_TITLE_RVA, TDROW_TITLE) && !phys_rw(obj + TDROW_FIELD, &g_td0, 4, 0) && g_td0) { phys_rw(obj + TDROW_FIELD, &z, 4, 1); lg("Time row: saved value %u cleared", g_td0); }
        if (row_here(WXROW_TITLE_RVA, WXROW_TITLE) && !phys_rw(obj + WXROW_FIELD, &g_wx0, 4, 0) && g_wx0 >= 0.5f) { phys_rw(obj + WXROW_FIELD, &fz, 4, 1); lg("Weather row: saved value cleared"); }
        return;
    }
    if (t - g_rows_t0 > 120000) return;
    if (g_td0 && row_here(TDROW_TITLE_RVA, TDROW_TITLE) && !phys_rw(obj + TDROW_FIELD, &v, 4, 0) && v == g_td0) phys_rw(obj + TDROW_FIELD, &z, 4, 1);
    if (g_wx0 >= 0.5f && row_here(WXROW_TITLE_RVA, WXROW_TITLE) && !phys_rw(obj + WXROW_FIELD, &f, 4, 0) && f == g_wx0) phys_rw(obj + WXROW_FIELD, &fz, 4, 1);
}
static void vip_rows_tick(int weatherfix_on) {
    uint64_t obj;
    if (!g_game || !vireq_here() || !(obj = settings_obj())) return;
    rows_reset(obj);
    wx_tick(obj); td_tick(obj); (void)weatherfix_on;   /* Season row removed (user 2026-11-29) */
}

static int code_is(uint32_t rva, const char *hex) {       /* bytes at rva == hex ? */
    uint8_t want[16], cur[16]; int n = (int)strlen(hex) / 2;
    hexb(hex, want, sizeof want);
    return n <= 16 && !phys_rw(g_base + rva, cur, n, 0) && !memcmp(cur, want, n);
}
/* ---- VI-PATCH tab ON/OFF rows (own rows, OWNTAB.md W3): value byte in our bss, the game never saves it.
   First sight: the row shows the patch's current state (vipatch.txt). Then a change of the row switches the patch live,
   with live-safe writes: No Vignette = one byte per site (jne -> jno, same target), No Dark Edges = load addresses only. */
struct vtog { uint32_t title_rva; const char *key; uint32_t val_rva; const struct pline *l; int n; const struct pline *alt; int altn; const char *name; int cfg; };
static const struct vtog TOG[] = {
    { OWNTOG_TITLE_0, "vip_no_vignette",   OWNTOG_VAL_0, g3, 2, g3_xml, 2, "No Vignette", 0 },
    { OWNTOG_TITLE_1, "vip_no_dark_edges", OWNTOG_VAL_1, gD, 5, NULL, 0, "No Dark Edges", 0 },
    { OWNTOG_TITLE_2, "vip_no_dof",        OWNTOG_VAL_2, g4, 1, NULL, 0, "No depth of field", 0 },
    { OWNTOG_TITLE_3, "vip_no_lens_flare", OWNTOG_VAL_3, gL, 3, NULL, 0, "No lens flare", 0 },
    { OWNTOG_TITLE_4, "vip_uncensored",    OWNTOG_VAL_4, gU, 1, NULL, 0, "Uncensored", 0 },
    { OWNTOG_TITLE_7, "vip_no_motion_blur", OWNTOG_VAL_7, gMB, 2, NULL, 0, "No Motion Blur", 0 },
    { OWNTOG_TITLE_8, "vip_no_bloom",       OWNTOG_VAL_8, gNB, 2, NULL, 0, "No Bloom", 0 },
    { OWNTOG_TITLE_17, "vip_no_cam_shake",  OWNTOG_VAL_17, gCS, 3, NULL, 0, "No Camera Shake", 0 },
    { OWNTOG_TITLE_11, "vip_gyro",         OWNTOG_VAL_11, gGY + 1, 5, NULL, 0, "Gyro aim", 0 },   /* code + site only (constants: gy_tick) */
    { OWNTOG_TITLE_6, "vip_skip_logos",    OWNTOG_VAL_6, g5, 2, NULL, 0, "Skip intro logos", 1 },   /* start only: saved to vipatch.txt */
};
#define NTOG (int)(sizeof TOG / sizeof TOG[0])
static int g_tog_last[16] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static int lines_state(const struct pline *l, int n) { struct pgroup g = { "", 0, n, l }; return group_state(g_base, &g); }
static int lines_write(const struct pline *l, int n, int on) {
    static uint8_t b[2048], c[2048];             /* as apply_group: gyro code lines are 512 B (256 corrupted them) */
    for (int k = 0; k < n; k++) if (l[k].n > (int)sizeof b) return -1;   /* nothing written if a line can't fit */
    for (int k = 0; k < n; k++) {
        int i = on ? k : n - 1 - k;              /* on: caves/data first, jump last; off: jump back first */
        hexb(on ? l[i].new_ : l[i].orig, b, sizeof b);
        if (phys_rw(g_base + l[i].rva, b, l[i].n, 1) || phys_rw(g_base + l[i].rva, c, l[i].n, 0) || memcmp(b, c, l[i].n)) return -1;
    }
    return 0;
}
static int cfg_index(const char *name) { for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (!strcmp(GROUPS[i].name, name)) return i; return -1; }
static int nocase_n(const char *a, const char *b, size_t n) {   /* no strncasecmp import on the PS5 */
    for (size_t i = 0; i < n; i++) { char x = a[i], y = b[i]; if (x >= 'A' && x <= 'Z') x |= 0x20; if (y >= 'A' && y <= 'Z') y |= 0x20; if (x != y || !x) return 0; }
    return 1;
}
/* rewrite one "name=v" line of vipatch.txt (the payload's own file; other lines are copied as they are) */
static int cfg_set(const char *name, int v) {
    static char in[16384], out[17000]; size_t n = 0, o = 0; int found = 0;
    FILE *f = fopen(CFG, "r");
    if (f) { n = fread(in, 1, sizeof in - 1, f); fclose(f); }
    in[n] = 0;
    for (char *l = in; *l; ) {
        char *e = strchr(l, '\n'); size_t len = e ? (size_t)(e - l) + 1 : strlen(l);
        char *k = l; while (*k == ' ' || *k == '\t') k++;
        size_t nl = strlen(name);
        if (*k != '#' && nocase_n(k, name, nl)) {
            char *q = k + nl; while (*q == ' ' || *q == '\t') q++;
            if (*q == '=') { o += (size_t)snprintf(out + o, sizeof out - o, "%s=%d\n", name, v); found = 1; l += len; continue; }
        }
        if (o + len < sizeof out) { memcpy(out + o, l, len); o += len; }
        l += len;
    }
    if (!found) { if (o && out[o - 1] != '\n') out[o++] = '\n'; o += (size_t)snprintf(out + o, sizeof out - o, "%s=%d\n", name, v); }
    if (!(f = fopen(CFG, "w"))) return -1;
    fwrite(out, 1, o, f); fclose(f);
    return 0;
}
/* No Bloom and No lens flare share gL's line 3 (0xa727e9, forces the modifier slot's apply path). It stays in while
   either of the two is on and goes back only when both are off. */
static int nb_force(int want) {
    const struct pline *f = &gL[2];
    int fst = lines_state(f, 1);
    if (want) return fst == S_DONE ? 0 : fst == S_ORIG ? lines_write(f, 1, 1) : -1;
    int keep = lines_state(gL, 2) == S_DONE || lines_state(gNB, 2) == S_DONE;   /* the other patch still on */
    return keep || fst == S_ORIG ? 0 : lines_write(f, 1, 0);
}
static void tog_tick(void) {
    for (int i = 0; i < NTOG; i++) {
        const struct vtog *t = &TOG[i];
        if (!row_here(t->title_rva, joaat_l(t->key))) { g_tog_last[i] = -1; continue; }
        if (t->cfg) {                                                          /* start-only patch: the row = vipatch.txt */
            int gi = cfg_index(t->name); if (gi < 0) continue;
            uint8_t v = 0;
            if (g_tog_last[i] < 0) { v = (uint8_t)g_on[gi]; phys_rw(g_base + t->val_rva, &v, 1, 1); g_tog_last[i] = g_on[gi]; continue; }
            if (phys_rw(g_base + t->val_rva, &v, 1, 0) || (v != 0) == g_tog_last[i]) continue;
            g_tog_last[i] = v != 0; g_on[gi] = v != 0;
            int r = cfg_set(t->name, v != 0);
            lg("%s row: %s from the next start%s", t->name, v ? "on" : "off", r ? " (vipatch.txt NOT written)" : "");
            if (!r) notify("%s %s (next start)", t->name, v ? "on" : "off");
            continue;
        }
        int st = lines_state(t->l, t->n), on = st == S_DONE;
        if (t->l == gL && st != S_DONE && lines_state(gL, 2) == S_ORIG) st = S_ORIG;          /* only the shared force line is in */
        if (t->alt && lines_state(t->alt, t->altn) == S_DONE) on = 1;          /* vipatch.txt form of the patch */
        uint8_t v = 0;
        if (g_tog_last[i] < 0) { v = (uint8_t)on; phys_rw(g_base + t->val_rva, &v, 1, 1); g_tog_last[i] = on; continue; }
        if (phys_rw(g_base + t->val_rva, &v, 1, 0)) continue;
        int want = v != 0;
        if (want == g_tog_last[i]) continue;
        g_tog_last[i] = want;
        if (want == on) continue;
        int r;
        if (want && t->l == gNB) r = st == S_ORIG ? (nb_force(1) || lines_write(t->l, t->n, 1)) : -1;   /* force line before the slot call */
        else if (want && t->l == gL) r = st == S_ORIG ? lines_write(gL, 2, 1) | nb_force(1) : -1;
        else if (want) r = st == S_ORIG ? lines_write(t->l, t->n, 1) : -1;
        else if (t->l == gNB && st == S_DONE) r = lines_write(t->l, t->n, 0) | nb_force(0);
        else if (t->l == gL && st == S_DONE) r = lines_write(gL, 2, 0) | nb_force(0);
        else if (st == S_DONE) r = lines_write(t->l, t->n, 0);
        else r = lines_write(t->alt, t->altn, 0);                             /* vipatch.txt form: back to the originals */
        lg("%s row: %s%s", t->name, want ? "on" : "off", r ? " (FAILED: bytes not as expected)" : "");
        if (!r) {
            notify("%s %s", t->name, want ? "on" : "off");
            int gi = cfg_index(t->name);                                         /* keep it for the next start too */
            if (gi >= 0 && g_on[gi] != want) { g_on[gi] = want; if (cfg_set(t->name, want)) lg("  vipatch.txt NOT written"); }
        }
    }
}
/* ---- Ultrawide row (0 off, 1 = 21:9, 2 = 32:9), switched live. The aspect is an immediate in the UW cave (two copies);
   the shared projection hook 0x196C03C is pointed at the UW cave or back at the FOV cave (rel32 only = live safe).
   Only the first switch-on of a session installs the cave (not running yet) and the 8-byte site 0xA7A30C. Off = 16:9 (neutral). */
#define UW_CAVE  0x8F6A220u
#define FOV_HOOK 0x8F6A2C1u
#define UW_SITE  0x196C03Cu
static const uint32_t UW_ASP[3] = { 0x3FE38E39u, 0x40155555u, 0x40638E39u };   /* 16:9, 21:9 (2.333), 32:9 (3.556) */
static int g_uw_last = -1;
static int32_t rel5(uint32_t site, uint32_t to) { return (int32_t)(to - (site + 5)); }
static void uw_tick(void) {
    if (!row_here(OWNTOG_TITLE_5, joaat_l("vip_ultrawide"))) { g_uw_last = -1; return; }
    uint8_t s[8]; int32_t rel = 0; uint32_t imm = 0, v = 0;
    if (phys_rw(g_base + UW_SITE, s, 8, 0) || phys_rw(g_base + UW_CAVE + 0x11, &imm, 4, 0)) return;
    memcpy(&rel, s + 1, 4);
    int to_uw = s[0] == 0xE9 && rel == rel5(UW_SITE, UW_CAVE);
    int cur = to_uw ? (imm == UW_ASP[2] ? 2 : imm == UW_ASP[1] ? 1 : 0) : 0;
    if (g_uw_last < 0) { v = (uint32_t)cur; phys_rw(g_base + OWNTOG_VAL_5, &v, 4, 1); g_uw_last = cur; return; }
    if (phys_rw(g_base + OWNTOG_VAL_5, &v, 4, 0)) return;
    if (v > 2) { v = 2; phys_rw(g_base + OWNTOG_VAL_5, &v, 4, 1); }
    if ((int)v == g_uw_last) return;
    g_uw_last = (int)v;
    if ((int)v == cur) return;
    int r = 0; uint32_t a = UW_ASP[v];
    if (v) {
        if (lines_state(&gW21[0], 1) == S_ORIG) r |= lines_write(&gW21[0], 1, 1);          /* cave (not running yet) */
        r |= phys_rw(g_base + UW_CAVE + 0x11, &a, 4, 1) | phys_rw(g_base + UW_CAVE + 0x3F, &a, 4, 1);
        if (lines_state(&gW21[2], 1) == S_ORIG) r |= lines_write(&gW21[2], 1, 1);          /* aspect site 0xA7A30C, once */
        if (!to_uw) {
            if (s[0] == 0xE9) { int32_t nr = rel5(UW_SITE, UW_CAVE); r |= phys_rw(g_base + UW_SITE + 1, &nr, 4, 1); }
            else r |= lines_write(&gW21[1], 1, 1);
        }
    } else {
        r |= phys_rw(g_base + UW_CAVE + 0x11, &a, 4, 1) | phys_rw(g_base + UW_CAVE + 0x3F, &a, 4, 1);   /* 16:9 = neutral */
        if (lines_state(gV, 2) == S_DONE) { int32_t nr = rel5(UW_SITE, FOV_HOOK); r |= phys_rw(g_base + UW_SITE + 1, &nr, 4, 1); }
        else r |= lines_write(&gW21[1], 1, 0);
    }
    static const char *UWN[3] = { "off", "21:9", "32:9" };
    lg("Ultrawide row: %s%s", UWN[v], r ? " (FAILED)" : "");
    if (!r) {
        notify("Ultrawide %s", UWN[v]);
        int i21 = cfg_index("Ultrawide 21:9"), i32 = cfg_index("Ultrawide 32:9");   /* keep it for the next start too */
        if (i21 >= 0 && g_on[i21] != (v == 1)) { g_on[i21] = v == 1; cfg_set("Ultrawide 21:9", v == 1); }
        if (i32 >= 0 && g_on[i32] != (v == 2)) { g_on[i32] = v == 2; cfg_set("Ultrawide 32:9", v == 2); }
    }
}
/* ---- VI-PATCH > Camera > "First Person FOV" (own uint row 0..74, value u32 in our bss, the game never saves it; FP-FOV-ROW.md).
   0 = Off: S+8 = 100, the FOV cave leaves the first-person view alone, only the game's own First Person > Field of View
   setting counts. 1..74 -> 30 + 5*v percent (14 = 100 %, 35..400 %), the same mapping as the old third-person row.
   The cave multiplies tan(FOV/2) of the FINAL first-person camera FOV, i.e. after the game applied its own slider, so the
   two stack (game slider = base, row = zoom on top) and nobody writes the other's value: they cannot fight.
   The value is kept in /data/vi-patch/fpfovrow.txt (no file = 0 = Off) and put back into the row at first sight. */
#define FPFOV_MAX  74u
#define FPFOV_FILE DIR_ "/fpfovrow.txt"
#define GAME_FPFOV     0x8ECu          /* settings obj+0x8EC: game's MO_FPS_FOV (uint 0..20, default 13), read only, for the log */
#define GAME_FPFOV_VEH 0x8F0u          /* obj+0x8F0: MO_FPS_VEH_FOV (uint 0..20, default 10), read only */
static int g_fpfov_last = -1;
static uint32_t fpfov_saved(void) {
    FILE *m = fopen(FPFOV_FILE, "r"); int s = 0;
    if (m) { if (fscanf(m, "%d", &s) != 1) s = 0; fclose(m); }
    return s < 0 || s > (int)FPFOV_MAX ? 0u : (uint32_t)s;
}
static void fpfov_save(uint32_t s) { FILE *m = fopen(FPFOV_FILE, "w"); if (m) { fprintf(m, "%u\n", s); fclose(m); } }
static void fpfov_log(const char *what, uint32_t v) {
    uint64_t obj = settings_obj(); uint32_t gf = 0xffffffffu, gv = 0xffffffffu;
    if (obj) { phys_rw(obj + GAME_FPFOV, &gf, 4, 0); phys_rw(obj + GAME_FPFOV_VEH, &gv, 4, 0); }
    if (v) lg("First person FOV row: %s %u -> %u%% on top of the game setting (game FP FOV %d, vehicle %d)", what, v, 30 + 5 * v, (int)gf, (int)gv);
    else lg("First person FOV row: %s Off -> game setting only (game FP FOV %d, vehicle %d)", what, (int)gf, (int)gv);
}
static void fpfov_tick(void) {
    if (!g_game || !row_here(OWNTOG_TITLE_9, joaat_l("vip_fp_fov"))) { g_fpfov_last = -1; g_fp_pct = 100; return; }
    uint32_t v = 0;
    if (g_fpfov_last < 0) {                                   /* first sight this launch: the saved value into the row */
        v = fpfov_saved();
        if (phys_rw(g_base + OWNTOG_VAL_9, &v, 4, 1)) return;
        g_fpfov_last = (int)v; g_fp_pct = v ? (int)(30 + 5 * v) : 100;
        fpfov_log("restored", v);
        return;
    }
    if (phys_rw(g_base + OWNTOG_VAL_9, &v, 4, 0)) return;
    if (v > FPFOV_MAX) { v = FPFOV_MAX; phys_rw(g_base + OWNTOG_VAL_9, &v, 4, 1); }
    if ((int)v == g_fpfov_last) return;
    g_fpfov_last = (int)v; g_fp_pct = v ? (int)(30 + 5 * v) : 100;
    fpfov_save(v);
    fpfov_log("set", v);
    if (v) notify("First person FOV %u%%", 30 + 5 * v); else notify("First person FOV off (game setting)");
}
/* No Motion Blur: gMB only stops the settings loader, which ran at boot, so the two strength floats it wrote
   (3rd person, first person) are zeroed here while the patch is on and given back when it goes off. */
#define MB_STR 0xC62C408u
static float g_mb_save[2]; static int g_mb_saved, g_mb_on = -1;
static void mb_tick(void) {
    float f[2], z[2] = { 0.0f, 0.0f };
    int on = lines_state(gMB, 2) == S_DONE;
    if (phys_rw(g_base + MB_STR, f, 8, 0)) return;
    if (on && (f[0] != 0.0f || f[1] != 0.0f)) {
        if (!g_mb_saved) { memcpy(g_mb_save, f, 8); g_mb_saved = 1; }
        phys_rw(g_base + MB_STR, z, 8, 1);
    } else if (!on && g_mb_on == 1 && f[0] == 0.0f && f[1] == 0.0f) {
        float d[2] = { 0.2f, 0.2f };                         /* visualsettings default when nothing was saved */
        phys_rw(g_base + MB_STR, g_mb_saved ? g_mb_save : d, 8, 1);
        g_mb_saved = 0;
    }
    g_mb_on = on;
}
/* 120 Hz output without PS Patch System: the same method as PS Patch System (illusionyy, Apache-2.0,
   host/shellcode/user_videoout_120hz.cpp): sceVideoOutOpen is hooked, then IsOutputSupported / ConfigureOutput(handle, 15).
   Nothing else changes (like PS Patch System "120 Hz forced"). Freeze-at-launch + GOT slot route: HSgod's research. Late call (the system resets the output during startup,
   a later call sticks): timing idea from another PS5 payload (GPL-3.0), no code taken. */
#define HZ_GOT  0xA3EAA00u          /* GOT slot: sceVideoOutOpen */
#define HZ_CAVE 0x8F6BE00u
#define HZ_GOTRB 0xA3EAA28u         /* GOT slot: sceVideoOutRegisterBuffers2 */
#define HZ_GOTSF 0xA3EAAB8u         /* GOT slot: sceVideoOutSetFlipRate (its recalculation resets the output to 60 Hz) */
#define HZ_S    0xE7C7E80u          /* bss: real, isp, cfg (u64), stat, r1, r2, handle (u32) */
static int g_hz_state, g_pad_state, g_hz_arms; static int64_t g_hz_t0; static uint32_t g_hz_nre;
static int hz_wanted(void) { int gi = cfg_index("120 Hz"); return gi >= 0 && g_on[gi]; }
/* called right after the game appeared, with the game stopped (SIGSTOP); resumes it briefly while libs load */
static void hz_install(pid_t pid) {
    uint64_t base = 0; uint32_t h = 0; intptr_t op = 0, isp = 0, cfg = 0, rb = 0, sf = 0; uint64_t slot = 0;
    for (int t = 0; t < 600; t++) {
        if (!base) base = eboot_base(pid);
        if (base && !g_cr3) g_cr3 = game_cr3(pid);
        if (base && g_cr3 && !kernel_dynlib_handle(pid, "libSceVideoOut.sprx", &h) && h) {
            op = kernel_dynlib_dlsym(pid, h, "sceVideoOutOpen");
            isp = kernel_dynlib_dlsym(pid, h, "sceVideoOutIsOutputSupported");
            cfg = kernel_dynlib_dlsym(pid, h, "sceVideoOutConfigureOutput");
            rb = kernel_dynlib_dlsym(pid, h, "sceVideoOutRegisterBuffers2");
            sf = kernel_dynlib_dlsym(pid, h, "sceVideoOutSetFlipRate");
            if (op && isp && cfg && !phys_rw(base + HZ_GOT, &slot, 8, 0) && slot) break;
        }
        kill(pid, SIGCONT); usleep(5000); kill(pid, SIGSTOP);
    }
    if (!base || !op || !isp || !cfg || !slot) { lg("120 Hz: libSceVideoOut not ready (base %llx open %llx slot %llx)", (unsigned long long)base, (unsigned long long)op, (unsigned long long)slot); return; }
    g_base = base;
    uint64_t cave = base + HZ_CAVE;
    if (slot == cave) { lg("120 Hz: hook already in"); return; }
    if (slot != (uint64_t)op) { lg("120 Hz: Open slot %llx is not libSceVideoOut %llx (other tool?): not touched", (unsigned long long)slot, (unsigned long long)op); return; }
    uint64_t v[3] = { slot, (uint64_t)isp, (uint64_t)cfg }; uint32_t z[4] = { 0, 0, 0, 0 }; uint64_t chk = 0;
    int st = lines_state(gHZ, 1);
    if (st != S_ORIG && st != S_DONE) { lg("120 Hz: cave area not free (state %d)", st); return; }
    if ((st == S_ORIG && lines_write(gHZ, 1, 1)) || phys_rw(base + HZ_S, v, 24, 1) || phys_rw(base + HZ_S + 24, z, 16, 1)) { lg("120 Hz: cave/bss write failed"); return; }
    uint64_t zz[3] = { 0, 0, 0 }; phys_rw(base + HZ_S + 0x28, zz, 24, 1);      /* rb, sf, re-apply counters */
    /* the game resets the output to 60 Hz when it recalculates its flip rate: re-apply 120 Hz after these two calls */
    static const struct { uint32_t got, ent, bss; const char *nm; } RE[2] = { { HZ_GOTRB, 0x90, 0x28, "RegisterBuffers2" }, { HZ_GOTSF, 0xa0, 0x30, "SetFlipRate" } };
    intptr_t fn[2] = { rb, sf };
    for (int i = 0; i < 0; i++) {   /* re-apply hooks OFF: re-configuring after SetFlipRate/RegisterBuffers2 made RegisterBuffers2 fail (crash 0x851E0E2) */
        uint64_t sv = 0, ent = cave + RE[i].ent, real = (uint64_t)fn[i];
        if (!fn[i] || phys_rw(base + RE[i].got, &sv, 8, 0) || sv != real) { lg("120 Hz: %s slot %llx is not libSceVideoOut %llx: not hooked", RE[i].nm, (unsigned long long)sv, (unsigned long long)real); continue; }
        if (phys_rw(base + HZ_S + RE[i].bss, &real, 8, 1) || phys_rw(base + RE[i].got, &ent, 8, 1)) lg("120 Hz: %s hook write failed", RE[i].nm);
        else lg("120 Hz: %s hooked (120 Hz applied again after it)", RE[i].nm);
    }
    if (phys_rw(base + HZ_GOT, &cave, 8, 1) || phys_rw(base + HZ_GOT, &chk, 8, 0) || chk != cave) { lg("120 Hz: GOT write failed"); return; }
    lg("120 Hz: Open hooked before the game opened VideoOut (open %llx isp %llx cfg %llx)", (unsigned long long)op, (unsigned long long)isp, (unsigned long long)cfg);
}
/* ---- ShellCore HFR: port of PS Patch System (illusionyy, Apache-2.0): patch/patch_shellcore.c patchShellcore() +
   patchGetAppInfoSfo(), host/shellcode/shellcore_attribute.cpp enableHFR(), shared/shellcore_attr.h, shared/dynlib.h.
   Without it SceShellUI puts the app back to its default 60 Hz mode right after the game's ConfigureOutput(15):
   ShellCore's app info must say the app allows HFR / VRR. PS Patch System does it for every app; here only PPSA38500.
   Same steps: stop SceShellCore, make its main module RWX, use its .eh_frame as code cave, redirect the GetAppInfo call
   (found with PS Patch System's ps5 patterns) to a hook that calls the original then sets ATTRIBUTE3 kHFR | kVRR.
   Lasts until reboot. Hook source: runs/hz120/hfr.asm. */
typedef struct {                       /* shared/dynlib.h dynlib_obj_t (PS5) */
    unsigned long next, path, unknown0[2]; unsigned int refcount; unsigned long handle;
    unsigned long mapbase, mapsize, textsize, database, datasize, unknown1, unknown1size, entry, unknown2, vaddrbase;
    unsigned int tlsindex; unsigned long tlsinit, tlsinitsize, tlssize, tlsoffset, tlsalign, pltgot, unknown3[6], init, fini;
    unsigned long eh_frame_hdr, eh_frame_hdr_size, eh_frame, eh_frame_size; int status, flags;
    unsigned long unknown4[5], dynsec, unknown5[6];
} sc_obj_t;
static int sc_dynlib_obj(pid_t pid, unsigned long handle, sc_obj_t *o) {   /* shared/dynlib.c: proc + 0x3e8 = object list */
    intptr_t kproc = kernel_get_proc(pid); unsigned long k = 0;
    if (!kproc || kernel_copyout(kproc + 0x3e8, &k, 8) < 0) return -1;
    for (int n = 0; k && n < 512; n++) {
        if (kernel_copyout((intptr_t)k, o, sizeof *o) < 0) return -1;
        if (o->handle == handle) return 0;
        k = o->next;
    }
    return -1;
}
static int sc_match(const uint8_t *m, const char *pat) {      /* "e8 ? ? ..." , ? = any byte */
    for (const char *p = pat; *p; ) {
        while (*p == ' ') p++;
        if (!*p) break;
        if (*p == '?') { p++; m++; continue; }
        unsigned v; if (sscanf(p, "%2x", &v) != 1 || *m != (uint8_t)v) return 0;
        p += 2; m++;
    }
    return 1;
}
static uintptr_t sc_scan(pid_t pid, uintptr_t start, size_t size, const char *pat, size_t off) {   /* memory.c pid_chunk_scan */
    static uint8_t mem[8192];
    size_t plen = 0;
    for (const char *p = pat; *p; p++) if (*p != ' ' && (p == pat || p[-1] == ' ')) plen++;
    for (size_t i = 0; i + sizeof mem <= size; i += sizeof mem) {
        if (kernel_proc_copyout(pid, (intptr_t)(start + i), mem, sizeof mem)) continue;
        for (size_t j = 0; j + plen <= sizeof mem; j++) if (sc_match(mem + j, pat)) return start + i + j + off;
    }
    return 0;
}
static const uint8_t HFR4[] = { 0x53, 0x41, 0x54, 0x41, 0x55, 0x48, 0x89, 0xfb, 0x49, 0x89, 0xcc, 0x48, 0xb8, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0xff, 0xd0, 0x41, 0x89, 0xc5, 0x48, 0x85, 0xdb, 0x74, 0x27, 0x4d, 0x85, 0xe4, 0x74, 0x22, 0x48, 0xb8, 0x50, 0x50, 0x53, 0x41, 0x33, 0x38, 0x35, 0x30, 0x48, 0x39, 0x03, 0x75, 0x13, 0x66, 0x83, 0x7b, 0x08, 0x30, 0x75, 0x0c, 0x41, 0x81, 0x8c, 0x24, 0xef, 0xbe, 0xad, 0x7e, 0x40, 0x00, 0x04, 0x00, 0x44, 0x89, 0xe8, 0x41, 0x5d, 0x41, 0x5c, 0x5b, 0xc3 };   /* GetAppInfo(title, p2, p3, pInfo): fw 9.00+ */
static const uint8_t HFR3[] = { 0x53, 0x41, 0x54, 0x41, 0x55, 0x48, 0x89, 0xfb, 0x49, 0x89, 0xd4, 0x48, 0xb8, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0xff, 0xd0, 0x41, 0x89, 0xc5, 0x48, 0x85, 0xdb, 0x74, 0x27, 0x4d, 0x85, 0xe4, 0x74, 0x22, 0x48, 0xb8, 0x50, 0x50, 0x53, 0x41, 0x33, 0x38, 0x35, 0x30, 0x48, 0x39, 0x03, 0x75, 0x13, 0x66, 0x83, 0x7b, 0x08, 0x30, 0x75, 0x0c, 0x41, 0x81, 0x8c, 0x24, 0xef, 0xbe, 0xad, 0x7e, 0x40, 0x00, 0x04, 0x00, 0x44, 0x89, 0xe8, 0x41, 0x5d, 0x41, 0x5c, 0x5b, 0xc3 };   /* GetAppInfo(title, p2, pInfo) */
static void hfr_shellcore(void) {
    static const struct { const char *pat; size_t off; } PAT[] = {    /* patch_shellcore.c ps5_patterns */
        { "e8 ? ? ? ? 48 8b 85 ? ? ? ? 4c 89 ? ? 89 ? 48 8b 70 10 e8 ? ? ? ?", 22 },             /* 4.00-6.00 & 8.00 */
        { "49 8b 76 10 4c 89 ef 4c 89 e2 e8 ? ? ? ? 85 c0 0f 89", 10 },                          /* 7.00 */
        { "48 8b 85 ? ? ? ? 48 8d 75 ? 4c 89 ef 4c 89 ? 48 8b 50 10 e8 ? ? ? ? 41 89 ?", 21 },   /* 9.00+ - 10.00+ */
        { "49 8b 55 10 48 8b bd ? ? ? ? 48 8d 75 ? 4c 89 e1 e8 ? ? ? ? 41 89 c6", 18 },          /* 11.00+ */
        { "49 8b 55 10 48 8b bd ? ? ? ? 48 8b 8d ? ? ? ? 48 8d 75 ? e8 ? ? ? ? 41 89 c6", 22 },  /* 12.00+ */
    };
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 }; size_t sz = 0; uint8_t *buf, *p; pid_t sc = -1;
    if (sysctl(mib, 4, NULL, &sz, NULL, 0) || !(buf = malloc(sz))) return;
    if (!sysctl(mib, 4, buf, &sz, NULL, 0))
        for (p = buf; p < buf + sz;) {
            struct kinfo_proc *ki = (struct kinfo_proc *)p;
            if (ki->ki_structsize <= 0) break;
            p += ki->ki_structsize;
            if (!strcmp(ki->ki_comm, "SceShellCore")) { sc = ki->ki_pid; break; }
        }
    free(buf);
    if (sc < 0) { lg("HFR: SceShellCore not found"); return; }
    sc_obj_t o; memset(&o, 0, sizeof o);
    if (sc_dynlib_obj(sc, 0, &o) || !o.mapbase || !o.mapsize || !o.eh_frame || o.eh_frame_size < 0x100) { lg("HFR: ShellCore module info not read"); return; }
    uint32_t fw = kernel_get_fw_version() >> 16;                     /* shellcore_attribute.cpp get_ps5_attr() */
    uint32_t attr = (fw >= 0x100 && fw <= 0x1060) ? 0x26c : (fw >= 0x1100 && fw <= 0x1300) ? 0x1f4 : 0x214;
    if (kill(sc, SIGSTOP)) { lg("HFR: could not stop SceShellCore"); return; }
    int prot = kernel_mprotect(sc, (intptr_t)o.mapbase, o.mapsize, 7);   /* PROT_READ | PROT_WRITE | PROT_EXEC, like patchShellcore() */
    uintptr_t site = 0; int idx = -1;
    for (int i = 0; i < (int)(sizeof PAT / sizeof PAT[0]) && !site; i++) if ((site = sc_scan(sc, o.mapbase, o.mapsize, PAT[i].pat, PAT[i].off))) idx = i;
    uint8_t c[5] = { 0 }; int32_t rel = 0;
    if (!site || kernel_proc_copyout(sc, (intptr_t)site, c, 5) || c[0] != 0xe8) {
        lg("HFR: GetAppInfo call not found (mprotect %d, site %llx) - nothing written", prot, (unsigned long long)site);
        kill(sc, SIGCONT); return;
    }
    memcpy(&rel, c + 1, 4);
    uintptr_t orig = site + 5 + (intptr_t)rel, ehe = o.eh_frame + o.eh_frame_size;
    if (orig >= o.eh_frame && orig < ehe) { lg("HFR: GetAppInfo call already hooked (PS Patch System or earlier run): left alone"); kill(sc, SIGCONT); return; }
    if (orig < o.mapbase || orig >= o.mapbase + o.mapsize) { lg("HFR: GetAppInfo call goes outside ShellCore (%llx): other tool, left alone", (unsigned long long)orig); kill(sc, SIGCONT); return; }
    int is_new = idx > 1;                                            /* patchGetAppInfoSfo: is_new_fw_ps5 = idx > 1 -> Hook2 (pInfo = arg 4) */
    uint8_t cave[sizeof HFR4]; memcpy(cave, is_new ? HFR4 : HFR3, sizeof cave);
    uint64_t o64 = orig; uint32_t a3 = attr + 8;                     /* struct attr: ATTRIBUTE3 is the third u32 */
    memcpy(cave + 13, &o64, 8); memcpy(cave + 62, &a3, 4);
    uintptr_t at = (ehe - 0x80) & ~(uintptr_t)0xf;                   /* end of .eh_frame (PS Patch System's own frame starts at the beginning) */
    int64_t d = (int64_t)at - (int64_t)(site + 5);
    uint8_t chk[sizeof cave];
    if (at < o.eh_frame || d > 0x7fffffff || d < -0x80000000LL || kernel_proc_copyin(sc, cave, (intptr_t)at, sizeof cave) ||
        kernel_proc_copyout(sc, (intptr_t)at, chk, sizeof chk) || memcmp(chk, cave, sizeof cave)) {
        lg("HFR: cave write failed at %llx", (unsigned long long)at); kill(sc, SIGCONT); return;
    }
    int32_t nrel = (int32_t)d, back = 0;
    if (kernel_proc_copyin(sc, &nrel, (intptr_t)(site + 1), 4) || kernel_proc_copyout(sc, (intptr_t)(site + 1), &back, 4) || back != nrel) {
        lg("HFR: call write failed at %llx", (unsigned long long)site); kill(sc, SIGCONT); return;
    }
    kill(sc, SIGCONT);
    lg("HFR: ShellCore GetAppInfo hooked (pattern %d, site %llx, orig %llx, cave %llx, attr 0x%x, fw %x, mprotect %d)",
       idx, (unsigned long long)site, (unsigned long long)orig, (unsigned long long)at, attr, fw, prot);
}
/* 120 Hz + 60 FPS pacing (issue #111: flicker on a PS5 Pro): with frame lock auto the game shows each frame for
   60 / fps refreshes (0x44A326D, clamp 1..4; two more copies). Our 60 FPS sets fps = 60, so at 120 Hz that is 1 refresh
   and frames are shown for uneven times. Like HSgod's payload (PS5 FPS unlocker, built-in 120 Hz) the 60 / 61
   constants become 120 / 121 while 120 Hz is on: 120 / 60 = 2 refreshes = even 60 FPS. Only with 60 FPS (40 FPS uses its
   own fixed lock); never when 120 Hz did not come on (60 FPS would become 30). */
static const struct pline gHZK[] = {
    { 0x44A326E, 1, "3c", "78" }, { 0x44A3288, 1, "3d", "79" },
    { 0x851C81E, 1, "3c", "78" }, { 0x851C838, 1, "3d", "79" },
    { 0x852228C, 1, "3c", "78" }, { 0x85222A7, 1, "3d", "79" },
};
#define FRAMELOCK 0xE7BBB08u        /* u8 requested frame lock, 0xFF = auto: writing it makes the game redo SetFlipRate */
static void hz_pacing(void) {
    int g60 = cfg_index("60 FPS"), g40 = cfg_index("40 FPS");
    if (g60 < 0 || !g_on[g60] || (g40 >= 0 && g_on[g40])) { lg("120 Hz pacing: left stock (60 FPS not the active cap)"); return; }
    int st = lines_state(gHZK, 6);
    if (st != S_DONE) {
        if (st != S_ORIG) { lg("120 Hz pacing: SKIPPED (bytes not 01.002.001 originals)"); return; }
        if (lines_write(gHZK, 6, 1)) { lg("120 Hz pacing: write FAILED"); return; }
    }
    /* the byte holds the interval the game already picked (1 with the old constants): set it back to auto (0xFF, like
       HSgod's SetFlipRate recalculation) so the game picks again with 120 -> 2 (console 2026-12-01: 0x01 -> 0x02) */
    uint8_t lock = 0, ff = 0xFF;
    phys_rw(g_base + FRAMELOCK, &lock, 1, 0);
    phys_rw(g_base + FRAMELOCK, &ff, 1, 1);
    lg("120 Hz pacing: each 60 FPS frame on 2 refreshes (frame lock was 0x%02x, set to auto)", lock);
}
static void hz_tick(void) {
    if (!hz_wanted() || g_hz_state > 2) return;
    if (g_hz_state == 2) {
        /* v5: the cave asks for 120 Hz on every sceVideoOutOpen (like HSgod's wrapper), so there is no late call any more
           (one switch). For the log: how often the game opened the screen, and the result after the last open. */
        uint32_t r[4] = { 0, 0, 0, 0 }, nopen = 0;                  /* stat, r1, r2, handle */
        if (phys_rw(g_base + HZ_S + 24, r, 16, 0) || phys_rw(g_base + HZ_S + 0x34, &nopen, 4, 0)) return;
        if (nopen != g_hz_nre) {
            g_hz_nre = nopen;
            lg("120 Hz: screen opened %u time(s); last handle 0x%x IsOutputSupported = 0x%x ConfigureOutput = 0x%x", nopen, r[3], r[1], r[2]);
        }
        return;
    }
    uint64_t slot = 0;
    if (g_hz_state == 0) {
        if (phys_rw(g_base + HZ_GOT, &slot, 8, 0) || slot != g_base + HZ_CAVE) { lg("120 Hz: not hooked this launch (send the payload before starting the game)"); g_hz_state = 3; return; }
        g_hz_state = 1; g_hz_t0 = now_ms(); return;
    }
    uint32_t r[4] = { 0, 0, 0, 0 };                                 /* stat, r1, r2, handle */
    if (phys_rw(g_base + HZ_S + 24, r, 16, 0)) return;
    if (!r[0]) { if (now_ms() - g_hz_t0 > 60000) { lg("120 Hz: Open never ran"); g_hz_state = 3; } return; }
    lg("120 Hz: handle 0x%x IsOutputSupported = 0x%x ConfigureOutput = 0x%x", r[3], r[1], r[2]);
    g_hz_state = 2;
    if (r[0] != 1) { lg("120 Hz: not supported by this display, staying at 60 Hz"); g_hz_state = 3; return; }
    /* 40 FPS keeps its lock of 3 vblanks = 40 at 120 Hz (as with PS Patch System 120 Hz forced); 60 FPS gets
       hz_pacing() once 120 Hz is really on (after the first late call). */
    lg("120 Hz: on (one switch)");
    notify("120 Hz on");
    hz_pacing();
}
/* Freecam (asm/freecam.asm, R3 + D-pad Left): the cave keeps its state at FC_S (bss tail). Once per game start the
   payload gives it the speed / look values of freecam.txt; when D-pad Up / Down change the speed in game it is saved
   back. On / off is shown as a notification, and the hook counters go to the log (H_CAM has to count every frame). */
#define FC_S     0xE7C7E00u
#define FCCFG    DIR_ "/freecam.txt"
struct fcst { uint32_t on, prev, npad, ncam, ncamon, supp; float yaw, pitch, pos[4], right[4], fwd[4], up[4], speed, look; uint32_t ntog; };
static int g_fc_init; static uint32_t g_fc_tog; static float g_fc_speed, g_fc_look;
static void fc_save(float speed, float look) {
    FILE *f = fopen(FCCFG, "w");
    if (!f) return;
    fprintf(f, "# VI-Patch Freecam (R3 + D-pad Left). Left stick move, right stick look, R1 / L1 up / down,\n"
               "# R2 faster (x5), L2 slower (x0.1), D-pad Up / Down speed x2 / /2 (saved here).\n"
               "# speed = metres per second (0.25 to 128), look = turn speed in radians per second.\n"
               "speed=%.2f\nlook=%.2f\n", (double)speed, (double)look);
    fclose(f);
}
static void fc_read(float *speed, float *look) {
    *speed = 5.0f; *look = 2.0f;
    FILE *f = fopen(FCCFG, "r");
    if (!f) { fc_save(*speed, *look); return; }
    char b[128];
    while (fgets(b, sizeof b, f)) {
        char *k = b; while (*k == ' ' || *k == '\t') k++;
        if (*k == '#' || !strchr(k, '=')) continue;
        float v = (float)atof(strchr(k, '=') + 1);
        if (keyis(k, "speed") && v > 0) *speed = v < 0.25f ? 0.25f : v > 128.0f ? 128.0f : v;
        if (keyis(k, "look") && v > 0) *look = v > 20.0f ? 20.0f : v;
    }
    fclose(f);
}
static void fc_tick(void) {
    const struct pgroup *g = NULL;
    for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (GROUPS[i].l == gFC) g = &GROUPS[i];
    if (!g || group_state(g_base, g) != S_DONE) return;
    struct fcst s;
    if (phys_rw(g_base + FC_S, &s, sizeof s, 0)) return;
    if (!g_fc_init) {
        fc_read(&g_fc_speed, &g_fc_look);
        phys_rw(g_base + FC_S + offsetof(struct fcst, speed), &g_fc_speed, 4, 1);
        phys_rw(g_base + FC_S + offsetof(struct fcst, look), &g_fc_look, 4, 1);
        g_fc_init = 1; g_fc_tog = s.ntog;
        lg("Freecam: speed %.2f m/s, look %.2f rad/s", (double)g_fc_speed, (double)g_fc_look);
        return;
    }
    static int every; static uint32_t last_pad = 0xffffffffu, last_cam;
    if (++every >= 10 && (s.npad != last_pad || s.ncam != last_cam)) {   /* both hooks must count every frame */
        lg("Freecam hooks: pad %u (+%u), camera %u (+%u) in ~10 s, held %08x, %s", s.npad, s.npad - last_pad,
           s.ncam, s.ncam - last_cam, s.prev, s.on ? "on" : "off");
        every = 0; last_pad = s.npad; last_cam = s.ncam;
    }
    if (s.ntog != g_fc_tog) {
        g_fc_tog = s.ntog;
        if (s.on) notify("Freecam on\nL stick move, R stick look\nR1 / L1 up / down, R2 fast, L2 slow\n"
                         "D-pad Up / Down speed x2 / /2 (%.2g m/s)\nR3 + Left: back", (double)s.speed);
        else notify("Freecam off");
        lg("Freecam %s: hooks pad %u, camera %u (%u while on)", s.on ? "on" : "off", s.npad, s.ncam, s.ncamon);
    }
    if (s.speed > 0 && s.speed != g_fc_speed) {
        g_fc_speed = s.speed; fc_save(g_fc_speed, g_fc_look);
        lg("Freecam: speed %.2f m/s (saved)", (double)g_fc_speed);
    }
}
#define GY_S     0xE800900u     /* own memory block (OWN_RVA) */
#define GYCFG    DIR_ "/gyro.txt"
#define GYROWS   DIR_ "/gyrorows.txt"
#define GY_RO    0xE800800u     /* gyro constants (own memory block) */
/* Gyro aim v7 (GYRO-AIM.md): the cave turns the active game camera directly (method: Gyro4All by gfgerard, MIT).
   Settings in the cave's state S (runs/gyroaim/gyro.c struct S): +0x20 mode, sens_yaw, sens_pitch, dz, smooth,
   +0x4C local (0 = player space), +0xC0 tpoff, fpoff. Written every second (the game clears this bss once after start).
   VI-PATCH > Camera rows: Gyro Aim (on/off = the "Gyro aim" group, tog_tick), Third Person, First Person,
   Sensitivity X (yaw, row 14) and Sensitivity Y (pitch, row 18), 1-30, 10 = 1.0 (saved in gyrorows.txt; PR #151 by
   FranLMSP, rows placed for 2.0). gyro.txt = invert_x / invert_y and the advanced values. */
struct gyset { uint32_t mode; float sens_yaw, sens_pitch, dz, smooth; };
static int g_gy_init;
static float g_gy_sens = 1.0f, g_gy_pitch = 1.0f, g_gy_dz = 0.01f, g_gy_sm = 0.0f;
static int g_gy_mode = 1, g_gy_ix, g_gy_iy;
static uint32_t g_gyr[6] = { 1, 1, 10, 10, 0, 0 }; /* rows: third / first person, sensitivity X, Y (PR #151), invert X, Y */
static int g_gyr_last = -1;
static void gy_write_default(void) {
    FILE *f = fopen(GYCFG, "w"); if (!f) return;
    fprintf(f, "# VI-Patch Gyro aim: VI-PATCH tab > Camera > Gyro Aim (hold L2 on foot and turn the controller to aim).\n"
               "# The Camera rows (third / first person, sensitivity X / Y, invert X / Y) are used when they are there; these are the rest.\n"
               "# sensitivity = camera degrees per controller degree (only without the Sensitivity X / Y rows), 0.1 to 10.\n"
               "# pitch = extra factor for up/down on top of the Y row (1 = same as left/right).\n"
               "# invert_x = 1: left/right the other way. invert_y = 1: up/down the other way (only until the Invert rows are switched).\n"
               "# deadzone = rad/s ignored (stops drift, 0.01). smoothing = rad/s below which small shakes are averaged (0 = off, try 0.05).\n"
               "# mode = 1 while L2 is held, 2 always on foot.\n"
               "sensitivity=1.0\npitch=1.0\ninvert_x=0\ninvert_y=0\ndeadzone=0.01\nsmoothing=0\nmode=1\n");
    fclose(f);
}
static void gy_read(void) {
    float sens = 1.0f, sp = 1.0f, dz = 0.01f, sm = 0.0f; int inv_x = 0, inv_y = 0, mode = 1, v3 = 0;
    FILE *f = fopen(GYCFG, "r");
    if (!f) gy_write_default();
    else {
        char b[160];
        while (fgets(b, sizeof b, f)) {
            if (strstr(b, "roll=") || strstr(b, "accel=")) v3 = 1;   /* stick-route test build file */
            char *k = b; while (*k == ' ' || *k == '\t') k++;
            if (*k == '#' || !strchr(k, '=')) continue;
            float v = (float)atof(strchr(k, '=') + 1);
            if (keyis(k, "sensitivity") && v > 0) sens = v < 0.1f ? 0.1f : v > 10.0f ? 10.0f : v;
            if (keyis(k, "pitch") && v > 0) sp = v > 10.0f ? 10.0f : v;
            if (keyis(k, "invert_x")) inv_x = v != 0;
            if (keyis(k, "invert_y")) inv_y = v != 0;
            if (keyis(k, "deadzone") && v >= 0) dz = v > 0.5f ? 0.5f : v;
            if (keyis(k, "smoothing") && v >= 0) sm = v > 1.0f ? 1.0f : v;
            if (keyis(k, "mode") && (v == 1 || v == 2)) mode = (int)v;
        }
        fclose(f);
        if (v3) { lg("Gyro aim: gyro.txt from a test build, written again with the defaults"); gy_write_default();
                  sens = 1.0f; sp = 1.0f; inv_x = inv_y = 0; dz = 0.01f; sm = 0.0f; mode = 1; }
    }
    g_gy_sens = sens; g_gy_pitch = sp; g_gy_dz = dz; g_gy_sm = sm; g_gy_mode = mode; g_gy_ix = inv_x; g_gy_iy = inv_y;
}
/* gyrorows.txt: tp fp sensX sensY invX invY. Older files: 3 values (one sensitivity for both axes) or 4 (no invert):
   the invert rows then start from gyro.txt invert_x / invert_y. */
static void gyrows_load(void) {
    FILE *f = fopen(GYROWS, "r"); unsigned a[6];
    if (!g_gy_init) { gy_read(); g_gy_init = 1; }
    g_gyr[4] = g_gy_ix != 0; g_gyr[5] = g_gy_iy != 0;
    if (f) {
        int n = fscanf(f, "%u %u %u %u %u %u", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5]);
        if (n == 3 && a[2] >= 1 && a[2] <= 30) a[3] = a[2];
        if (n < 6) { a[4] = g_gyr[4]; a[5] = g_gyr[5]; }
        if (n >= 3 && a[2] >= 1 && a[2] <= 30 && a[3] >= 1 && a[3] <= 30)
            for (int i = 0; i < 6; i++) g_gyr[i] = (i == 2 || i == 3) ? a[i] : a[i] != 0;
        fclose(f);
    }
}
static void gyrows_save(void) {
    FILE *f = fopen(GYROWS, "w");
    if (f) { fprintf(f, "%u %u %u %u %u %u\n", g_gyr[0], g_gyr[1], g_gyr[2], g_gyr[3], g_gyr[4], g_gyr[5]); fclose(f); }
}
#define GYR_N 6
#define GYR_SLIDER(i) ((i) == 2 || (i) == 3)
static const uint32_t GYR_TITLE[GYR_N] = { OWNTOG_TITLE_12, OWNTOG_TITLE_13, OWNTOG_TITLE_14, OWNTOG_TITLE_18, OWNTOG_TITLE_19, OWNTOG_TITLE_20 };
static const uint32_t GYR_VAL[GYR_N] = { OWNTOG_VAL_12, OWNTOG_VAL_13, OWNTOG_VAL_14, OWNTOG_VAL_18, OWNTOG_VAL_19, OWNTOG_VAL_20 };
static const char *const GYR_KEY[GYR_N] = { "vip_gyro_tp", "vip_gyro_fp", "vip_gyro_sens", "vip_gyro_sens_y", "vip_gyro_inv_x", "vip_gyro_inv_y" };
static const char *const GYR_NAME[GYR_N] = { "Gyro third person", "Gyro first person", "Gyro sensitivity X", "Gyro sensitivity Y",
                                             "Gyro invert X", "Gyro invert Y" };
/* the 6 setting rows: first sight this launch = saved values into the rows, then follow them. 1 = rows in use */
static int gyrows_tick(void) {
    for (int i = 0; i < GYR_N; i++) if (!row_here(GYR_TITLE[i], joaat_l(GYR_KEY[i]))) { g_gyr_last = -1; return 0; }
    if (g_gyr_last < 0) {
        gyrows_load();
        for (int i = 0; i < GYR_N; i++) {
            if (GYR_SLIDER(i)) phys_rw(g_base + GYR_VAL[i], &g_gyr[i], 4, 1);
            else { uint8_t b = (uint8_t)g_gyr[i]; phys_rw(g_base + GYR_VAL[i], &b, 1, 1); }
        }
        g_gyr_last = 1;
        lg("Gyro aim rows: restored third person %u, first person %u, sensitivity X %u, Y %u, invert X %u, Y %u",
           g_gyr[0], g_gyr[1], g_gyr[2], g_gyr[3], g_gyr[4], g_gyr[5]);
        return 1;
    }
    int changed = -1;
    for (int i = 0; i < GYR_N; i++) {
        uint32_t v = 0;
        if (GYR_SLIDER(i)) {
            if (phys_rw(g_base + GYR_VAL[i], &v, 4, 0)) return 1;
            if (v == 0) { g_gyr_last = -1; return 1; }   /* the menu never gives 0: an empty row (new game) = restore, never save */
            if (v > 30) { v = 30; phys_rw(g_base + GYR_VAL[i], &v, 4, 1); }
        } else { uint8_t b = 0; if (phys_rw(g_base + GYR_VAL[i], &b, 1, 0)) return 1; v = b != 0; }
        if (v != g_gyr[i]) { g_gyr[i] = v; changed = i; }
    }
    if (changed >= 0) {
        gyrows_save();
        if (GYR_SLIDER(changed)) notify("Gyro sensitivity %c %u.%u", changed == 2 ? 'X' : 'Y', g_gyr[changed] / 10, g_gyr[changed] % 10);
        else notify("%s %s", GYR_NAME[changed], g_gyr[changed] ? "on" : "off");
        lg("Gyro aim rows: %s -> %u", GYR_NAME[changed], g_gyr[changed]);
    }
    return 1;
}
static void gy_tick(void) {
    int rows = gyrows_tick();
    const struct pgroup *g = NULL;
    for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (GROUPS[i].l == gGY) g = &GROUPS[i];
    if (!g) return;
    for (int i = 0; i < g->n; i++) {          /* code + site in place? (the bss constants are checked below) */
        struct pgroup one = { g->name, 0, 1, &g->l[i] };
        if (g->l[i].rva != GY_RO && group_state(g_base, &one) != S_DONE) return;
    }
    for (int i = 0; i < g->n; i++) {          /* the game clears this bss after start: put the constants back */
        struct pgroup one = { g->name, 0, 1, &g->l[i] };
        if (g->l[i].rva == GY_RO && group_state(g_base, &one) != S_DONE && !apply_group(g_base, &one))
            lg("Gyro aim: constants written again (the game had cleared them)");
    }
    if (!g_gy_init) { gy_read(); g_gy_init = 1; }
    float syaw = rows ? (float)g_gyr[2] * 0.1f : g_gy_sens;      /* X row (yaw) */
    float spitch = (rows ? (float)g_gyr[3] * 0.1f : g_gy_sens) * g_gy_pitch;   /* Y row (pitch) x gyro.txt pitch */
    int ix = rows ? (int)g_gyr[4] : g_gy_ix, iy = rows ? (int)g_gyr[5] : g_gy_iy;   /* invert: the rows (start from gyro.txt) */
    struct gyset w = { (uint32_t)g_gy_mode, ix ? -syaw : syaw, iy ? -spitch : spitch, g_gy_dz, g_gy_sm };
    uint32_t local = 0, off[2] = { rows ? !g_gyr[0] : 0u, rows ? !g_gyr[1] : 0u };
    struct gyset cur; uint32_t coff[2];
    if (phys_rw(g_base + GY_S + 0x20, &cur, sizeof cur, 0) || phys_rw(g_base + GY_S + 0xC0, coff, 8, 0)) return;
    if (memcmp(&cur, &w, sizeof w) || memcmp(coff, off, 8)) {   /* first time, a row change, or the game cleared it */
        phys_rw(g_base + GY_S + 0x20, &w, sizeof w, 1);
        phys_rw(g_base + GY_S + 0x4C, &local, 4, 1);
        phys_rw(g_base + GY_S + 0xC0, off, 8, 1);
        lg("Gyro aim: mode %u, sensitivity %.2f / %.2f, deadzone %.3f, smoothing %.3f, third person %s, first person %s",
           w.mode, (double)w.sens_yaw, (double)w.sens_pitch, (double)w.dz, (double)w.smooth,
           off[0] ? "off" : "on", off[1] ? "off" : "on");
    }
    static int every; static uint32_t last_f = 0xffffffffu, last_a; uint32_t fa[2];
    if (++every >= 30 && !phys_rw(g_base + GY_S + 0x34, fa, 8, 0)) {
        if (fa[0] != last_f) lg("Gyro aim: pad frames %u (+%u), aiming frames %u (+%u)", fa[0], fa[0] - last_f, fa[1], fa[1] - last_a);
        every = 0; last_f = fa[0]; last_a = fa[1];
    }
}
/* ---- Radio (RADIO-SYSTEM.md sections 6-8, design v2: no skip cave, no silent mode).
   vi-radio.elf (player) and radiocustom.elf (Custom station "add") are built in byte-identical and started as their own
   processes through the loader on 127.0.0.1:9021. Patch group "Custom radio" = the retune gate bypass (gate.asm): the
   clone is tuned without a physical slot, so the game plays it silent. Driver (main thread only):
   once the radio list is stable -> radiocustom "add"; when custom.log shows the station added:
   D1 clone +0x624 = -1 (add copies the template's slot), D5 UI table entry for 0xF60CF1EA (name + icon = the template's),
   then D3 every 250 ms: in a vehicle, its radio on and tuned to Custom -> player resume, else pause. */
#include "vi_radio_elf.h"
#include "radiocustom_elf.h"
#define RADIO_DIR DIR_ "/radio"
#define RC_LOG    RADIO_DIR "/custom.log"
#define RC_CLONE  0xE804000u
#define RC_HASH   0xF60CF1EAu        /* joaat("vip_radio_custom"); names table answers it with "Custom" */
static int is_audio(const char *n) {
    const char *d = strrchr(n, '.');
    return d && (!strcasecmp(d, ".mp3") || !strcasecmp(d, ".flac") || !strcasecmp(d, ".wav") || !strcasecmp(d, ".ogg"));
}
static int dir_has_music(const char *p) {
    DIR *d = opendir(p); struct dirent *e; int r = 0;
    while (d && !r && (e = readdir(d))) if (e->d_name[0] != '.' && is_audio(e->d_name)) r = 1;
    if (d) closedir(d);
    return r;
}
static int music_present(void) { return 1; /* native network source */
#if 0
    if (dir_has_music(RADIO_DIR)) return 1;
    for (int u = 0; u < 8; u++) { char p[32]; snprintf(p, sizeof p, "/mnt/usb%d/radio", u); if (dir_has_music(p)) return 1; }
    return 0;
#endif
}
static uint32_t fnv32(const unsigned char *b, unsigned n) { uint32_t h = 2166136261u; for (unsigned i = 0; i < n; i++) { h ^= b[i]; h *= 16777619u; } return h; }
static int to_loader(const unsigned char *b, unsigned n, const char *what) {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9021); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (s < 0 || connect(s, (struct sockaddr *)&a, sizeof a)) { lg("Radio: loader 127.0.0.1:9021 not reachable, %s not started", what); if (s >= 0) close(s); return -1; }
    size_t off = 0;
    while (off < n) { ssize_t k = write(s, b + off, n - off); if (k <= 0) break; off += (size_t)k; }
    close(s);
    lg("Radio: %s sent to the loader (%u of %u bytes, fnv1a32 %08x = the unmodified file, see build output)", what, (unsigned)off, n, fnv32(b, n));
    return off == n ? 0 : -1;
}
static int player_running(void) {           /* the player holds UDP 127.0.0.1:9118 */
    int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return 0;
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9118); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int busy = bind(s, (struct sockaddr *)&a, sizeof a) != 0;
    close(s); return busy;
}
/* Radio Volume row (VI-PATCH > Experimental, row 10): 0..10 = 0..100 % of the player's own stream (vi-radio.elf "vol N",
   pkt 5 to its audio service). Not the game or the PS5 system volume. Default 6 (60 %, the player's own default is 70).
   Saved in radiovol.txt; written into radio.txt before the player starts, so it starts at that level with no notification. */
#define RADVOL_FILE DIR_ "/radiovol.txt"
#define RADVOL_DEF  10u
static int g_rv_last = -1;
static uint32_t radvol_saved(void) {
    FILE *m = fopen(RADVOL_FILE, "r"); int s = (int)RADVOL_DEF;
    if (m) { if (fscanf(m, "%d", &s) != 1) s = (int)RADVOL_DEF; fclose(m); }
    return s < 1 || s > 10 ? RADVOL_DEF : (uint32_t)s;     /* 0 is never restored (user 2026-12-03: it went silent by itself) */
}
static void radvol_save(uint32_t v) { FILE *m = fopen(RADVOL_FILE, "w"); if (m) { fprintf(m, "%u\n", v); fclose(m); } }
static void radio_txt_volume(int pct) {      /* volume= line of the player's radio.txt (other lines kept as they are) */
    char buf[2048], out[2200]; size_t n = 0, o = 0; int done = 0;
    FILE *f = fopen(RADIO_DIR "/radio.txt", "r");
    int had = f != NULL;
    if (f) { n = fread(buf, 1, sizeof buf - 1, f); fclose(f); }
    buf[n] = 0;
    if (!had) {                              /* same text the player writes when the file is missing, our volume */
        o = (size_t)snprintf(out, sizeof out, "# VI-Patch radio. Put music (mp3 / flac / wav / ogg) in /data/vi-patch/radio/ or USB:/radio/\n"
            "# mode=car: only in vehicles (pauses on foot), mode=always: everywhere\nmode=car\nshuffle=1\nvolume=%d\n"
            "# autostart=1: play right away; 0: wait for Radio -> On in the VI-PATCH tab\nautostart=0\n", pct);
    } else {
        for (char *l = buf; *l && o < sizeof out - 64;) {
            char *e = strchr(l, '\n'); size_t len = e ? (size_t)(e - l) + 1 : strlen(l);
            if (!strncmp(l, "volume=", 7)) { o += (size_t)snprintf(out + o, sizeof out - o, "volume=%d\n", pct); done = 1; }
            else { memcpy(out + o, l, len); o += len; }
            l += len;
        }
        if (!done) o += (size_t)snprintf(out + o, sizeof out - o, "%svolume=%d\n", (o && out[o - 1] != '\n') ? "\n" : "", pct);
    }
    if ((f = fopen(RADIO_DIR "/radio.txt", "w"))) { fwrite(out, 1, o, f); fclose(f); }
}
/* Custom radio is off by default (user 2026-12-01): "Custom radio=1" in vipatch.txt turns on the patches, the Custom
   station and the player together */
static int radio_wanted(void) { int i = cfg_index("Custom radio"); return i >= 0 && g_on[i]; }
static void player_start(void) {
    if (!radio_wanted()) { lg("Radio: Custom radio is off (vipatch.txt Custom radio=0): player not started"); return; }
    mkdir(RADIO_DIR, 0777);
    if (player_running()) { lg("Radio: player already running"); return; }
    if (!music_present()) { lg("Radio: no music in " RADIO_DIR " or USB:/radio, player not started"); return; }
    radio_txt_volume((int)radvol_saved() * 10);
    to_loader(vi_radio_elf, vi_radio_elf_len, "vi-radio.elf (player, starts Off)");
}
static void player_cmd(const char *cmd);
/* game start: "stop" to the running player (it leaves its loop on C_STOP and its main returns = the process ends, lock
   port 9118 free), wait up to 2 s, then start the embedded player again: it rescans /data/vi-patch/radio + USB:/radio
   (new songs / USB sticks) and starts paused. */
static void player_restart(void) {
    if (player_running()) {
        player_cmd("stop");
        int64_t t = now_ms();
        while (player_running() && now_ms() - t < 2000) usleep(50000);
        lg("Radio: player %s after stop (%lld ms)", player_running() ? "STILL running" : "ended", (long long)(now_ms() - t));
    }
    player_start();
}
static void player_cmd(const char *cmd) {   /* UDP 127.0.0.1:9112 */
    int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return;
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9112); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sendto(s, cmd, strlen(cmd), 0, (struct sockaddr *)&a, sizeof a); close(s);
}
static void radvol_tick(void) {
    if (!g_game || !row_here(OWNTOG_TITLE_10, joaat_l("vip_radio_vol"))) { g_rv_last = -1; return; }
    uint32_t v = 0;
    if (g_rv_last < 0) {                      /* first sight this launch: the saved value into the row */
        v = radvol_saved();
        if (phys_rw(g_base + OWNTOG_VAL_10, &v, 4, 1)) return;
        g_rv_last = (int)v; lg("Radio Volume row: restored %u (%u %%)", v, v * 10);
        return;
    }
    if (phys_rw(g_base + OWNTOG_VAL_10, &v, 4, 0)) return;
    if (v > 10) { v = 10; phys_rw(g_base + OWNTOG_VAL_10, &v, 4, 1); }
    if ((int)v == g_rv_last) return;
    /* guard (user 2026-12-03): a button press moves the row by 1. A jump (e.g. 7 -> 0, the game resetting the row) or 0 is
       not the player's choice: put the last value back. Lowest real value is 1 (10 %). */
    if (v == 0 || (int)v - g_rv_last > 1 || g_rv_last - (int)v > 1) {
        uint32_t keep = (uint32_t)g_rv_last;
        phys_rw(g_base + OWNTOG_VAL_10, &keep, 4, 1);
        lg("Radio Volume row: ignored %u (was %d: %s), kept %u", v, g_rv_last, v == 0 ? "0 not allowed" : "jump, not one step", keep);
        return;
    }
    g_rv_last = (int)v; radvol_save(v); radio_txt_volume((int)v * 10);
    char c[16]; snprintf(c, sizeof c, "vol %u", v * 10);
    int run = player_running();
    if (run) player_cmd(c);                   /* the player shows its own "volume N" notification */
    else notify("Radio volume %u%%", v * 10);
    lg("Radio Volume row: set %u (%u %%)%s", v, v * 10, run ? ", sent to the player" : ", player not running (radio.txt only)");
}
static long file_size(const char *p) { struct stat st; return stat(p, &st) ? 0 : (long)st.st_size; }
static int rc_rd(uint64_t a, void *v, size_t n) { return kernel_proc_copyout(g_pid, (intptr_t)a, v, n); }
/* vi-ytm 1.0.4: writes into the game go through the page tables (phys_rw: page by page, exactly n bytes); the SDK's
   kernel_proc_copyin only for a page the game has not touched yet (no physical page). Console 2026-12-04: proc copyin
   wrote past the length it was given (the ring's guard caught the next PCM frames right after the ring's end, the same
   heap chunk the game aborted on three times). */
static int game_wr(uint64_t va, const void *src, size_t n) {
    if (!phys_rw(va, (void *)src, n, 1)) return 0;
    if (!g_cr3) return -1;                    /* vi-ytm 1.0.5: the game is gone (cr3_live): no copyin to a dead pid */
    return kernel_proc_copyin(g_pid, (void *)src, (intptr_t)va, n) ? -1 : 0;
}
static int rc_wr(uint64_t a, const void *v, size_t n) {
#ifdef WTRACK
    wtrack(a, n);
#endif
    uint8_t chk[0x18];
    if (game_wr(a, v, n)) return -1;
    if (n <= sizeof chk && (rc_rd(a, chk, n) || memcmp(chk, v, n))) return -2;
    return 0;
}
static int g_rc_state, g_rc_stable, g_rc_play; static long g_rc_off; static int64_t g_rc_t; static uint64_t g_rc_obj;
static void rc_launch(const char *cmd) {
    FILE *f = fopen(RADIO_DIR "/custom.txt", "w");
    if (!f) { lg("Radio: cannot write custom.txt"); g_rc_state = -1; return; }
    fprintf(f, "%s\n", cmd); fclose(f);
    g_rc_off = file_size(RC_LOG); g_rc_t = now_ms();
    char w[64]; snprintf(w, sizeof w, "radiocustom.elf (%s)", cmd);
    if (to_loader(radiocustom_elf, radiocustom_elf_len, w)) g_rc_state = -1;
}
static char *rc_log_part(void) {              /* custom.log written since the launch */
    static char b[16384]; b[0] = 0;
    FILE *f = fopen(RC_LOG, "r"); if (!f) return b;
    if (!fseek(f, g_rc_off, SEEK_SET)) { size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; }
    fclose(f); return b;
}
/* D5 (RADIO-SYSTEM.md sec. 9): the UI table [obj+0x8] (24 x 0x18 B {hash, UI key, icon key, ..}) has no spare room.
   Repurpose the entry of the non-wheel station 0xFD094486: +0 = RC_HASH, +4 = 0xFD094486 kept (the game's own text object,
   whose string the name capture overwrites with "Custom"), +8 = 0 (no icon).
   Skipped if not found or if that station is on the wheel now. Logged before / after. */
static void rc_ui_entry(uint64_t obj, uint32_t tpl_hash) {
    (void)tpl_hash;
    uint64_t tab = 0; uint16_t cnt = 0; uint32_t wheel = 0;
    rc_rd(obj + 0x8, &tab, 8); rc_rd(obj + 0x10, &cnt, 2); rc_rd(obj + 0x964, &wheel, 4);
    lg("Radio: UI table %llx count %u", (unsigned long long)tab, cnt);
    if (!tab || !cnt || cnt > 64 || wheel > 64) { lg("Radio: UI table / wheel not as expected: name entry skipped"); return; }
    static uint8_t t[64 * 0x18]; static uint64_t list[64];
    if (rc_rd(tab, t, (size_t)cnt * 0x18) || rc_rd(obj + 0x40, list, 8ull * wheel)) { lg("Radio: UI table unreadable: name entry skipped"); return; }
    for (uint32_t i = 0; i < wheel; i++) {
        uint64_t as = 0; uint32_t h = 0;
        if (list[i] && !rc_rd(list[i] + 0x368, &as, 8) && as && !rc_rd(as + 8, &h, 4) && h == 0xFD094486u) {
            lg("Radio: station fd094486 is on the wheel now (index %u): name entry skipped", i); return;
        }
    }
    for (int i = 0; i < cnt; i++) {
        uint32_t h; memcpy(&h, t + i * 0x18, 4);
        if (h == RC_HASH) { lg("Radio: UI table already has Custom (index %d)", i); return; }
    }
    for (int i = 0; i < cnt; i++) {
        uint32_t h; memcpy(&h, t + i * 0x18, 4);
        if (h != 0xFD094486u) continue;
        char hx[0x18 * 2 + 1];
        for (int k = 0; k < 0x18; k++) snprintf(hx + 2 * k, 3, "%02x", t[i * 0x18 + k]);
        lg("Radio: UI entry %d before: %s", i, hx);
        uint32_t ne[4] = { RC_HASH, 0xFD094486u, 0, 0 };    /* v4 (sec. 13): real key kept, icon key +8 = 0 (empty box) */
        int r = rc_wr(tab + (uint64_t)i * 0x18, ne, 16);
        uint8_t now[0x18] = {0}; rc_rd(tab + (uint64_t)i * 0x18, now, 0x18);
        for (int k = 0; k < 0x18; k++) snprintf(hx + 2 * k, 3, "%02x", now[k]);
        lg("Radio: UI entry %d after:  %s (rc %d)", i, hx, r);
        return;
    }
    lg("Radio: UI entry fd094486 not found: name entry skipped");
}
/* Name (RADIO-SYSTEM.md sec. 11-13, live-proven capture): the wheel only works with real game text objects. After the
   UI entry write, a one-shot capture cave (runs\radiosys\capture2.asm, 179 B at CAP_CAVE) is chained in front of the
   payload names cave: site 0x1F6B340 e93b050007909090 -> e9bb020007909090. When the wheel asks key 0xFD094486, the cave
   runs the original lookup and stores the object ptr (0xE805180), a hit count (0xE805188) and a copy (0xE805190).
   v2: the cave itself writes "Custom\0" into that object's string right away (same checks: vtable VA 0xA7B7D20, >= 7
   chars; counter 0xE80518C), so the first wheel view already reads "Custom". rc_fast (250 ms) then re-checks (or writes
   it if the cave did not) and puts the site back to the payload names jump. Other keys go to the names cave as before. */
#define CAP_CAVE  0xE802300u     /* own memory block (was 0x8F6B600) */
#define CAP_RES   0xE805180u
#define CAP_SITE  0x1F6B340u
static const char CAP_HEX[] = "81fe864409fd7405e9739576fa4883ec08e8900000004883c408ff05682e0000488905592e00004885c07479515231c9488b140850488d05542e0000488914085883c10883f93072e7488b1031c950488b040a52488d15652e00004889040a5a5883c10883f94072e5488d0db059bbfb483908752e488b50084885d2742531c9803c0a00741dffc183f90772f3c7024375737466c742046f6dc6420600ff05e92d00005a59c3554889e541574156e9958f76f3";
static const uint8_t CAP_SITE_PAY[8] = { 0xe9, 0x3b, 0x05, 0x00, 0x07, 0x90, 0x90, 0x90 };   /* payload names jump */
static const uint8_t CAP_SITE_NEW[8] = { 0xe9, 0xbb, 0x6f, 0x89, 0x0c, 0x90, 0x90, 0x90 };   /* site -> CAP_CAVE */
static int g_rc_cap;                          /* 0 off, 1 waiting for the wheel, 2 done */
static void rc_cap_install(void) {
    uint8_t site[8], cave[179], cur[179];
    hexb(CAP_HEX, cave, sizeof cave);
    if (phys_rw(g_base + CAP_SITE, site, 8, 0) || memcmp(site, CAP_SITE_PAY, 8)) { lg("Radio: names site is not the payload names jump: name capture skipped"); return; }
    if (phys_rw(g_base + CAP_CAVE, cur, sizeof cur, 0)) { lg("Radio: capture cave area unreadable: name capture skipped"); return; }
    for (size_t i = 0; i < sizeof cur; i++) if (cur[i] && cur[i] != cave[i]) { lg("Radio: capture cave area 0x%x not free: name capture skipped", CAP_CAVE); return; }
    static const uint8_t z[0x80];
    if (phys_rw(g_base + CAP_RES, (void *)z, sizeof z, 1) || phys_rw(g_base + CAP_CAVE, cave, sizeof cave, 1) ||
        phys_rw(g_base + CAP_SITE, (void *)CAP_SITE_NEW, 8, 1)) { lg("Radio: capture install write failed"); phys_rw(g_base + CAP_SITE, (void *)CAP_SITE_PAY, 8, 1); return; }
    g_rc_cap = 1;
    lg("Radio: name capture in (site 0x%x -> 0x%x): waiting for the wheel to ask key fd094486", CAP_SITE, CAP_CAVE);
}
static void rc_cap_poll(void) {
    if (g_rc_cap != 1) return;
    uint32_t hits = 0; uint64_t obj = 0;
    if (phys_rw(g_base + CAP_RES + 8, &hits, 4, 0) || !hits) return;
    phys_rw(g_base + CAP_RES, &obj, 8, 0);
    phys_rw(g_base + CAP_SITE, (void *)CAP_SITE_PAY, 8, 1);   /* site back to the payload names jump first */
    g_rc_cap = 2;
    uint64_t vt = 0, str = 0; char old[64] = {0};
    if (!obj || rc_rd(obj, &vt, 8) || rc_rd(obj + 8, &str, 8) || !str || rc_rd(str, old, sizeof old - 1)) {
        lg("Radio: name capture: object %llx unreadable (hits %u), site restored", (unsigned long long)obj, hits); return;
    }
    size_t n = strnlen(old, sizeof old - 1);
    lg("Radio: name capture: object %llx vtable %llx string %llx \"%s\" (hits %u), site restored", (unsigned long long)obj,
       (unsigned long long)vt, (unsigned long long)str, old, hits);
    if (vt != g_base + 0xA7B7D20u - 0x400000u) { lg("Radio: name capture: not the expected text class: not written"); return; }
    if (!strncmp(old, "Custom", 7)) { lg("Radio: name text already \"Custom\""); return; }
    if (n < 7) { lg("Radio: name text too short (%u): not written", (unsigned)n); return; }
    static const char nw[7] = { 'C', 'u', 's', 't', 'o', 'm', 0 };
    lg("Radio: name text -> \"Custom\" rc %d", rc_wr(str, nw, 7));
}
/* after "Custom station added" in custom.log: D1 + D5 */
static void rc_after_add(const char *part) {
    uint64_t obj = 0; rc_rd(g_base + 0xDCEC6C0u, &obj, 8);
    uint32_t tpl_hash = 0; const char *p = strstr(part, "name hash ");   /* "template list[i] .. (N bytes, name hash xxxxxxxx)" */
    if (p) tpl_hash = (uint32_t)strtoul(p + 10, NULL, 16);
    uint32_t m1 = 0xFFFFFFFFu, was = 0;
    phys_rw(g_base + RC_CLONE + 0x624, &was, 4, 0);
    int r = phys_rw(g_base + RC_CLONE + 0x624, &m1, 4, 1);
    lg("Radio: D1 clone +0x624 %08x -> ffffffff (no physical slot) rc %d", was, r);
    if (obj && tpl_hash) { rc_ui_entry(obj, tpl_hash); rc_cap_install(); }
    else lg("Radio: no radio object / template hash in custom.log: name entry skipped");
}
static int ri_wanted(void); static void ri_unlock(uint64_t obj);
static void rc_tick(void) {
    if (!radio_wanted()) return;
    {   /* every 30 s: the Custom radio guards (D4 random pick 0xE804F3C, next-skip 0xE804F50) */
        static int64_t next;
        if (now_ms() >= next) {
            uint32_t r = 0, n = 0;
            if (g_game && next && !phys_rw(g_base + 0xE804F3Cu, &r, 4, 0) && !phys_rw(g_base + 0xE804F50u, &n, 4, 0))
                lg("Radio: guards: random pick %u, next-skip %u", r, n);
            next = now_ms() + 30000;
        }
    }
    if (g_own_pending) return;               /* its caves live in the own memory block: made first */
    if (!g_own) { if (g_rc_state >= 0) { lg("Radio: own memory block not in the game: Custom radio off this game"); g_rc_state = -1; } return; }
    if (g_rc_state < 0) return;
    uint64_t obj = 0; uint32_t count = 0, wheel = 0; uint64_t ped = 0;
    rc_rd(g_base + 0xDCEC6C0u, &obj, 8);
    if (obj) { rc_rd(obj + 0x840, &count, 4); rc_rd(obj + 0x964, &wheel, 4); }
    if (g_rc_state == 2) {                   /* re-run when the radio list was rebuilt without Custom */
        static uint64_t list[256]; int found = 0;
        if (obj && count >= 1 && count <= 255 && !rc_rd(obj + 0x40, list, 8ull * count))
            for (uint32_t i = 0; i < count; i++) if (list[i] == g_base + RC_CLONE) { found = 1; break; }
        if (!found && obj && count == 141 && wheel == 22) { lg("Radio: radio list rebuilt without Custom: setting it up again"); g_rc_state = 0; g_rc_stable = 0; }
        return;
    }
    if (g_rc_state == 0) {                   /* wait: radio list built and stable for 10 s (read only) */
        {   /* hot swap: the payload attached to a game that already has Custom in its list -> no re-add */
            static uint64_t list[256]; int found = 0;
            if (obj && count >= 1 && count <= 255 && !rc_rd(obj + 0x40, list, 8ull * count))
                for (uint32_t i = 0; i < count; i++) if (list[i] == g_base + RC_CLONE) { found = 1; break; }
            if (found) {
                lg("Radio: Custom already in the station list (count %u, wheel %u): no add, name capture + player control", count, wheel);
                rc_ui_entry(obj, 0); rc_cap_install();
                g_rc_state = 2; g_rc_play = 0;
                return;
            }
        }
        rc_rd(g_base + 0xDCDBCB0u, &ped, 8);
        /* inject mode: a game where Custom (the hidden station) is already unlocked has 23 wheel stations */
        if (!obj || count != 141 || (wheel != 22 && !(wheel == 23 && ri_wanted())) || !ped || obj != g_rc_obj) { g_rc_obj = obj; g_rc_stable = 0; return; }
        if (++g_rc_stable < 10) return;
        if (!music_present()) { lg("Radio: no music, Custom station not added"); g_rc_state = -1; return; }
        if (ri_wanted()) { lg("Radio: radio list stable (141 / 22): inject mode, hidden station unlock (no clone)"); ri_unlock(obj); g_rc_state = 2; g_rc_play = 0; return; }
        lg("Radio: radio list stable (141 / 22): radiocustom add");
        g_rc_state = 1; rc_launch("add");
        return;
    }
    const char *part = rc_log_part();        /* state 1: add runs */
    if (strstr(part, "Custom station added")) { lg("Radio: add reports Custom added"); rc_after_add(part); g_rc_state = 2; g_rc_play = 0; }
    else if (strstr(part, "done rc ")) { lg("Radio: add ended without adding Custom (see custom.log): not set up this game"); g_rc_state = -1; }
    else if (now_ms() - g_rc_t > 180000) { lg("Radio: add gave no result in 180 s (see custom.log): not set up this game"); g_rc_state = -1; }
}
/* Radio combo (user 2026-12-01): while our music plays (D3 true), L3 + D-pad Right = next song, L3 + D-pad Left = previous
   song. Pad 0 = eboot + 0xE063630, held bits u32 +0x30: L3 0x200, Right 0x2000, Left 0x8000 (GYRO.md, console-verified).
   Polled every 50 ms by game_loop while playing; acts on the press edge. Read only. */
#define PAD0_HELD 0xE063660u
static uint32_t g_pad_last;
/* R2 / L2 with the radio wheel open on Custom = next / previous song (the wheel's own L1 / R1 change station). From
   lowbit's viradio (PR #122, live-checked there): pad held R2 0x2, L2 0x1; wheel open = byte 0xADB71AC bit 0x04 (radio /
   weapon wheel slow time; slow-motion abilities set it too) AND the game clock (u32 ms 0xAD9857C) running at 0.04..0.2 x
   real time (the wheel slows the game to 1/10); Custom highlighted = the radio is tuned to it (the wheel retunes while
   moving): [radio+0xF68] == Custom, radio on (+0x1008 == 1) with a playing emitter (+0xF90), game not paused
   (0xADB71AD == 0). Press edge only; R2 / L2 (gas / brake in cars) do nothing outside that. Game-audio Custom only. */
#define RVA_TIMEFLAGS 0xADB71ACu
#define RVA_GAME_MS   0xAD9857Cu
static uint64_t g_ri_st;                      /* the unlocked Custom station (radio inject, set in ri_unlock) */
/* vi-ytm 1.0.4: our music is audible somewhere: the inject cave's hit count (RI_ST +0x34, one per wave player call of our
   station) moved within the last 300 ms. The physical radios in the world play the station with the player's radio off
   (console 2026-12-04, their view open: radio +0xF68 / +0xF90 / +0x1008 all 0, the cave still fed). */
static int ri_audible(void) {
    static uint32_t last; static int64_t moved;
    uint32_t h = 0; int64_t now = now_ms();
    if (phys_rw(g_base + 0xE804E34u, &h, 4, 0)) return 0;   /* RI_ST + 0x34 (RI_ST is defined further down) */
    if (h != last) { last = h; moved = now; }
    return moved && now - moved <= 300;
}
static volatile int g_tt_view;                 /* vi-ytm 1.0.5: 1 radio wheel, 2 a physical radio's view (rc_pad) */
static int64_t g_slow_seen;                    /* vi-ytm 1.0.6: last time game time ran slowed (a wheel open, any station) */
static int wheel_on_custom(void) {
    static uint32_t ms0; static int64_t t0; static float rate = 1;
    uint32_t ms = 0; uint8_t tf[2] = {0}; int64_t now = now_ms();
    if (rc_rd(g_base + RVA_GAME_MS, &ms, 4) || rc_rd(g_base + RVA_TIMEFLAGS, tf, 2)) return 0;
    if (!t0 || now - t0 >= 250) { if (t0 && now > t0) rate = (float)(uint32_t)(ms - ms0) / (float)(now - t0); t0 = now; ms0 = ms; }
    if ((tf[0] & 0x04) && !tf[1] && rate < 0.2f) g_slow_seen = now;
    if (!g_ri_st || !(tf[0] & 0x04) || tf[1] || !(rate < 0.2f)) return 0;
    uint64_t ro = 0, cur = 0, em = 0; uint8_t on = 0;
    if (rc_rd(g_base + 0xDCEC6C0u, &ro, 8) || !ro || rc_rd(ro + 0xF68, &cur, 8) || rc_rd(ro + 0xF90, &em, 8) || rc_rd(ro + 0x1008, &on, 1)) return 0;
    if (cur == g_ri_st && on == 1 && em && rate > 0.04f) return 1;   /* the radio wheel on Custom */
    return on != 1 && !cur && ri_audible() ? 2 : 0;   /* vi-ytm: a physical radio's view on our station (time held, player radio off) */
}
static void rc_pad(void) {
    if (!g_game || g_rc_state != 2 || !g_rc_play) { g_pad_last = 0; return; }
    uint32_t h = 0;
    if (rc_rd(g_base + PAD0_HELD, &h, 4)) return;
    /* vi-ytm, console 2026-12-04: the driving shortcut L3 + D-pad right / left is gone. The game crashed (CE-108255-1)
       within 30 s of an L3 + Right skip while driving: the game reacts to L3 and the D-pad itself while our audio is cut
       and switched. Songs change with L2 / R2 on the open wheel (below) or from the web page. */
    /* R2 0x2 / L2 0x1 (console-measured: held words 0x8002 / 0x8001 with the wheel open).
       Issue #146 (R2 needed 2-3 presses): wheel_on_custom() measures the game clock rate over the time since its last
       call, and it was only called on a press -> the first press averaged over normal-speed gameplay (rate ~1 = "wheel not
       open") and was dropped; the next press 250 ms later worked. Now it runs every poll (rate always fresh) and a press
       counts if the wheel was open on Custom within the last 300 ms. How a press counts (tap or hold): below. */
    static int view; static int64_t wheel_seen;
    int64_t now = now_ms();
    int w = wheel_on_custom();
    if (w) { wheel_seen = now; view = w; g_tt_view = w; }
    /* vi-ytm 1.0.5, issue #10 (console 2026-12-05, pad logged at every skip): the weapon wheel slows time like the radio
       wheel and leaves our station tuned, so L2 / R2 for weapons in one slot (L1 held, 0x4) changed songs; so did R2 for
       gas in the radio wheel's closing animation, and the trunk's weapon menu (L1 held, the physical radio case). The radio
       wheel is held open with D-pad left (0x8000, held at every real skip): there a press counts only with left held. A
       physical radio's view: never with L1 held. Decided while the trigger is down, kept for a quick tap's release. */
    int grip = view == 1 ? (h & 0x8000) != 0 : !(h & 0x4);
    uint32_t t = h & 3;
    /* vi-ytm 1.0.6 (console 2026-12-10: holding R2 for the next station first skipped 3 songs): a press is decided when
       it ends. Let go within 0.7 s = a tap ("wnext" / "wprev": the song); kept down 0.7 s = the next / previous GTA
       station ("snext" / "sprev", the payload ignores it on other playlists), once per press, and no song skip.
       The trigger's analog flicker (up for a few polls while held: it gave prev + next pairs, and the 3 skips) does not
       end a press: it ends after 120 ms up. */
    static uint32_t press_t; static int press_ok, held_fired; static int64_t press_at, up_at, hold_at;
    if (t == 1 || t == 2) {
        if (!press_at || t != press_t) { press_at = now; press_t = t; press_ok = grip; held_fired = 0; hold_at = now + 700; }
        else press_ok = press_ok && grip;
        up_at = 0;
        if (!held_fired && press_ok && now >= hold_at && wheel_seen && now - wheel_seen <= 300) {   /* once per press (console 2026-12-10: repeating ran through the stations) */
            player_cmd(t == 2 ? "snext" : "sprev"); held_fired = 1;
            lg("Radio: wheel open on Custom: %s held: %s station", t == 2 ? "R2" : "L2", t == 2 ? "next" : "previous");
        }
    } else if (press_at) {
        if (!up_at) up_at = now;
        if (now - up_at >= 120) {
            /* vi-ytm, console 2026-12-04: the game crashed (heap corruption in its own malloc, CE-108255-1) when our audio
               switched within a moment of an R2 press on the open wheel; R2 alone or a switch alone (web / API, wheel
               open) never did. "wnext" / "wprev": the player shows the new song's name at once and switches the audio
               only after 0.5 s without presses, never at the press. */
            if (!held_fired && press_ok && wheel_seen && now - wheel_seen <= 450) {
                int r2 = press_t == 2;
                player_cmd(r2 ? "wnext" : "wprev");
                lg("Radio: wheel open on Custom: %s: %s song", r2 ? "R2" : "L2", r2 ? "next" : "previous");
            }
            press_at = 0; up_at = 0;
        }
    }
    /* vi-ytm 1.0.4: Square (0x80, the pad's bit order: L2 R2 L1 R1 Triangle Circle Cross Square ... L3 0x200 ... Left
       0x8000) on the open wheel turns shuffle on / off; one toggle per press (was Triangle 0x10: user's choice) */
    /* vi-ytm 1.0.6: a short press (let go within 600 ms) turns shuffle on / off when released; held 800 ms it is Like
       (the song goes to the account's Liked Music, a notification says so) and nothing else. */
    static int64_t sq_lock, sq_down; static int sq_armed, sq_liked;
    if ((h & 0x80) && !(g_pad_last & 0x80)) {
        sq_armed = grip && now >= sq_lock && wheel_seen && now - wheel_seen <= 300; sq_down = now; sq_liked = 0;
    } else if ((h & 0x80) && sq_armed && !sq_liked && now - sq_down >= 800) {
        player_cmd("like"); sq_liked = 1; sq_lock = now + 400;
        lg("Radio: wheel open on Custom: Square held: like");
    } else if (!(h & 0x80) && (g_pad_last & 0x80)) {
        if (sq_armed && !sq_liked && now - sq_down < 600) {
            player_cmd("shuf"); sq_lock = now + 400;
            lg("Radio: wheel open on Custom: Square: shuffle on / off");
        }
        sq_armed = 0;
    }
    /* vi-ytm 1.0.5: Triangle (0x10) on the radio wheel steps our volume low -> medium -> high, like the game's own volume
       option on the physical radios. Not on a physical radio's view: there the game's Triangle already sets its volume. */
    static int64_t tri_lock;
    if ((h & 0x10) && !(g_pad_last & 0x10) && view == 1 && grip && now >= tri_lock && wheel_seen && now - wheel_seen <= 300) {
        player_cmd("vstep"); tri_lock = now + 300;
        lg("Radio: wheel open on Custom: Triangle: volume step");
    }
    g_pad_last = h;
}
/* Radio inject (RADIO-INJECT.md), default when Custom radio is on (tv.txt = old TV path): our songs through the game's own wave
   player. Cave runs/radioinject/ri.c (591 B at RI_CAVE) = slot 0 of the wave player vtable (RVA 0xA395598, original
   GenerateFrame 0x6049F0). State bss 0xE804E00 (struct RS in ri.c): +0 game malloc, +0x18 target station sound id,
   +0x20 gain, +0x2C "IRAD". The player (vi-radio.elf, inject mode) fills the ring the cave allocates.
   T1 (console-proven 2026-12-01): any car station. T2: Custom = the real hidden station 0xFD094486 ("Thrillbilly", list
   index 40) unlocked onto the wheel (asset +0x1 flags &= ~0x30, asset +0xC order = last, radio +0x978 = 1 list changed);
   target = its sound id (station +0x8, 52 live). No radiocustom clone in this mode. */
#include "ri_cave.h"
#define RI_CAVE  0xE802800u     /* own memory block (was 0x8F6B9A0) */
#define RI_ST    0xE804E00u
#define RI_VT    0xA395598u
#define RI_GENF  0x6049F0u
#define RI_MAGIC 0x44415249u
static int g_ri;                              /* 0 not yet, 1 installed, -1 off / failed (this game) */
static uint64_t g_ri_malloc;
static uint32_t g_ri_target = 0xFFFF;
static uint64_t g_ri_st;                      /* the unlocked hidden station (T2) */
static uint64_t g_ri_iconkey;                 /* Custom's wheel icon key (the donor's), 0 = none */
#define RI_HASH 0xFD094486u
#define RI_ICON_DONOR 0x914C61B6u                 /* the first-choice icon donor (lowbit); it can be on the wheel, any other off-wheel row is used then */
static int ri_wanted(void) { return access(RADIO_DIR "/tv.txt", F_OK) != 0; }   /* default; tv.txt = old ShellUI TV path */
/* T2: unlock the hidden station onto the wheel; UI entry icon key from an off-wheel donor row (or its own), name via the capture ("Custom") */
static void ri_unlock(uint64_t obj) {
    static uint64_t list[256]; uint32_t count = 0, wheel = 0;
    rc_rd(obj + 0x840, &count, 4); rc_rd(obj + 0x964, &wheel, 4);
    if (!count || count > 256 || rc_rd(obj + 0x40, list, 8ull * count)) { lg("Radio inject: station list unreadable"); return; }
    uint32_t maxo = 0; uint64_t st = 0, as = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint64_t a = 0; uint32_t h = 0, o = 0;
        if (!list[i] || rc_rd(list[i] + 0x368, &a, 8) || !a || rc_rd(a + 8, &h, 4)) continue;
        if (i < wheel && h != RI_HASH && !rc_rd(a + 0xC, &o, 4) && o > maxo && o < 1000000) maxo = o;
        if (h == RI_HASH) { st = list[i]; as = a; lg("Radio inject: hidden station %08x at index %u (%s), station %llx asset %llx", h, i,
                                                     i < wheel ? "on the wheel" : "hidden", (unsigned long long)st, (unsigned long long)as); }
    }
    if (!st) { lg("Radio inject: station %08x not in the list", RI_HASH); return; }
    uint32_t fl = 0, ord = 0; rc_rd(as + 1, &fl, 4); rc_rd(as + 0xC, &ord, 4);
    uint32_t nfl = fl & ~0x30u, nord = maxo + 1000; uint8_t one = 1;
    int r = 0;
    if (nfl != fl) r |= rc_wr(as + 1, &nfl, 4);
    if (ord <= maxo) r |= rc_wr(as + 0xC, &nord, 4); else nord = ord;
    r |= rc_wr(obj + 0x978, &one, 1);
    lg("Radio inject: unlock flags %08x -> %08x, order %u -> %u (wheel max %u), list changed rc %d", fl, nfl, ord, nord, maxo, r);
    g_ri_st = st;
    /* UI entry of the station ([obj+8], 0x18 B {hash, text key, u64 icon keys, ..}): icon key +8 = a donor station's, one
       that is not on the wheel itself so its art stays its own (RI_ICON_DONOR is the first choice; console 2026-12-11: it
       can itself be on the wheel, so any other off-wheel row is used too). No donor row: the station's own key stays
       (never 0: an empty box can never be followed). Idea from lowbit's viradio (PR #122). */
    uint32_t onw[64]; int nonw = 0;                  /* the wheel's own station hashes: a donor must be off the wheel */
    for (uint32_t i = 0; i < wheel && i < count && nonw < 64; i++) {
        uint64_t a = 0; uint32_t h = 0;
        if (list[i] && !rc_rd(list[i] + 0x368, &a, 8) && a && !rc_rd(a + 8, &h, 4) && h) onw[nonw++] = h;
    }
    uint64_t tab = 0; uint16_t cnt = 0; int ci = -1; uint64_t dk = 0; uint32_t dh = 0;
    rc_rd(obj + 0x8, &tab, 8); rc_rd(obj + 0x10, &cnt, 2);
    for (int i = 0; tab && i < cnt && i < 64; i++) {
        uint32_t h = 0; uint64_t k = 0;
        if (rc_rd(tab + (uint64_t)i * 0x18, &h, 4)) continue;
        if (h == RI_HASH) { ci = i; continue; }
        if (!h || rc_rd(tab + (uint64_t)i * 0x18 + 8, &k, 8) || !k) continue;
        int on_wheel = 0; for (int j = 0; j < nonw; j++) if (onw[j] == h) { on_wheel = 1; break; }
        if (on_wheel) continue;
        if (!dk || h == RI_ICON_DONOR) { dk = k; dh = h; }   /* the first off-wheel row; RI_ICON_DONOR still wins over it */
    }
    if (ci >= 0) {
        uint64_t ik = 0; rc_rd(tab + (uint64_t)ci * 0x18 + 8, &ik, 8);
        if (!dk && ik) dk = ik;
        g_ri_iconkey = dk;
        int wr = ik != dk ? rc_wr(tab + (uint64_t)ci * 0x18 + 8, &dk, 8) : 0;
        if (dh) lg("Radio inject: UI entry %d icon key %llx -> %llx (donor %08x) rc %d", ci, (unsigned long long)ik, (unsigned long long)dk, dh, wr);
        else {
            lg("Radio inject: UI entry %d icon key %llx kept (no off-wheel donor) rc %d", ci, (unsigned long long)ik, wr);
            for (int i = 0; tab && i < cnt && i < 64; i++) {   /* what the table holds, for a donor by hand */
                uint32_t h = 0; uint64_t k = 0;
                if (rc_rd(tab + (uint64_t)i * 0x18, &h, 4) || rc_rd(tab + (uint64_t)i * 0x18 + 8, &k, 8)) continue;
                int on_wheel = 0; for (int j = 0; j < nonw; j++) if (onw[j] == h) { on_wheel = 1; break; }
                lg("Radio inject: UI row %d: station %08x icon key %llx%s", i, h, (unsigned long long)k, on_wheel ? " (on the wheel)" : "");
            }
        }
    }
    rc_cap_install();                                         /* name text of 0xFD094486 -> "Custom" when the wheel asks */
}
static int ri_state_write(void) {             /* fields the payload owns; ring / positions stay */
    uint32_t ver = 0; phys_rw(g_base + RI_ST + 0x2C, &ver, 4, 0);
    if (ver != RI_MAGIC) { static const uint8_t z[0x80]; if (phys_rw(g_base + RI_ST, (void *)z, sizeof z, 1)) return -1; }
    float gn = 1.0f / 32768.0f; uint32_t m = RI_MAGIC;
    return phys_rw(g_base + RI_ST, &g_ri_malloc, 8, 1) | phys_rw(g_base + RI_ST + 0x18, &g_ri_target, 4, 1) |
           (ver != RI_MAGIC ? phys_rw(g_base + RI_ST + 0x20, &gn, 4, 1) : 0) | phys_rw(g_base + RI_ST + 0x2C, &m, 4, 1);
}
static void ri_install(void) {
    if (!ri_wanted()) { g_ri = -1; return; }
    static const char *const libs[] = { "libSceLibcInternal.sprx", "libc.prx", "libSceLibcInternal.prx" };
    uint32_t h = 0; intptr_t m = 0; const char *lib = "";
    for (int i = 0; i < 3 && !m; i++) if (!kernel_dynlib_handle(g_pid, libs[i], &h) && h) { m = kernel_dynlib_dlsym(g_pid, h, "malloc"); lib = libs[i]; }
    if (!m) { lg("Radio inject: malloc not found in the game: off"); g_ri = -1; return; }
    g_ri_malloc = (uint64_t)m;
    uint64_t slot = 0, cave_va = g_base + RI_CAVE;
    if (phys_rw(g_base + RI_VT, &slot, 8, 0) || (slot != g_base + RI_GENF && slot != cave_va)) {
        lg("Radio inject: wave player slot reads %llx (want %llx): other game build, off", (unsigned long long)slot,
           (unsigned long long)(g_base + RI_GENF)); g_ri = -1; return;
    }
    static uint8_t cave[RI_CAVE_LEN], cur[RI_CAVE_LEN];
    hexb(RI_CAVE_HEX, cave, RI_CAVE_LEN);
    if (phys_rw(g_base + RI_CAVE, cur, RI_CAVE_LEN, 0)) { lg("Radio inject: cave area unreadable: off"); g_ri = -1; return; }
    if (memcmp(cur, cave, RI_CAVE_LEN)) {
        int used = 0; for (int i = 0; i < RI_CAVE_LEN; i++) if (cur[i]) used = 1;
        if (used && slot == cave_va) {
            /* vi-ytm: an older cave of an earlier payload (the own block is ours): the slot goes back to the game's own
               GenerateFrame, 0.2 s for calls already inside the old code, then the new code and the slot again */
            uint64_t genf = g_base + RI_GENF;
            if (phys_rw(g_base + RI_VT, &genf, 8, 1)) { lg("Radio inject: wave player slot write failed: off"); g_ri = -1; return; }
            slot = genf; usleep(200000);
            lg("Radio inject: older cave in the game: replaced");
        } else if (used) { lg("Radio inject: cave area 0x%x not free: off", RI_CAVE); g_ri = -1; return; }
        if (phys_rw(g_base + RI_CAVE, cave, RI_CAVE_LEN, 1) || phys_rw(g_base + RI_CAVE, cur, RI_CAVE_LEN, 0) || memcmp(cur, cave, RI_CAVE_LEN)) {
            lg("Radio inject: cave write failed: off"); g_ri = -1; return;
        }
    }
    if (ri_state_write()) { lg("Radio inject: state write failed: off"); g_ri = -1; return; }
    if (slot != cave_va && (phys_rw(g_base + RI_VT, &cave_va, 8, 1) || phys_rw(g_base + RI_VT, &slot, 8, 0) || slot != cave_va)) {
        lg("Radio inject: wave player slot write failed: off"); g_ri = -1; return;
    }
    g_ri = 1;
    lg("Radio inject: on (music through the game's own radio): malloc %llx (%s), cave %llx in wave player slot %llx",
       (unsigned long long)m, lib, (unsigned long long)cave_va, (unsigned long long)(g_base + RI_VT));
}
/* No song line under Custom (as in 1.9; user 2026-12-01: our song name is parked, RADIO-INJECT.md sec. 5). The game's
   "current track of a station" 0x1B482B0 answers NULL (no track) for Custom: 20-byte cave RI_BLANK compares rdi with the
   unlocked station pointer (bss RI_BLANK_ST, written here) and otherwise chains to the notrack cave 0xE802170
   (Custom radio group: site 0x1B482B0 -> 0xE802170). All 19 callers handle NULL. */
#define RI_BLANK    0xE802400u     /* own memory block (was 0x8F6AFE0) */
#define RI_BLANK_ST 0xE804E78u
#define NOTRACK_SITE 0x1B482B0u
/* v2 (37 B, runs/radiomulti/blank2/blank2.asm): also NULL for the live label hop station (own RI_BLANK_HOP, 0 = none), so
   the hop never shows that station's own song title under Custom (flicker, console 2026-12-03) */
#define RI_BLANK_HOP 0xE802438u
static const uint8_t RI_BLANK_CODE[37] = { 0x48, 0x8b, 0x05, 0x71, 0x2a, 0x00, 0x00, 0x48, 0x39, 0xc7, 0x74, 0x11, 0x48, 0x8b, 0x05, 0x25, 0x00, 0x00, 0x00, 0x48, 0x85, 0xc0, 0x74, 0x08, 0x48, 0x39, 0xc7, 0x75, 0x03, 0x31, 0xc0, 0xc3, 0xe9, 0x4b, 0xfd, 0xff, 0xff };
static const uint8_t NOTRACK_JMP[7] = { 0xe9, 0xbb, 0x9e, 0xcb, 0x0c, 0x90, 0x90 };   /* Custom radio group: site -> notrack cave 0xE802170 */
static const uint8_t RI_BLANK_JMP[7] = { 0xe9, 0x4b, 0xa1, 0xcb, 0x0c, 0x90, 0x90 };  /* site -> RI_BLANK */
static int g_ri_blank;                        /* 0 not yet, 1 in, -1 off */
static void ri_song(void) {
    if (!g_ri_st) return;
    uint64_t cur = 0;
    uint64_t none = 0;                             /* vi-ytm 1.0.4: our station's track stays visible to the game (ri_tt) */
    if (!phys_rw(g_base + RI_BLANK_ST, &cur, 8, 0) && cur != none) phys_rw(g_base + RI_BLANK_ST, &none, 8, 1);
    if (g_ri_blank) return;
    g_ri_blank = -1;
    uint8_t site[7], c[sizeof RI_BLANK_CODE];
    if (phys_rw(g_base + NOTRACK_SITE, site, 7, 0)) return;
    if (!memcmp(site, RI_BLANK_JMP, 7)) { g_ri_blank = 1; return; }
    if (memcmp(site, NOTRACK_JMP, 7)) { lg("Radio inject: track site is not the Custom radio jump: song line not blanked"); return; }
    if (phys_rw(g_base + RI_BLANK, c, sizeof c, 0)) return;
    if (memcmp(c, RI_BLANK_CODE, sizeof c)) {
        for (size_t i = 0; i < sizeof c; i++) if (c[i]) { lg("Radio inject: blank cave area not free: song line not blanked"); return; }
        if (phys_rw(g_base + RI_BLANK, (void *)RI_BLANK_CODE, sizeof c, 1) || phys_rw(g_base + RI_BLANK, c, sizeof c, 0) ||
            memcmp(c, RI_BLANK_CODE, sizeof c)) { lg("Radio inject: blank cave write failed"); return; }
    }
    if (phys_rw(g_base + NOTRACK_SITE, (void *)RI_BLANK_JMP, 7, 1)) { lg("Radio inject: track site write failed"); return; }
    g_ri_blank = 1;
    lg("Radio inject: no song line under Custom (site 0x%x -> 0x%x, station %llx)", NOTRACK_SITE, RI_BLANK, (unsigned long long)g_ri_st);
}
/* Song in the wheel label (idea and method from lowbit's viradio, PR #122, adapted to the game-audio Custom radio):
   Custom's name on the wheel is the game text object of key 0xFD094486 ({vtable VA 0xA7B7D20, char*}, captured by
   rc_cap_install / rc_cap_poll at CAP_RES). Its string pointer goes to one of two buffers of ours in free bss, used in
   turn so the game never reads a half-written text: "Custom~n~<song>" while the radio is on (~n~ = the game's line
   break), "Custom" when off. The song name is the staging text vi-radio.elf writes (0xE804CC0). The wheel builds the
   label when its selection changes, so a new song shows the next time the wheel moves onto Custom.
   First wheel view: the object has been at VA 0x80616726D10 on every launch (lowbit); while the capture waits, it is
   checked (class + the rest of "Thrillbilly Mud Club Radio") and filled into the capture slot, so rc_cap_poll finishes
   before anyone opens the wheel. Not that object: the capture waits for the wheel as before. */
#define STATION_NAME "YT Music"                  /* vi-ytm: wheel name of the station */
#define RI_STG     0xE804CC0u                    /* song name, written by vi-radio.elf */
#define RI_ART     0xE805400u                    /* vi-ytm: artist name, written by the player (0x100) */
#define RI_STN     0xE805500u                    /* vi-ytm: station name = the playlist's title (0x100); empty = STATION_NAME */
#define RI_LBL_A   0xE805600u                    /* vi-ytm: was 0xE804D80 / 0xE804E80 (0x80 each): too short for 4 lines */
#define RI_LBL_B   0xE805800u
#define RI_LBL_N   0x200u
#define RI_LBL_OBJ 0x80616726D10ull
static uint64_t g_lbl_obj, g_lbl_orig; static char g_lbl_last[RI_LBL_N]; static int g_lbl_pre, g_lbl_on;
static int g_tt_ok;                              /* vi-ytm 1.0.4: the song lines are the game's own (ri_tt): seen once in this
                                                    game and the hidden station's track has a text id */
static int g_lv_req; static int64_t g_lv_req_t; static char g_lv_prev[RI_LBL_N];   /* live label: the text changed (lv_tick) */
static void lbl_cut(char *s, size_t max) {        /* at most max bytes, never inside a UTF-8 character; no '~' (game codes) */
    for (char *p = s; *p; p++) if (*p == '~') *p = '-';
    size_t n = strlen(s);
    if (n <= max) return;
    n = max; while (n && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
    s[n] = 0;
}
static void lbl_text(char *t); static int ri_label_obj(const char *t); static void lbl_pending(const char *t);
static void ri_label(void) {
    if (g_rc_cap == 1 && !g_lbl_pre) {             /* first view: fill the capture slot ourselves (lowbit) */
        uint32_t hits = 0; uint64_t vt = 0, str = 0; char tail[20] = {0};
        g_lbl_pre = -1;
        if (!phys_rw(g_base + CAP_RES + 8, &hits, 4, 0) && !hits && !rc_rd(RI_LBL_OBJ, &vt, 8) && vt == g_base + 0xA7B7D20u - 0x400000u &&
            !rc_rd(RI_LBL_OBJ + 8, &str, 8) && str && !rc_rd(str + 7, tail, 19) && !memcmp(tail, "illy Mud Club Radio", 19)) {
            uint64_t o = RI_LBL_OBJ; uint32_t one = 1;
            if (!phys_rw(g_base + CAP_RES, &o, 8, 1) && !phys_rw(g_base + CAP_RES + 8, &one, 4, 1)) { g_lbl_pre = 1; lg("Radio inject: name object %llx filled in before the first wheel view", (unsigned long long)o); }
        } else lg("Radio inject: name object not at %llx this time: the capture waits for the wheel", (unsigned long long)RI_LBL_OBJ);
    }
    char t[RI_LBL_N];
    lbl_text(t);
    if (!ri_label_obj(t)) lbl_pending(t);
}
static void lbl_text(char *t) {
    /* radio on (any station, like the game's stations) held 0.5 s, and a song name from the player */
    uint64_t ro = 0; uint8_t on = 0; char song[128] = {0};
    rc_rd(g_base + 0xDCEC6C0u, &ro, 8); if (ro) rc_rd(ro + 0x1008, &on, 1);
    static int seen; static int64_t seen_t;
    if (on != seen) { seen = on; seen_t = now_ms(); }
    if (now_ms() - seen_t >= 500) g_lbl_on = seen == 1;
    if (!g_lbl_on && ri_audible()) g_lbl_on = 1;  /* vi-ytm: a physical radio playing our station (player radio off) */
    char art[96] = {0}, stn[96] = {0};
    phys_rw(g_base + RI_STN, stn, sizeof stn - 1, 0);
    lbl_cut(stn, 60); if (!stn[0]) snprintf(stn, sizeof stn, STATION_NAME);
    phys_rw(g_base + RI_STG, song, sizeof song - 1, 0);
    phys_rw(g_base + RI_ART, art, sizeof art - 1, 0);
    if (g_tt_ok) snprintf(t, RI_LBL_N, "%s", stn);  /* vi-ytm 1.0.4: song and artist are the game's own lines (ri_tt) */
    else if (g_lbl_on && song[0]) {                /* vi-ytm: laid out like the game's skippable stations (Worldwide FM):
                                                      L2 -- change song -- R2 / station / song / artist */
        lbl_cut(song, 90); lbl_cut(art, 90);
        snprintf(t, RI_LBL_N, "%s~n~%s%s%s~n~~INPUT_SCRIPT_LT~   %s   ~INPUT_SCRIPT_RT~",
                 stn, song, art[0] ? "~n~" : "", art, L("Cambiar canci\xc3\xb3n", "Change song"));   /* lang.h (radio_game.c) */
    } else snprintf(t, RI_LBL_N, "%s", stn);
}
/* vi-ytm 1.0.4: the names hook puts the u64 at these slots in the text object as soon as the game looks the text up, so
   the very first wheel view already shows our text (console 2026-12-04: the hidden station's own name showed on the
   first visit, until the loop swapped it). 0 = leave the game's text. */
#define LBL_PTR 0xE805A30u                       /* station name */
#define TT_PTRS 0xE805A20u                       /* song, artist */
static void hook_ptr(uint32_t slot, uint64_t p) { uint64_t cur = 1; if (!phys_rw(g_base + slot, &cur, 8, 0) && cur != p) phys_rw(g_base + slot, &p, 8, 1); }
/* no object of ours to write yet: the text in the buffer the hook does not point at, then the hook's pointer to it */
static void buf_pending(uint32_t slot, uint64_t a, uint64_t b, const char *t, char *last, size_t n) {
    uint64_t cur = 0, buf; char now[RI_LBL_N]; size_t l = strlen(t) + 1;
    if (phys_rw(g_base + slot, &cur, 8, 0)) return;
    if ((cur == a || cur == b) && !strcmp(last, t) && !rc_rd(cur, now, l) && !memcmp(now, t, l)) return;
    buf = cur == a ? b : a;
    if (phys_rw(buf, (void *)t, l, 1)) return;
    hook_ptr(slot, buf); snprintf(last, n, "%s", t);
}
static char g_lbl_pend[RI_LBL_N];
static void lbl_pending(const char *t) { buf_pending(LBL_PTR, g_base + RI_LBL_A, g_base + RI_LBL_B, t, g_lbl_pend, sizeof g_lbl_pend); }
static int ri_label_obj(const char *t) {
    if (g_rc_cap != 2) return 0;
    uint64_t obj = 0, vt = 0, str = 0, a = g_base + RI_LBL_A, b = g_base + RI_LBL_B;
    if (phys_rw(g_base + CAP_RES, &obj, 8, 0) || !obj || rc_rd(obj, &vt, 8) || vt != g_base + 0xA7B7D20u - 0x400000u || rc_rd(obj + 8, &str, 8) || !str) return 0;
    int mine = str == a || str == b;
    if (obj != g_lbl_obj) { g_lbl_obj = obj; g_lbl_orig = 0; g_lbl_last[0] = 0; }
    if (mine && !g_lbl_orig) g_lbl_orig = 1;          /* already ours (an earlier payload): later strings must be Custom's by text */
    if (!mine) {
        /* vi-ytm (console 2026-12-04, names swapped): the game may hand the captured text object to ANOTHER station's
           label (it gets that station's string). Taken over only while its string is the hidden station's own name
           (the one the capture found, or its text), never another station's: that one keeps its name. */
        char cur[128] = {0};
        rc_rd(str, cur, sizeof cur - 1);
        /* first sighting after the capture = Custom's (the capture cave records the object at Custom's own name lookup) */
        int custom = !g_lbl_orig || str == g_lbl_orig || strstr(cur, "Mud Club Radio");
        if (!custom) {
            static uint64_t told;
            if (told != str) { told = str; lg("Radio inject: label object %llx now holds another station's text (\"%.40s\"): left alone", (unsigned long long)obj, cur); }
            g_lbl_last[0] = 0; return 0;
        }
        g_lbl_orig = str; g_lbl_last[0] = 0; lg("Radio inject: wheel label object %llx (string %llx)", (unsigned long long)obj, (unsigned long long)str);
    }
    char now[RI_LBL_N];
    size_t l = strlen(g_lbl_last) + 1;                 /* the bss clear or the capture cave wrote over our text: again */
    if (mine && g_lbl_last[0] && (rc_rd(str, now, l) || memcmp(now, g_lbl_last, l))) g_lbl_last[0] = 0;
    if (!strcmp(t, g_lbl_last)) { if (mine) hook_ptr(LBL_PTR, str); return 1; }
    uint64_t buf = str == a ? b : a;
    if (phys_rw(buf, (void *)t, strlen(t) + 1, 1) || rc_wr(obj + 8, &buf, 8)) { lg("Radio inject: wheel label write failed"); return 0; }
    strcpy(g_lbl_last, t); hook_ptr(LBL_PTR, buf); snprintf(g_lbl_pend, sizeof g_lbl_pend, "%s", t);
    if (mine) phys_rw(str, (void *)t, strlen(t) + 1, 1);      /* the old buffer too: a view still holding the old pointer shows the
                                                          new song, not the previous one (flicker, console 2026-12-03) */
    lg("Radio inject: wheel label \"%s\"", t);
    if (g_lv_prev[0] && strcmp(t, g_lv_prev)) { g_lv_req = 1; g_lv_req_t = now_ms(); }   /* a new text (not a rewrite): live label */
    snprintf(g_lv_prev, sizeof g_lv_prev, "%s", t);
    return 1;
}
/* vi-ytm 1.0.4: song and artist as the game's own lines under the station name, in its small font.
   The wheel script shows a station's song as the texts "<id>S" and "<id>A" (keys = joaat, lower case), <id> being the
   text id of the station's current track at the play position: list {u32 ms, u32 id} at track +0xC0, count +0xBC
   (console 2026-12-04: AfroBank 1062, WKTT 3102, Worldwide FM a mix of 41). The hidden station's own track has one
   (5007 on that console). Its keys go to TT_KEYS, the names hook records the real text objects of those keys (TT_OBJS)
   and their string pointers go to our song / artist buffers, two per line used in turn as ri_label does. The station's
   current track is no longer blanked for this (ri_song): the getter answers for it as for any game station. */
#define TT_KEYS 0xE805A00u                       /* u32 song, artist, song (our id), artist (our id) keys (payload; the hook compares) */
#define TT_OBJS 0xE805A10u                       /* u64 song object, u64 artist object (hook) */
#define TT_BUF  0xE805A40u                       /* song A, song B, artist A, artist B: 0x100 each */
#define TT_N    0x100u
#define TT_ALT  987654u                          /* our text id: no game text has it; the hook answers it with our objects */
static volatile int g_tt_shuffle;               /* vi-ytm: shuffle on / off, shown under the artist (main.cpp sets it) */
static volatile int g_tt_vol = 100;             /* vi-ytm 1.0.5: our volume 0..200 (main.cpp sets it), shown as low / medium / high */
static uint32_t g_tt_keys[4], g_tt_base; static char g_tt_last[2][TT_N], g_tt_pend[2][TT_N]; static uint64_t g_tt_objv[2], g_tt_entry;
static uint32_t tt_joaat(const char *s) {
    uint32_t h = 0;
    for (; *s; s++) { unsigned char c = (unsigned char)*s; if (c >= 'A' && c <= 'Z') c += 32; h += c; h += h << 10; h ^= h >> 6; }
    h += h << 3; h ^= h >> 11; h += h << 15; return h;
}
static uint64_t tt_entry(void) {                 /* the text id of the hidden station's current track (address), as the getter
                                                    0x1B482B0 picks the track (no lock: reads only) */
    uint32_t n = 0, cnt = 0; uint64_t arr = 0, list = 0;
    if (!g_ri_st || rc_rd(g_ri_st + 0x14, &n, 4) || rc_rd(g_ri_st + 0x18, &arr, 8) || !arr || n > 64) return 0;
    for (uint32_t k = n; k > 0; k--) {
        uint64_t e = 0; uint32_t f90 = 0, s54 = 0;
        if (rc_rd(arr + 8ull * (k - 1), &e, 8) || !e || rc_rd(e + 0x90, &f90, 4) || rc_rd(e + 0x54, &s54, 4)) continue;
        if ((f90 & 0x1f) != 1 || s54 < 2 || s54 > 5) continue;
        if (!rc_rd(e + 0xbc, &cnt, 4) && cnt && cnt < 4096 && !rc_rd(e + 0xc0, &list, 8) && list) return list + 4;
        return 0;
    }
    return 0;
}
static void tt_keys_of(uint32_t id, uint32_t k[2]) {
    char b[16]; k[0] = k[1] = 0; if (!id || id >= 1000000) return;
    snprintf(b, sizeof b, "%uS", id); k[0] = tt_joaat(b); snprintf(b, sizeof b, "%uA", id); k[1] = tt_joaat(b);
}
static void ri_tt(void) {
    uint64_t ent = tt_entry(); uint32_t id = 0, keys[4] = {0, 0, 0, 0};
    if (ent && rc_rd(ent, &id, 4)) ent = 0;
    if (ent != g_tt_entry) {                       /* another track: the last one's id back as the game had it */
        uint32_t v = 0;
        if (g_tt_entry && g_tt_base && !rc_rd(g_tt_entry, &v, 4) && v == TT_ALT) rc_wr(g_tt_entry, &g_tt_base, 4);
        g_tt_entry = ent; g_tt_base = ent && id != TT_ALT ? id : 0;
    }
    if (g_tt_base) { tt_keys_of(g_tt_base, keys); tt_keys_of(TT_ALT, keys + 2); }
    uint32_t cur[4] = {0, 0, 0, 0};
    if (phys_rw(g_base + TT_KEYS, cur, 16, 0)) return;
    if (memcmp(cur, keys, 16) || memcmp(g_tt_keys, keys, 16)) {   /* a new track (or the bss clear): new keys, objects again */
        uint64_t z[2] = {0, 0};
        phys_rw(g_base + TT_KEYS, keys, 16, 1); phys_rw(g_base + TT_OBJS, z, 16, 1);
        memcpy(g_tt_keys, keys, 16); g_tt_objv[0] = g_tt_objv[1] = 0; g_tt_last[0][0] = g_tt_last[1][0] = 0;   /* g_tt_ok stays: the
                                                    next wheel view takes the new track's objects (no full label meanwhile) */
        if (keys[0]) lg("Radio song lines: hidden station track text id %u (keys %08x %08x)", g_tt_base, keys[0], keys[1]);
    }
    if (!keys[0]) { g_tt_ok = 0; return; }
    g_tt_ok = 1;                                   /* the label is the station name alone from the first view on: the hook
                                                      fills the song lines (TT_PTRS) before the payload sees their objects */
    char song[128] = {0}, art[96] = {0}, txt[2][TT_N];
    phys_rw(g_base + RI_STG, song, sizeof song - 1, 0);
    phys_rw(g_base + RI_ART, art, sizeof art - 1, 0);
    lbl_cut(song, 90); lbl_cut(art, 90);
    if (!g_lbl_on || !song[0]) song[0] = art[0] = 0;  /* radio off / no song yet: no lines (an empty text is "no line") */
    snprintf(txt[0], TT_N, "%s", song);
    char shuf[64] = "";                            /* Square on the open wheel turns it on / off (rc_pad) */
    if (g_tt_shuffle >= 0) snprintf(shuf, sizeof shuf, "~INPUT_SCRIPT_RLEFT~ %s~n~",
                                    g_tt_shuffle ? L("Aleatorio: activado", "Shuffle: on") : L("Aleatorio: desactivado", "Shuffle: off"));
    char vol[48] = "";                             /* vi-ytm 1.0.5: Triangle steps our volume low -> medium -> high (rc_pad);
                                                      not on a physical radio's view, where the game shows its own control */
    int vv = g_tt_vol;
    if (g_tt_view != 2) snprintf(vol, sizeof vol, "~n~~INPUT_SCRIPT_RUP~ %s", vv < 55 ? L("Volumen bajo", "Low volume") :
                                 vv < 85 ? L("Volumen medio", "Medium volume") : L("Volumen alto", "High volume"));
    { size_t room = TT_N - 1 - 7 - strlen(shuf) - 77 - strlen(vol); if (room < 90) lbl_cut(art, room); }   /* the controls always fit */
    if (song[0]) snprintf(txt[1], TT_N, "%s~n~ ~n~%s~INPUT_SCRIPT_LT~      %s      |      %s      ~INPUT_SCRIPT_RT~%s",
                          art, shuf, L("Anterior", "Previous"), L("Siguiente", "Next"), vol);   /* L2  previous  |  next  R2, each
                                                      word centred between its button and the bar (user's layout) */
    else txt[1][0] = 0;
    uint64_t objs[2] = {0, 0};
    if (phys_rw(g_base + TT_OBJS, objs, 16, 0)) return;
    int changed = 0;
    for (int k = 0; k < 2; k++) {
        uint64_t obj = objs[k], vt = 0, str = 0, a = g_base + TT_BUF + k * 2 * TT_N, b = a + TT_N;
        if (!obj || rc_rd(obj, &vt, 8) || vt != g_base + 0xA7B7D20u - 0x400000u || rc_rd(obj + 8, &str, 8) || !str) {
            buf_pending(TT_PTRS + 8 * k, a, b, txt[k], g_tt_pend[k], TT_N); continue;
        }
        int mine = str == a || str == b;
        if (obj != g_tt_objv[k]) { g_tt_objv[k] = obj; g_tt_last[k][0] = 0; lg("Radio song lines: %s text object %llx", k ? "artist" : "song", (unsigned long long)obj); }
        char now[TT_N]; size_t l = strlen(g_tt_last[k]) + 1;
        if (mine && (rc_rd(str, now, l) || memcmp(now, g_tt_last[k], l))) g_tt_last[k][0] = 1;   /* overwritten: write again */
        if (mine && !strcmp(txt[k], g_tt_last[k])) { hook_ptr(TT_PTRS + 8 * k, str); continue; }
        uint64_t buf = str == a ? b : a;
        if (phys_rw(buf, txt[k], strlen(txt[k]) + 1, 1) || rc_wr(obj + 8, &buf, 8)) { lg("Radio song lines: write failed"); continue; }
        if (mine) phys_rw(str, txt[k], strlen(txt[k]) + 1, 1);
        hook_ptr(TT_PTRS + 8 * k, buf); snprintf(g_tt_pend[k], TT_N, "%s", txt[k]);
        if (mine && g_tt_last[k][0] != 1) changed = 1;
        snprintf(g_tt_last[k], TT_N, "%s", txt[k]);
        if (k == 0) g_tt_ok = 1;
    }
    if (changed && g_tt_entry) {                   /* new text: a new text id, so an open wheel fetches it again */
        uint32_t v = id == TT_ALT ? g_tt_base : TT_ALT;
        if (rc_wr(g_tt_entry, &v, 4)) lg("Radio song lines: text id switch failed");
    }
}
/* Station bitmap (own block RI_BM, ri.c v2): every station sound id marked here gets our music in the inject cave, besides
   RS.target. Used by the live label hop (the neighbour plays our song during the hop = no blip of its own music) and by
   the folder stations. A local copy; written whole when it changes and checked again every second (the own block is
   new at every game start). */
#define RI_BM 0xE802C00u
static uint8_t g_rbm[128]; static int g_rbm_dirty = 1; static int64_t g_rbm_chk;
static void rbm_set(uint32_t id, int on) {
    if (id >= 1024) return;
    uint8_t b = g_rbm[id >> 3], m = (uint8_t)(1u << (id & 7)), nb = on ? (uint8_t)(b | m) : (uint8_t)(b & ~m);
    if (nb != b) { g_rbm[id >> 3] = nb; g_rbm_dirty = 1; }
}
static void rbm_sync(void) {
    int64_t now = now_ms();
    if (!g_rbm_dirty && now - g_rbm_chk < 1000) return;
    g_rbm_chk = now;
    uint8_t cur[128];
    if (!g_rbm_dirty && !phys_rw(g_base + RI_BM, cur, sizeof cur, 0) && !memcmp(cur, g_rbm, sizeof cur)) return;
    if (!phys_rw(g_base + RI_BM, g_rbm, sizeof g_rbm, 1)) g_rbm_dirty = 0;
}
static uint32_t g_lv_mute = 0xFFFF; static int64_t g_lv_mute_end; static int g_lv_blankhop;   /* the hop station's sound id while it plays our song */
static void lv_mute(uint64_t st) {
    uint16_t id = 0xFFFF;
    if (g_lv_mute != 0xFFFF) { rbm_set(g_lv_mute, 0); g_lv_mute = 0xFFFF; }
    if (st && !rc_rd(st + 8, &id, 2) && id != 0xFFFF && id != (uint16_t)g_ri_target) { g_lv_mute = id; rbm_set(id, 1); }
    if (g_ri_blank == 1 && st && !phys_rw(g_base + RI_BLANK_HOP, &st, 8, 1)) g_lv_blankhop = 1;   /* no song line for it while the hop runs */
    g_lv_mute_end = 0;
    rbm_sync();
    lg("Radio live label: hop station sound id %u plays our song", g_lv_mute);
}
static void lv_unmute_tick(void) {      /* 1.5 s after the hop ended; at once when the player is on that station by choice */
    if (g_lv_mute == 0xFFFF) {
        if (g_lv_blankhop) { uint64_t z = 0; if (!phys_rw(g_base + RI_BLANK_HOP, &z, 8, 1)) g_lv_blankhop = 0; }
        return;
    }
    int64_t now = now_ms();
    if (!g_lv_mute_end) g_lv_mute_end = now + 1500;
    uint64_t ro = 0, c = 0; uint16_t id = 0xFFFF;
    if (!rc_rd(g_base + 0xDCEC6C0u, &ro, 8) && ro && !rc_rd(ro + 0xF68, &c, 8) && c && !rc_rd(c + 8, &id, 2) && id == g_lv_mute) g_lv_mute_end = now;
    if (now < g_lv_mute_end) return;
    rbm_set(g_lv_mute, 0); g_lv_mute = 0xFFFF; rbm_sync();
    if (g_lv_blankhop) { uint64_t z = 0; if (!phys_rw(g_base + RI_BLANK_HOP, &z, 8, 1)) g_lv_blankhop = 0; }   /* its song line back */
    lg("Radio live label: hop station back to its own music");
}
/* Live label (RADIO-INJECT.md sec. 8). Method from lowbit's viradio (PR #122, label.c label_refresh, reused with the
   user's permission): the wheel builds a station's label only on a selection change, which it queues as a script event
   for listener 0x2C790E9C in the queued-script-event manager [RVA 0xE7688E0] (+0x10 lock, +0x30 bucket count low 28 bits,
   +0x38 buckets of 0x210 B: 16 control bytes + 16 entries {u64 key, u32 cap, u32 count, u32 head, u32 pad, u64 ring of
   24-B events}; dispatcher 0x524FD30 pops ring[head], head = (head + 1) % cap, count-- under the lock [seen]). Event
   {u32 0x984750E7, u32 index in radio +0x40, u64 list 0x0D2342B225F3C684, u32 0, u32 7}. The script ignores a selection
   of the index it already has, so: select the neighbour, then Custom again (~0.25 s; the neighbour is heard that long).
   Safer than the PR (lowbit's note: a player move during the hop could leave the wheel one selection behind):
   - starts only with the wheel open on Custom for 400 ms, the queue empty with its head unchanged for 400 ms (no wheel
     move), the pad held word unchanged 300 ms, L2 / R2 released, right stick centred (pad +0x40 / +0x44), and the
     wheel's OWN last event (ring[head - 1]) = radio list + Custom's index (= the highlight is on Custom);
   - each write: queue re-read (count 0, same head / cap / ring), slot written, re-read (still count 0) before count = 1,
     then our event checked in its slot; any difference = the wheel pushed: our event is not used / theirs stands;
   - Custom goes back in only when no event of the wheel's own came; a foreign event = the player moved: their choice
     stands (the script follows it; our second event never comes after it). Neighbour event not served in 2 s = taken
     back out of the queue (count 0 again), never left to fire later;
   - verify: radio on the station of the wheel's last own event (W)? If not, ONE heal event for W, checked; still wrong =
     off for this game;
   - at most one hop per label text, 0.7 s apart; 2 failures = off for this game. Any read failing = nothing written.
   v2: the hop station plays OUR song while the hop runs (station bitmap, ri.c v2) and shows no song line (blank2.asm), so
   nothing of that station is heard or seen. Both events go in one write. Off by default (stations got mixed up now and then); radio.txt live_label=1 = on. */
#define LV_EVENTS 0xE7688E0u
#define LV_LISTEN 0x2C790E9Cull
#define LV_SELECT 0x984750E7u
#define LV_LIST   0x25F3C684u                    /* low half of the event's list value; the high half changes per launch (console 2026-12-03: 0x282C0DFC / lowbit 0x0D2342B2) */
#define LV_PAD_RX 0xE063670u                      /* pad 0 +0x40 RX, +0x44 RY floats (GYRO-SYSTEM.md; right stick verified) */
typedef struct { uint64_t key; uint32_t cap, count, head, pad; uint64_t ring; } lv_q;
typedef struct { uint32_t id, index; uint64_t list; uint32_t zero, arg; } lv_ev;
static int g_lv_cfg = -1, g_lv_off, g_lv_open;   /* g_lv_open: wheel open on Custom (last lv_tick) */              /* radio.txt live_label (read once per game); 1 = off for this game */
static struct {
    int stage, fails, heal; int64_t t, open_t, pad_t, q_t, last_hop;
    uint32_t pad_last, q_head, q_cap, head0, idx, other;
    uint64_t entry, ring, neighbour, list; char done_for[RI_LBL_N];   /* list = the wheel's own value, copied */
} g_lv;
static void lv_reset(void) { memset(&g_lv, 0, sizeof g_lv); g_lv_cfg = -1; g_lv_off = 0; g_lv_req = 0; g_lv_prev[0] = 0; }
/* vi-ytm, console 2026-12-04: R2 pressed a dozen times with the wheel open stacked a hop per song ~0.7 s apart and
   the game crashed (stations swapped, then payload.log ended mid-hop). Now: one hop for the LAST song only, once the
   text has been quiet 0.8 s; 2 s between hops; never while the previous hop's station is still playing our song; the
   first failure turns it off for this game. Off by default; radio.txt live_label=1 = on. */
static int lv_cfg(void) {
    if (g_lv_cfg >= 0) return g_lv_cfg;
    FILE *f = fopen(RADIO_DIR "/radio.txt", "r"); char l[128];
    g_lv_cfg = 0;
    if (f) { while (fgets(l, sizeof l, f)) if (!strncmp(l, "live_label=", 11)) g_lv_cfg = atoi(l + 11) != 0; fclose(f); }
    lg("Radio live label: %s (radio.txt live_label=%d)", g_lv_cfg ? "on" : "off", g_lv_cfg);
    return g_lv_cfg;
}
/* the label listener's queue entry; 0 = not found / not sane */
static uint64_t lv_queue(lv_q *q) {
    uint64_t mgr = 0, tab = 0; uint32_t n = 0;
    static int64_t why_t;                                       /* vi-ytm diagnostics, every 20 s at most */
    int why = g_lv_req && now_ms() - why_t > 3000;
    if (rc_rd(g_base + LV_EVENTS, &mgr, 8) || !mgr || rc_rd(mgr + 0x38, &tab, 8) || !tab || rc_rd(mgr + 0x30, &n, 4)) {
        if (why) { why_t = now_ms(); lg("Radio live label: queue manager %llx table %llx buckets %u: not readable", (unsigned long long)mgr, (unsigned long long)tab, n); }
        return 0;
    }
    n &= 0xFFFFFFF;
    for (uint32_t b = 0; b < n && b < 64; b++) {
        uint8_t bk[0x210];
        if (rc_rd(tab + b * 0x210ull, bk, sizeof bk)) return 0;
        for (int s = 0; s < 16; s++) {
            memcpy(q, bk + 0x10 + s * 0x20, sizeof *q);
            if (bk[s] < 0x80 && (uint32_t)q->key == (uint32_t)LV_LISTEN) {   /* vi-ytm: low half (the high half may differ per launch) */
                int ok = q->cap && q->cap <= 64 && q->ring && q->head < q->cap && q->count <= q->cap;
                if (!ok && why) { why_t = now_ms(); lg("Radio live label: listener entry cap %u count %u head %u ring %llx: not usable", q->cap, q->count, q->head, (unsigned long long)q->ring); }
                return ok ? tab + b * 0x210ull + 0x10 + s * 0x20ull : 0;
            }
        }
    }
    if (why) {
        why_t = now_ms(); char keys[600]; size_t o = 0; keys[0] = 0;
        for (uint32_t b = 0; b < n && b < 4; b++) {
            uint8_t bk[0x210];
            if (rc_rd(tab + b * 0x210ull, bk, sizeof bk)) break;
            for (int s = 0; s < 16 && o < sizeof keys - 40; s++) if (bk[s] < 0x80) {
                lv_q e; memcpy(&e, bk + 0x10 + s * 0x20, sizeof e);
                o += (size_t)snprintf(keys + o, sizeof keys - o, " %llx/%u/%u", (unsigned long long)e.key, e.cap, e.count);
            }
        }
        lg("Radio live label: listener %llx not in %u buckets (manager %llx); keys:%s", (unsigned long long)LV_LISTEN, n & 0xFFFFFFF, (unsigned long long)mgr, keys);
    }
    return 0;
}
/* the wheel's station list; Custom's index or -1 */
static int lv_stations(uint64_t *st, uint32_t *wheel) {
    uint64_t ro = 0; *wheel = 0;
    if (rc_rd(g_base + 0xDCEC6C0u, &ro, 8) || !ro || rc_rd(ro + 0x964, wheel, 4) || *wheel < 2 || *wheel > 64 ||
        rc_rd(ro + 0x40, st, *wheel * 8ull)) { *wheel = 0; return -1; }
    for (uint32_t i = 0; i < *wheel; i++) if (st[i] == g_ri_st) return (int)i;
    return -1;
}
static uint64_t lv_cur(void) { uint64_t ro = 0, c = 0; if (rc_rd(g_base + 0xDCEC6C0u, &ro, 8) || !ro || rc_rd(ro + 0xF68, &c, 8)) return 0; return c; }
/* one event into the EMPTY queue at head: 0 = ours is in (pending or taken), -1 = nothing done, -2 = the wheel pushed too */
static int lv_put(uint32_t index, uint32_t head, uint32_t cap) {
    lv_q q; uint64_t e = lv_queue(&q);
    if (!e || e != g_lv.entry || q.count || q.head != head || q.cap != cap || q.ring != g_lv.ring) return -1;
    lv_ev ev = { LV_SELECT, index, g_lv.list, 0, 7 }, chk; uint32_t one = 1;
    uint64_t slot = q.ring + (uint64_t)head * sizeof ev;
    if (rc_wr(slot, &ev, sizeof ev)) return -1;                   /* slot first: the dispatcher reads it only once count = 1 */
    if (lv_queue(&q) != e || q.count || q.head != head) return -1;   /* the wheel pushed meanwhile: count left alone */
    if (rc_wr(e + 12, &one, 4) == -1) return -1;                  /* -2 = read back differs (taken already): checked below */
    if (lv_queue(&q) != e || rc_rd(slot, &chk, sizeof chk) || memcmp(&chk, &ev, sizeof ev)) return -2;
    if (!((q.count == 1 && q.head == head) || (!q.count && q.head == (head + 1) % cap))) return -2;
    return 0;
}
/* v3 (flicker, console 2026-12-03): BOTH events (neighbour, then Custom) into the EMPTY queue in one write, count = 2, so
   the script serves them back to back and the neighbour's label is on screen for a frame at most (v2 waited ~120 ms
   for the retune between them = the visible flicker). Same checks as lv_put. 0 = in, -1 = nothing done, -2 = check it */
static int lv_put2(uint32_t first, uint32_t second, uint32_t head, uint32_t cap) {
    lv_q q; uint64_t e = lv_queue(&q);
    if (!e || e != g_lv.entry || q.count || q.head != head || q.cap != cap || q.ring != g_lv.ring || cap < 2) {   /* was cap < 4: never passed (console 2026-12-03) */
        lg("Radio live label: no write: entry %d count %u head %u/%u cap %u/%u ring %d", e == g_lv.entry, q.count, q.head, head, q.cap, cap, q.ring == g_lv.ring);
        return -1;
    }
    lv_ev ev[2] = { { LV_SELECT, first, g_lv.list, 0, 7 }, { LV_SELECT, second, g_lv.list, 0, 7 } }, chk; uint32_t two = 2;
    uint64_t s0 = q.ring + (uint64_t)head * sizeof ev[0], s1 = q.ring + (uint64_t)((head + 1) % cap) * sizeof ev[0];
    int w0 = rc_wr(s0, &ev[0], sizeof ev[0]), w1 = w0 ? 0 : rc_wr(s1, &ev[1], sizeof ev[1]);
    if (w0 || w1) { lg("Radio live label: no write: slot write rc %d / %d (cap %u)", w0, w1, cap); return -1; }   /* slots first, count last */
    if (lv_queue(&q) != e || q.count || q.head != head) { lg("Radio live label: no write: the wheel pushed (count %u head %u)", q.count, q.head); return -1; }
    if (rc_wr(e + 12, &two, 4) == -1) return -1;
    if (lv_queue(&q) != e || rc_rd(s1, &chk, sizeof chk) || memcmp(&chk, &ev[1], sizeof chk)) return -2;
    return 0;
}
/* our pending event out again (count 1 -> 0) while it is still the only one, unserved; 0 = taken out */
static int lv_retract(uint32_t head) {
    lv_q q; lv_ev chk; uint32_t zero = 0;
    if (lv_queue(&q) != g_lv.entry || q.count != 1 || q.head != head ||
        rc_rd(q.ring + (uint64_t)head * sizeof chk, &chk, sizeof chk) || chk.id != LV_SELECT || chk.index != g_lv.other) return -1;
    kernel_proc_copyin(g_pid, &zero, (intptr_t)(g_lv.entry + 12), 4);
    return lv_queue(&q) == g_lv.entry && !q.count && q.head == head ? 0 : -1;
}
static int lv_input_idle(int64_t now) {
    uint32_t h = 0; float rs[2] = {0};
    if (rc_rd(g_base + PAD0_HELD, &h, 4) || rc_rd(g_base + LV_PAD_RX, rs, 8)) { g_lv.pad_t = now; return 0; }
    int stick = !(rs[0] > -0.25f && rs[0] < 0.25f && rs[1] > -0.25f && rs[1] < 0.25f);   /* NaN = busy too */
    h &= ~3u;                                       /* vi-ytm: L2 / R2 do not move the wheel; the text hops right at the press */
    if (h != g_lv.pad_last || stick) { g_lv.pad_last = h; g_lv.pad_t = now; }
    return now - g_lv.pad_t >= 120;                 /* was 300 (slow, console 2026-12-03) */
}
static void lv_fail(const char *why) {
    lg("Radio live label: %s", why);
    g_lv.stage = 0;
    if (++g_lv.fails >= 1 && !g_lv_off) { g_lv_off = 1; lg("Radio live label: off for this game (first failure)"); }
}
static void lv_to_verify(int64_t now, const char *why) { if (why) lg("Radio live label: %s", why); g_lv.stage = 3; g_lv.t = now; }
/* vi-ytm, console 2026-12-04: the hop retunes the radio (neighbour, then Custom) and the game is silent for a moment
   while it does. Fired at once it fell in the gap between songs; after the 0.8 s quiet wait it cut into the new song.
   So the new song's first audio waits (radio_pcm_push) while a hop for its label is due: wheel open on Custom, a hop
   allowed now, label not rewritten yet or its hop pending / running. 2 s at most after the title changed. */
static int lv_hold(int64_t now, int64_t title_t) {
    if (!g_game || g_rc_state != 2 || g_ri != 1 || !g_ri_st || g_lv_off || g_lv_cfg != 1 || now - title_t > 2000) return 0;
    if (g_lv.stage) return 1;
    if (!g_lv_open || now - g_lv.last_hop < 2000 || g_lv_mute != 0xFFFF) return 0;
    return now - title_t < 200 || g_lv_req;
}
/* every 50 ms (game loop), Custom by radio inject only */
static void lv_tick(void) {
    if (!g_game || g_rc_state != 2 || g_ri != 1 || !g_ri_st) { g_lv_req = 0; g_lv.stage = 0; return; }
    rbm_sync();
    if (!g_lv.stage) lv_unmute_tick();
    if (g_lv_off || !lv_cfg()) { g_lv_req = 0; g_lv.stage = 0; return; }
    int64_t now = now_ms();
    int open = wheel_on_custom(), idle = lv_input_idle(now);
    g_lv_open = open;
    if (!open) g_lv.open_t = now;
    lv_q q; uint64_t e = lv_queue(&q);
    if (!e || q.count || q.head != g_lv.q_head || q.cap != g_lv.q_cap) { g_lv.q_t = now; if (e) { g_lv.q_head = q.head; g_lv.q_cap = q.cap; } }
    uint64_t st[64]; uint32_t wheel = 0; lv_ev last;
    if (g_lv.stage == 0) {
        if (!g_lv_req) return;
        /* vi-ytm 1.0.6 (console 2026-12-10): a new name with the wheel closed (a playlist loaded from the page) was dropped
           here as "built fresh on the next view", but the next view kept the old station name until it was closed and
           opened again. It now waits, and hops as soon as the wheel opens on Custom. */
        if (!open) { static int64_t told; if (now - told > 60000) { told = now; lg("Radio live label: new name with the wheel closed: hop on the next view"); } g_lv_req_t = now; return; }
        if (now - g_lv_req_t > 8000) {
            lg("Radio live label: request dropped after %lld ms (wheel on Custom %d, input idle %d, queue %d count %u, queue quiet %lld ms)",
               (long long)(now - g_lv_req_t), open, idle, e != 0, e ? q.count : 0, (long long)(now - g_lv.q_t));   /* vi-ytm diagnostics */
            g_lv_req = 0; return;
        }
        /* vi-ytm, console 2026-12-04: R2 / L2 now change only the text at the press (the audio follows 0.5 s after the last
           press, main.cpp), so each new text hops at once (150 ms apart, the latest text only; L2 / R2 held do not delay it); the earlier 0.8 s quiet
           text, 2 s spacing and wait for the previous hop's station to get its own music back made browsing feel slow.
           The crash those waits were for came from the audio switching at the press. */
        if (!open || now - g_lv.open_t < 150 || !idle || !e || now - g_lv.q_t < 100 || now - g_lv.last_hop < 150) return;
        if (!strcmp(g_lbl_last, g_lv.done_for)) { g_lv_req = 0; return; }
        int idx = lv_stations(st, &wheel);
        if (idx < 0 || rc_rd(q.ring + (uint64_t)((q.head + q.cap - 1) % q.cap) * sizeof last, &last, sizeof last)) { g_lv_req = 0; return; }
        /* vi-ytm 1.0.6 (console 2026-12-10): holding R2 / L2 makes the wheel add an event of its own (b841988c) after the
           last selection, so the newest event is not a selection and the hop was dropped (the name changed only on the
           next open). The newest radio selection, looked for further back, is what says the wheel is on Custom. */
        for (uint32_t back = 2; last.id != LV_SELECT && back <= q.cap && back <= 16; back++)
            if (rc_rd(q.ring + (uint64_t)((q.head + q.cap - back) % q.cap) * sizeof last, &last, sizeof last)) { g_lv_req = 0; return; }
        if (last.id != LV_SELECT || (uint32_t)last.list != LV_LIST || last.index != (uint32_t)idx) {
            lg("Radio live label: wheel's last event %08x idx %u list %016llx is not Custom (%d): no hop",
               last.id, last.index, (unsigned long long)last.list, idx);
            g_lv_req = 0; return;
        }
        uint32_t other = (uint32_t)idx + 1 < wheel ? (uint32_t)idx + 1 : (uint32_t)idx - 1;
        g_lv_req = 0;
        if (!st[other]) return;
        g_lv.list = last.list; g_lv.entry = e; g_lv.ring = q.ring; g_lv.head0 = q.head; g_lv.idx = (uint32_t)idx; g_lv.other = other; g_lv.neighbour = st[other];
        g_lv.heal = 0; g_lv.last_hop = now; snprintf(g_lv.done_for, sizeof g_lv.done_for, "%s", g_lbl_last);
        lv_mute(st[other]);                       /* before the event: the neighbour never plays its own song */
        int r = lv_put2(other, (uint32_t)idx, q.head, q.cap);
        if (r == -1) { lg("Radio live label: queue changed before the write: no hop"); g_lv_mute_end = now; return; }
        if (r == -2) { lv_to_verify(now, "the wheel pushed during the write: checking it"); return; }
        g_lv.stage = 2; g_lv.t = now;
        lg("Radio live label: hop via station %u and back to Custom %u (one write)", other, (unsigned)idx);
        return;
    }
    if (!e || e != g_lv.entry || q.ring != g_lv.ring || q.cap != g_lv.q_cap) { lv_fail("queue moved during the hop: stopped"); return; }
    uint32_t cap = q.cap, h1 = (g_lv.head0 + 1) % cap, h2 = (g_lv.head0 + 2) % cap;
    uint64_t cur = lv_cur();
    if (g_lv.stage == 1) {                        /* ours (the neighbour) pending or taken, nothing else may have come */
        int pend = q.count == 1 && q.head == g_lv.head0, taken = !q.count && q.head == h1;
        if (!pend && !taken) { lv_to_verify(now, "the player moved the wheel during the hop: their choice stands"); return; }
        if (pend) {
            if (now - g_lv.t <= 2000) return;
            if (!lv_retract(g_lv.head0)) lv_fail("the neighbour's event was not served in 2 s: taken back out");
            else lv_to_verify(now, "the neighbour's event was not served in 2 s and could not be taken back");
            return;
        }
        if (cur != g_lv.neighbour && now - g_lv.t < 1000) return;      /* wait for the retune (or 1 s) */
        if (!idle && now - g_lv.t < 2000) return;                       /* a quiet moment for the second event */
        if (lv_put(g_lv.idx, h1, cap)) { lv_to_verify(now, "the wheel moved before Custom went back: their choice stands"); return; }
        g_lv.stage = 2; g_lv.t = now;
        return;
    }
    if (g_lv.stage == 2) {                        /* ours (Custom) pending or taken */
        int pend = (q.count == 2 && q.head == g_lv.head0) || (q.count == 1 && q.head == h1), taken = !q.count && q.head == h2;
        if (!pend && !taken) { lv_to_verify(now, NULL); return; }       /* a wheel event after ours: checked */
        if (pend) { if (now - g_lv.t > 2000) lv_to_verify(now, "Custom's event not served in 2 s (it stays, it selects Custom)"); return; }
        if (cur == g_ri_st) { lg("Radio live label: label rebuilt (hop via %u, %lld ms)", g_lv.other, (long long)(now - g_lv.last_hop)); g_lv.stage = 0; g_lv.fails = 0; return; }
        if (now - g_lv.t >= 1000) lv_to_verify(now, NULL);
        return;
    }
    /* stage 3, verify: the wheel's highlight = its last event W (ring[head - 1]); the radio must be on station W */
    if (q.count) { if (now - g_lv.t > 3000) lv_fail("verify: the queue stays busy"); return; }
    if (now - g_lv.t < 300) return;
    lv_stations(st, &wheel);
    if (!wheel || rc_rd(q.ring + (uint64_t)((q.head + cap - 1) % cap) * sizeof last, &last, sizeof last)) { lv_fail("verify: read failed"); return; }
    if (last.id != LV_SELECT || last.list != g_lv.list || last.index >= wheel) { lv_fail("verify: last event is not a radio selection (no heal)"); return; }
    if (cur == st[last.index]) { lg("Radio live label: verified, radio on the wheel's selection %u", last.index); g_lv.stage = 0; return; }
    if (now - g_lv.t < 1000) return;              /* a retune can take a moment */
    if (g_lv.heal) {
        g_lv_off = 1; g_lv.stage = 0;
        lg("Radio live label: radio %llx is not on the wheel's selection %u after a heal: off for this game", (unsigned long long)cur, last.index);
        return;
    }
    if (!idle) { if (now - g_lv.t > 4000) lv_fail("verify: no quiet moment for the heal"); return; }
    g_lv.heal = 1; g_lv.t = now;
    if (lv_put(last.index, q.head, cap)) { lv_fail("heal: queue changed"); return; }
    lg("Radio live label: heal: event for the wheel's selection %u (radio was %llx)", last.index, (unsigned long long)cur);
}
/* Own wheel icon (RADIO-INJECT.md sec. 7; game facts from the user's notes + our dump decode, our own code). Custom's row
   uses the donor station's icon key (The Vault). That row's texture is swapped for ours; anything failing = The Vault stays.
   1. ri_iconhook (runs/radioinject/icon.c, 312 B at RI_ICONHOOK) is chained in front of the names cave at the text
      lookup 0x1F6B340 (a game UI thread). Pass 1: the UI image factory 0x8EE1900(1, 1, &{128, 128}, 0, 0, 0)
      (= RawImage::Create, format 1 RGBA) -> image, count +1. It never makes a GPU texture (+0x10 stays 0, any thread).
   2. image +0x38 -> plane {u32 w, u32 h, u64 pitch, u64 size, u8 *data}: 128 rows of 512 B from RI_ICON_RGBA (ri_icon.h,
      made from one .rgba file by the Makefile; /data/vi-patch/radio/icon-bgra.txt swaps R and B for a test).
   3. Pass 2: the hook starts one helper thread (libkernel pthread_create) that calls GetTexture 0x8EF1290(image, tm)
      (image vtable slot 22) with tm = [[0xAF8D9F0] + 0x9E80] (UI HAL's texture manager, vtable 0xA3E59A8; the other HAL
      0xAF8D9F8 as fallback). Off the render thread that call queues the texture and waits until the render thread made it,
      so only our helper waits. Result: [image+0x10] = texture (vtable 0xA3E5C50), [[tex+0x60]] = grcTexture (128x128).
   4. Row of an icon key (game 0x2917FA0, read here without calling it): bucket [0xE379C10 + (key & 0xFFF) * 8], count
      u16 [0xE377C00 + (key & 0xFFF) * 2], u64 entries whose low 41 bits == key >> 23; object = [[0xE376C00 + page * 8]] +
      off (page = bits 41..48, off = (bits 49..63) * 8). Slot = [0xE76F230] + (u16 [object + 6] << 4): +0 texture,
      bytes +0xC / +0xE both non-zero = in use. The row exists only after the wheel drew it once.
   5. Never ours in the slot when the game drops it (ic_follow, every 50 ms): dropping it (loading a save) frees
      [object + 0x18] through the streaming allocator, and ours is not from that pool -> int 0x41 / SIGBUS (issue #135).
      Ours while playing; the game's own texture (g_ic_orig) back as soon as the game pauses (a save is loaded from the
      pause menu) or the slot stops being in use. Only while the wheel is open was too late: the wheel takes its icon
      when it opens, so a 50 ms poll gave ours on some opens and The Vault's on others. */
#include "ri_icon.h"
#include "ri_iconhook.h"
/* vi-ytm 1.0.3: the hook moves. "No clothing" v2.2 (Patch Manager) has code at 0x8F69800..0x8F69B7D, so the hook goes
   to the first free slot of RI_IC_AT (all 312 B zero, with a zero margin). Checked against every patch of Patch
   Manager's PPSA38500.xml (console, 2026-12-04): 0x8F69410..0x8F69548 (after our loader cave, before No clothing's
   0x8F69580) and 0x8F6A980..0x8F6AAB8 (after Gyro aim's 0x8F6A934) are used by none; 0x8F69000..0x8F692E0 is game code. The blob is built for 0x8F69800: its 17 rel32 fields that point outside it (state block, game
   functions, names cave) are moved by the difference (RI_IC_REL, from llvm-objdump of ri_iconhook.h). */
static const uint32_t RI_IC_AT[] = { 0x8F69410u, 0x8F6A980u, 0x8F69800u };   /* older versions' places (still found there) */
/* vi-ytm 1.0.5: the hook lives in our own block, like the names cave it chains to (same lookup site): nothing of ours
   stays in the game's code padding that other mods share. Tried on 2026-12-02 and the game closed on a wheel scroll;
   that was before the kernel_proc_copyin overrun was found (2026-12-04, game_wr), the likely cause. */
#define RI_IC_OWN 0xE806000u                   /* after TT_BUF (0xE805A40 + 0x400) */
static const uint16_t RI_IC_REL[] = { 0x17, 0x27, 0x5a, 0x6a, 0x70, 0x86, 0x92, 0x99, 0xb1, 0xdb, 0xf1, 0x10b, 0x113, 0x11a, 0x11f, 0x126, 0x12e };
static uint32_t g_ic_at = 0x8F69800u;           /* where this game's hook is */
#define RI_ICONHOOK g_ic_at
#define RI_ICONHOOK_BUILT 0x8F69800u     /* vi-ytm: was 0x8F6AE70, inside the text cave 0x8F6A000..0x8F6C000 other payloads use */ //     /* stays in the eboot cave: moved to the own block, the game closed when the wheel was scrolled (console 2026-12-02); it starts a game thread (icon_worker) */
#define RI_IC       0xE804E50u                 /* {u32 req, u32 done, u64 img, u64 tm, u64 pthread_create, u64 tex} 0x28 B */
#define RI_HAL_A    0xAF8D9F0u                 /* bss pointers to the two UI HALs; HAL +0x9E80 = texture manager */
#define RI_HAL_B    0xAF8D9F8u
#define RI_TM_VT    0xA3E59A8u                 /* texture manager vtable (RVA) */
#define RI_TEX_VT   0xA3E5C50u                 /* UI texture vtable (RVA; VA 0xA7E5C50) */
static int g_ic;                              /* 0 not yet, 1 waiting for the image, 3 waiting for its texture, 2 ready, -1 off */
static int64_t g_ic_t;
static uint64_t g_ic_tex, g_ic_orig, g_ic_slot, g_ic_img;
static int g_ic_wait_log; static int64_t g_ic_retry;
/* vi-ytm 1.0.6: the icon follows the music (a GTA station's logo, a playlist's cover). Never by touching the texture we
   made (its memory belongs to the GPU: reading it brought the console down, 2026-12-10): every picture gets its own
   image + texture through the same steps as the first one (1. to 3. below), and the wheel row's slot is pointed at it.
   Textures are kept per key (at most IC_MAX per game; never freed, the game owns them), so going back is a pointer
   write. radio_icon_set() hands a picture over from the player (any thread); ri_icon() takes it when no step runs. */
#define IC_MAX 256                             /* vi-ytm 2.1: 96 -> 256 (64 KB each), for a cover per song */
#define IC_PIN 0x100                          /* standing use count on each picture of ours (see ri_icon) */
static struct { char key[96]; uint64_t tex; } g_icc[IC_MAX];
static int g_icn, g_ic_have;                  /* cached textures; 1 = g_ic_tex is a good texture of ours */
static uint8_t g_ic_buf[65536]; static const uint8_t *g_ic_pix; static char g_ic_key[96];
static pthread_mutex_t g_icp_m = PTHREAD_MUTEX_INITIALIZER;
static uint8_t g_icp_buf[65536]; static char g_icp_key[96]; static int g_icp, g_icp_def;
void radio_icon_set(const char *key, const uint8_t *rgba) {   /* rgba 128x128x4, NULL = the default Miami YT icon */
    pthread_mutex_lock(&g_icp_m);
    snprintf(g_icp_key, sizeof g_icp_key, "%s", key ? key : "default");
    g_icp_def = !rgba; if (rgba) memcpy(g_icp_buf, rgba, sizeof g_icp_buf);
    g_icp = 1; pthread_mutex_unlock(&g_icp_m);
}
/* vi-ytm 2.1: for the player: is a texture made for this key in this game already, and how many more can be made
   (each one stays for the whole game: see ic_pin) */
int radio_icon_known(const char *key) {
    for (int i = 0; i < g_icn; i++) if (!strcmp(g_icc[i].key, key)) return 1;
    return 0;
}
int radio_icon_room(void) { return IC_MAX - g_icn; }
static int ic_ours(uint64_t t) { for (int i = 0; i < g_icn; i++) if (g_icc[i].tex == t) return 1; return t && t == g_ic_tex; }
static void ic_reset(void) { g_ic = 0; g_ic_tex = 0; g_ic_slot = 0; g_ic_orig = 0; g_ic_img = 0; g_icn = 0; g_ic_have = 0; g_ic_pix = 0; snprintf(g_ic_key, sizeof g_ic_key, "default"); }
static void ic_cache(uint64_t tex) {
    g_ic_have = 1;
    for (int i = 0; i < g_icn; i++) if (!strcmp(g_icc[i].key, g_ic_key)) { g_icc[i].tex = tex; return; }
    if (g_icn < IC_MAX) { snprintf(g_icc[g_icn].key, sizeof g_icc[0].key, "%s", g_ic_key); g_icc[g_icn++].tex = tex; }
}   /* vi-ytm: g_ic -2 = no text lookup yet (loading): hook again at g_ic_retry */
static const uint8_t IC_NAMES_JMP[8] = { 0xe9, 0xbb, 0x80, 0x89, 0x0c, 0x90, 0x90, 0x90 };   /* vi-ytm: site -> names cave 0xE803400 */
static uint64_t icon_row_slot(uint64_t key) {
    uint8_t fast = 0; uint64_t arr = 0, tab = 0, page = 0, base = 0; uint16_t n = 0, idx = 0, b2[2];
    uint32_t i0 = (uint32_t)(key & 0xFFF);
    if (phys_rw(g_base + 0xE377BF8u, &fast, 1, 0) || !fast) return 0;
    if (phys_rw(g_base + 0xE379C10u + i0 * 8ull, &arr, 8, 0) || !arr || phys_rw(g_base + 0xE377C00u + i0 * 2ull, &n, 2, 0) || !n || n > 4096) return 0;
    static uint64_t e[4096];
    if (rc_rd(arr, e, n * 8ull)) return 0;
    uint64_t want = key >> 23, mask = (1ull << 41) - 1, hit = 0;
    for (int i = 0; i < n && !hit; i++) if ((e[i] & mask) == want) hit = e[i];
    if (!hit || phys_rw(g_base + 0xE376C00u + ((hit >> 41) & 0xFF) * 8ull, &page, 8, 0) || !page || rc_rd(page, &base, 8) || !base) return 0;
    uint64_t obj = base + ((hit >> 49) << 3);
    if (rc_rd(obj + 6, &idx, 2) || phys_rw(g_base + 0xE76F230u, &tab, 8, 0) || !tab) return 0;
    uint64_t slot = tab + ((uint64_t)idx << 4);
    if (rc_rd(slot + 0xC, &b2[0], 1) || rc_rd(slot + 0xE, &b2[1], 1)) return 0;
    if (!(b2[0] & 0xFF) || !(b2[1] & 0xFF)) return 0;
    return slot;
}
static int tex_dims_ok(uint64_t t, int want128) {
    uint16_t wh[2] = {0};
    if (t < 0x100000000ull || (t & 7) || rc_rd(t + 0x38, wh, 4)) return 0;
    return want128 ? wh[0] == 0x80 && wh[1] == 0x80 : wh[0] >= 1 && wh[0] <= 4096 && wh[1] >= 1 && wh[1] <= 4096;
}
static void ic_cave_at(uint32_t at, uint8_t *cave) {   /* the hook relocated to RVA at */
    hexb(RI_ICONHOOK_HEX, cave, RI_ICONHOOK_LEN);
    for (size_t i = 0; i < sizeof RI_IC_REL / sizeof RI_IC_REL[0]; i++) {
        int32_t d; memcpy(&d, cave + RI_IC_REL[i], 4); d -= (int32_t)(at - RI_ICONHOOK_BUILT); memcpy(cave + RI_IC_REL[i], &d, 4);
    }
}
static int ic_is_ours(uint32_t at) {          /* our hook, relocated to at, is there */
    uint8_t cave[RI_ICONHOOK_LEN], cur[RI_ICONHOOK_LEN];
    if (at != RI_IC_OWN && (at < PAD_LO || at + RI_ICONHOOK_LEN > PAD_HI)) return 0;
    ic_cave_at(at, cave);
    return !phys_rw(g_base + at, cur, sizeof cur, 0) && !memcmp(cur, cave, sizeof cave);
}
static void ic_site_back(void) {             /* text lookup site back to the names jump (only if it is ours) */
    uint8_t site[8];
    if (phys_rw(g_base + CAP_SITE, site, 8, 0) || site[0] != 0xe9) return;
    int32_t rel; memcpy(&rel, site + 1, 4);
    if (ic_is_ours((uint32_t)(CAP_SITE + 5 + rel))) phys_rw(g_base + CAP_SITE, (void *)IC_NAMES_JMP, 8, 1);
}
static int ic_site_hook(void) {
    uint8_t site[8]; int32_t rel = (int32_t)(RI_ICONHOOK - (CAP_SITE + 5));
    uint8_t hj[8] = { 0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90 }; memcpy(hj + 1, &rel, 4);
    if (phys_rw(g_base + CAP_SITE, site, 8, 0) || memcmp(site, IC_NAMES_JMP, 8)) { lg("Radio icon: text lookup site is not the payload names jump: The Vault icon stays"); return -1; }
    return phys_rw(g_base + CAP_SITE, hj, 8, 1);
}
static uint64_t ic_tm(void) {                 /* the UI texture manager (checked by its vtable) */
    static const uint32_t hals[2] = { RI_HAL_A, RI_HAL_B };
    for (int i = 0; i < 2; i++) {
        uint64_t hal = 0, tm = 0, vt = 0, rt = 0;
        if (phys_rw(g_base + hals[i], &hal, 8, 0) || !hal || rc_rd(hal + 0x9E80, &tm, 8) || !tm || rc_rd(tm, &vt, 8)) continue;
        rc_rd(tm + 0x48, &rt, 8);
        lg("Radio icon: HAL %c %llx texture manager %llx vt %llx render thread %llx", 'A' + i, (unsigned long long)hal,
           (unsigned long long)tm, (unsigned long long)(vt - g_base), (unsigned long long)rt);
        if (vt == g_base + RI_TM_VT) return tm;
    }
    return 0;
}
static uint64_t ic_pthread_create(void) {
    static const char *const libs[] = { "libkernel.sprx", "libkernel_web.sprx", "libkernel_sys.sprx" };
    uint32_t h = 0; intptr_t f = 0;
    for (int i = 0; i < 3 && !f; i++) if (!kernel_dynlib_handle(g_pid, libs[i], &h) && h) f = kernel_dynlib_dlsym(g_pid, h, "pthread_create");
    return (uint64_t)f;
}
/* validator: image +0x10 == tex, tex vtable 0xA3E5C50, [[tex+0x60]] = grcTexture 128x128 */
static uint64_t ic_check_tex(uint64_t img, uint64_t tex) {
    uint64_t link = 0, vt = 0, p60 = 0, g = 0;
    if (!tex || rc_rd(img + 0x10, &link, 8) || link != tex || rc_rd(tex, &vt, 8) || vt != g_base + RI_TEX_VT ||
        rc_rd(tex + 0x60, &p60, 8) || !p60 || rc_rd(p60, &g, 8) || !tex_dims_ok(g, 1)) {
        lg("Radio icon: texture check failed (image %llx link %llx tex %llx vt %llx grc %llx): The Vault icon stays",
           (unsigned long long)img, (unsigned long long)link, (unsigned long long)tex, (unsigned long long)(vt ? vt - g_base : 0),
           (unsigned long long)g);
        return 0;
    }
    return g;
}
/* vi-ytm 1.0.6 (REA on the game dump, 2026-12-10): a dropped row hands its slot texture to 0xC87990, which takes 1 off
   the u16 use count at +0x46 (lock xadd) and frees the texture only at 0; the game raises it with lock incw +0x46 wherever
   it keeps one. Ours went into the slot without one, so a dropped row took it to 0 and freed memory that is not the
   game's (int 0x41 there). A standing count of IC_PIN keeps ours from ever reaching 0: a drop only takes 1 off. Added
   once, as soon as the texture is made (nothing of the game holds it yet); a picture from an earlier payload that has it
   already is left as it is. 0 = done, 1 = the picture is not used. */
static int ic_pin(uint64_t g) {
    uint16_t c = 0;
    if (rc_rd(g + 0x46, &c, 2) || c >= 0x8000) { lg("Radio icon: use count of %llx not readable or odd (%u): The Vault icon stays", (unsigned long long)g, c); return 1; }
    if (c >= IC_PIN / 2) { lg("Radio icon: use count of %llx is %u, kept already", (unsigned long long)g, c); return 0; }
    uint16_t p = (uint16_t)(c + IC_PIN);
    if (rc_wr(g + 0x46, &p, 2)) { lg("Radio icon: use count of %llx not written: The Vault icon stays", (unsigned long long)g); return 1; }
    lg("Radio icon: use count of %llx %u -> %u (kept by us)", (unsigned long long)g, c, p);
    return 0;
}
/* vi-ytm 1.0.6 (console 2026-12-10: the game closed while a station's picture was being made with the wheel open, during a
   live label hop): pictures are made and swapped only with every wheel closed for 1.5 s, no label hop running or just
   done, and the game not paused. The wheel takes its icon when it opens, so nothing is lost: the next open shows it. */
/* vi-ytm 1.0.6 later (REA, 2026-12-10): those closes were a dropped row freeing our picture (see ic_pin); with the use count
   kept, a picture is made and swapped with the wheel open too, so it changes with the station name: only not while the
   game is paused or a label hop runs. The open wheel keeps the picture it took when it opened (its use count goes up by
   1 then; console 2026-12-10), so a new picture shows on the next open: the name changes live, the picture with the next view. */
static int ic_quiet(void) {
    uint8_t tf[2] = {0};
    if (rc_rd(g_base + RVA_TIMEFLAGS, tf, 2) || tf[1]) return 0;
    return !g_lv.stage;
}

static void ri_icon(void) {
    if (g_ic == -1 && g_ic_have) { g_ic = 2; lg("Radio icon: new picture failed: the last one stays"); }   /* a later picture failed */
    if (g_ic == 2 && g_icp && g_rc_cap != 1 && ic_quiet()) {   /* a picture from the player */
        char key[96]; int def;
        pthread_mutex_lock(&g_icp_m); snprintf(key, sizeof key, "%s", g_icp_key); def = g_icp_def; if (!def) memcpy(g_ic_buf, g_icp_buf, sizeof g_ic_buf); g_icp = 0; pthread_mutex_unlock(&g_icp_m);
        for (int i = 0; i < g_icn; i++) if (!strcmp(g_icc[i].key, key)) {
            if (g_icc[i].tex != g_ic_tex) { g_ic_tex = g_icc[i].tex; lg("Radio icon: %s (kept texture %llx)", key, (unsigned long long)g_ic_tex); }
            return;
        }
        if (g_icn >= IC_MAX) { lg("Radio icon: %d pictures this game: %s not made", g_icn, key); return; }
        if (!ic_is_ours(g_ic_at)) { lg("Radio icon: hook gone: %s not made", key); return; }
        uint64_t ic[5] = { 1, 0, 0, 0, 0 };
        if (phys_rw(g_base + RI_IC, ic, sizeof ic, 1) || ic_site_hook()) { lg("Radio icon: start failed for %s", key); ic_site_back(); return; }
        snprintf(g_ic_key, sizeof g_ic_key, "%s", key); g_ic_pix = def ? 0 : g_ic_buf;
        g_ic = 1; g_ic_t = now_ms();
        lg("Radio icon: making a texture for %s", key);
        return;
    }
    if (g_ic == -2 && now_ms() >= g_ic_retry) {      /* vi-ytm: the game made no text lookup in time (loading): again */
        uint32_t req = 0, done = 0; phys_rw(g_base + RI_IC, &req, 4, 0); phys_rw(g_base + RI_IC + 4, &done, 4, 0);
        if (done >= 2 || !ic_site_hook()) { g_ic = req == 3 ? 3 : 1; g_ic_t = now_ms(); lg("Radio icon: text lookup site hooked again (req %u done %u)", req, done); }
        else g_ic_retry = now_ms() + 10000;
    }
    if (g_ic < 0 || !g_ri_iconkey || g_rc_cap == 1) return;   /* the name capture owns the site until it is done */
    if (g_ic == 0) {
        uint32_t req = 0, done = 0; uint64_t img = 0, tex = 0;
        phys_rw(g_base + RI_IC, &req, 4, 0); phys_rw(g_base + RI_IC + 4, &done, 4, 0);
        phys_rw(g_base + RI_IC + 8, &img, 8, 0); phys_rw(g_base + RI_IC + 0x20, &tex, 8, 0);
        if (img && done == 3) {                       /* texture made by an earlier payload in this game */
            g_ic = -1; g_ic_img = img;
            { uint64_t t = ic_check_tex(img, tex); if (!t) return; g_ic_tex = t; }
            if (ic_pin(g_ic_tex)) { g_ic_tex = 0; return; }
            g_ic = 2; g_ic_wait_log = 0; snprintf(g_ic_key, sizeof g_ic_key, "earlier"); ic_cache(g_ic_tex);
            lg("Radio icon: texture %llx from an earlier payload in this game", (unsigned long long)g_ic_tex); return;
        }
        if (img && (done == 2 || req == 3)) { g_ic = 3; g_ic_t = now_ms(); g_ic_img = img; lg("Radio icon: texture still pending from an earlier payload"); return; }
        if (img && done == 1) { g_ic = 1; g_ic_t = now_ms(); lg("Radio icon: image %llx from an earlier payload in this game", (unsigned long long)img); }
        else {
            uint8_t cave[RI_ICONHOOK_LEN];
            g_ic = -1;
            int found = 0;                             /* our hook already there (earlier payload), else the own block */
            if (ic_is_ours(RI_IC_OWN)) { g_ic_at = RI_IC_OWN; found = 1; }
            for (size_t k = 0; k < sizeof RI_IC_AT / sizeof RI_IC_AT[0] && !found; k++)
                if (ic_is_ours(RI_IC_AT[k])) { g_ic_at = RI_IC_AT[k]; found = 1; }
            if (!found && g_own) {
                ic_cave_at(RI_IC_OWN, cave);
                if (game_wr(g_base + RI_IC_OWN, cave, sizeof cave) || !ic_is_ours(RI_IC_OWN)) { lg("Radio icon: hook write failed at 0x%x", RI_IC_OWN); return; }
                g_ic_at = RI_IC_OWN; found = 1;
                lg("Radio icon: hook in the own block at 0x%x", RI_IC_OWN);
            }
            if (!found) {
                static uint8_t t[0x3000]; uint32_t run = 0, st = 0;          /* zero runs >= 0x100 in the text cave, for the log */
                if (!phys_rw(g_base + 0x8F69000u, t, sizeof t, 0))
                    for (uint32_t i = 0; i <= sizeof t; i++) {
                        if (i < sizeof t && !t[i]) { if (!run++) st = i; continue; }
                        if (run >= 0x100) lg("Radio icon: zero run 0x%x..0x%x", 0x8F69000u + st, 0x8F69000u + st + run);
                        run = 0;
                    }
                lg("Radio icon: no free area for the icon hook: The Vault icon stays"); return;
            }
            uint64_t ic[5] = { 1, 0, 0, 0, 0 };            /* req 1, done 0 | img | tm | pthread_create | tex */
            if (phys_rw(g_base + RI_IC, ic, sizeof ic, 1) || ic_site_hook()) { lg("Radio icon: start failed"); ic_site_back(); return; }
            g_ic = 1; g_ic_t = now_ms();
            lg("Radio icon: asking the game for a 128x128 image (site 0x%x -> 0x%x)", CAP_SITE, RI_ICONHOOK);
            return;
        }
    }
    if (g_ic == 1) {
        uint32_t done = 0; uint64_t img = 0;
        phys_rw(g_base + RI_IC + 4, &done, 4, 0);
        if (!done) {
            if (now_ms() - g_ic_t > 10000) { ic_site_back(); g_ic = -2; g_ic_retry = now_ms() + 5000; lg("Radio icon: no text lookup in 10 s: trying again in 5 s"); }
            return;
        }
        ic_site_back();
        g_ic = -1;
        phys_rw(g_base + RI_IC + 8, &img, 8, 0);
        struct { uint32_t w, h; uint64_t pitch, size, data; } d = {0};
        uint64_t dp = 0, link = 0;
        if (!img || rc_rd(img + 0x38, &dp, 8) || !dp || rc_rd(dp, &d, sizeof d)) { lg("Radio icon: factory gave no image (%llx): The Vault icon stays", (unsigned long long)img); return; }
        if (d.w != 0x80 || d.h != 0x80 || d.pitch < 0x200 || d.pitch > 0x2000 || d.size < d.pitch * 128 || !d.data) {
            lg("Radio icon: image %llx is %ux%u pitch %llu size %llu data %llx: not used", (unsigned long long)img, d.w, d.h,
               (unsigned long long)d.pitch, (unsigned long long)d.size, (unsigned long long)d.data); return;
        }
        if (rc_rd(img + 0x10, &link, 8) || link) { lg("Radio icon: image %llx already has a texture %llx: not used", (unsigned long long)img, (unsigned long long)link); return; }
        int bgra = !access(RADIO_DIR "/icon-bgra.txt", F_OK);
        static uint8_t row[512];
        for (int r = 0; r < 128; r++) {               /* pixels BEFORE the texture is made: the render thread copies them */
            memcpy(row, (g_ic_pix ? g_ic_pix : RI_ICON_RGBA) + r * 512, 512);
            if (bgra) for (int x = 0; x < 512; x += 4) { uint8_t t = row[x]; row[x] = row[x + 2]; row[x + 2] = t; }
            if (kernel_proc_copyin(g_pid, row, (intptr_t)(d.data + (uint64_t)r * d.pitch), 512)) { lg("Radio icon: pixel write failed at row %d", r); return; }
        }
        lg("Radio icon: our 128x128 picture in image %llx (data %llx pitch %llu%s)", (unsigned long long)img,
           (unsigned long long)d.data, (unsigned long long)d.pitch, bgra ? ", BGRA" : "");
        uint64_t tm = ic_tm(), pc = ic_pthread_create();
        if (!tm || !pc) { lg("Radio icon: texture manager %llx / pthread_create %llx missing: The Vault icon stays", (unsigned long long)tm, (unsigned long long)pc); return; }
        uint64_t zero = 0; uint32_t req = 3;
        if (phys_rw(g_base + RI_IC + 0x10, &tm, 8, 1) || phys_rw(g_base + RI_IC + 0x18, &pc, 8, 1) || phys_rw(g_base + RI_IC + 0x20, &zero, 8, 1) ||
            phys_rw(g_base + RI_IC, &req, 4, 1) || ic_site_hook()) { lg("Radio icon: texture step start failed"); ic_site_back(); return; }
        g_ic = 3; g_ic_t = now_ms(); g_ic_img = img;
        lg("Radio icon: asking the render thread for the texture (helper thread, manager %llx)", (unsigned long long)tm);
        return;
    }
    if (g_ic == 3) {
        uint32_t done = 0; uint64_t tex = 0;
        phys_rw(g_base + RI_IC + 4, &done, 4, 0);
        if (done >= 2) ic_site_back();
        if (done == 4) { g_ic = -1; lg("Radio icon: helper thread did not start: The Vault icon stays"); return; }
        if (done != 3) {
            int64_t el = now_ms() - g_ic_t;
            if (done < 2 && el > 10000) { ic_site_back(); g_ic = -2; g_ic_retry = now_ms() + 5000; lg("Radio icon: no text lookup in 10 s (texture step): trying again in 5 s"); }
            else if (done == 2 && el > 15000) { g_ic = -1; lg("Radio icon: texture not made in 15 s (render thread did not serve it): The Vault icon stays"); }
            return;
        }
        g_ic = -1;
        phys_rw(g_base + RI_IC + 0x20, &tex, 8, 0);
        { uint64_t t = ic_check_tex(g_ic_img, tex); if (!t) return; g_ic_tex = t; }
        if (ic_pin(g_ic_tex)) { g_ic_tex = 0; return; }
        g_ic = 2; g_ic_wait_log = 0; ic_cache(g_ic_tex);
        lg("Radio icon: texture %llx made in %lld ms, grcTexture %llx 128x128 (%s, %d kept)", (unsigned long long)tex, (long long)(now_ms() - g_ic_t),
           (unsigned long long)g_ic_tex, g_ic_key, g_icn);
    }
}
/* every 50 ms (game_loop): see 5. above. Pause = byte RVA_TIMEFLAGS + 1 != 0 (lowbit, PR #122). */
static void ic_restore(const char *why) {
    static int n;
    uint64_t cur = 0;
    if (!g_ic_slot || rc_rd(g_ic_slot, &cur, 8)) return;      /* read failed: try again in 50 ms */
    int back = ic_ours(cur), r = back ? rc_wr(g_ic_slot, &g_ic_orig, 8) : 0;
    if (n < 20) { n++; lg("Radio icon: %s, slot %llx: %s %llx rc %d", why, (unsigned long long)g_ic_slot,
                          back ? "game's texture back" : "not ours any more, left", (unsigned long long)(back ? g_ic_orig : cur), r); }
    if (!r) { g_ic_slot = 0; g_ic_orig = 0; }
}
static void ic_follow(void) {
    static int n;
    if (!g_game || g_rc_state != 2 || !g_ic_have || !g_ic_tex || !g_ri_iconkey) return;   /* also while a new picture is being made */
    uint8_t tf[2] = {0};
    if (rc_rd(g_base + RVA_TIMEFLAGS, tf, 2)) return;
    if (tf[1]) { ic_restore("game paused"); return; }
    uint64_t slot = icon_row_slot(g_ri_iconkey), cur = 0;
    if (g_ic_slot && slot != g_ic_slot) { ic_restore(slot ? "slot moved" : "slot dropped"); if (g_ic_slot) return; }
    if (!slot || rc_rd(slot, &cur, 8)) {
        if (!g_ic_wait_log++) lg("Radio icon: waiting for the wheel to draw Custom's row once (key %llx)", (unsigned long long)g_ri_iconkey);
        return;
    }
    if (cur == g_ic_tex) return;
    if (!tex_dims_ok(cur, 0)) { if (g_ic_wait_log < 1000) { g_ic_wait_log = 1000; lg("Radio icon: slot %llx holds %llx, not a texture: left alone", (unsigned long long)slot, (unsigned long long)cur); } return; }
    if (!ic_ours(cur)) g_ic_orig = cur;           /* one of our older pictures there: the game's own stays the one to put back */
    else if (!g_ic_orig || !ic_quiet()) return;   /* ours -> ours: not while paused or during a label hop */
    g_ic_slot = slot;
    int r = rc_wr(slot, &g_ic_tex, 8);
    if (n < 20) { n++; lg("Radio icon: playing, slot %llx: %llx -> ours %llx rc %d", (unsigned long long)slot, (unsigned long long)cur, (unsigned long long)g_ic_tex, r); }
    if (r) { g_ic_slot = 0; g_ic_orig = 0; }
}
/* every 250 ms while the Custom radio is set up; 1 = inject test active (D3 is not used then) */
static int ri_tick(void) {
    if (!g_ri) ri_install();
    if (g_ri != 1) return 0;
    uint32_t ver = 0;
    if (!phys_rw(g_base + RI_ST + 0x2C, &ver, 4, 0) && ver != RI_MAGIC) { lg("Radio inject: state was cleared: written again"); ri_state_write(); }
    ri_song();
    /* Radio-only name object replaces the legacy label capture. */
    /* Native radio: no icon hook, its legacy cave overlaps other payloads. */
    uint16_t id = 0xFFFF;
    if (g_ri_st && !rc_rd(g_ri_st + 8, &id, 2) && id != g_ri_target) {   /* the station's sound id (it can change) */
        g_ri_target = id; phys_rw(g_base + RI_ST + 0x18, &g_ri_target, 4, 1);
        lg("Radio inject: target = Custom (station %llx) sound id %u", (unsigned long long)g_ri_st, id);
    }
    {   static int64_t next;
        if (now_ms() >= next) {
            next = now_ms() + 60000;
            uint32_t c[7] = {0}; uint64_t ring = 0; phys_rw(g_base + RI_ST + 0x30, c, 28, 0); phys_rw(g_base + RI_ST + 8, &ring, 8, 0);
            uint32_t pos[2] = {0}; phys_rw(g_base + RI_ST + 0x10, pos, 8, 0);
            lg("Radio inject: ring %llx w %u r %u target %u calls %u hits %u under %u allocs %u blocks %u", (unsigned long long)ring,
               pos[0], pos[1], g_ri_target, c[0], c[1], c[2], c[3], c[6]);
        }
    }
    return 1;
}
/* D3, every 250 ms (state 2, read only; fields live-confirmed pid 922): radio obj [0xDCEC6C0] +0xF98 = player's vehicle
   (0 on foot), +0xF68 = that radio's station, byte +0x1008 = radio on. Play iff vehicle && station == clone && on. */
static void rc_fast(void) {
    if (!g_game || g_rc_state != 2) return;
    rc_cap_poll();
    if (ri_tick()) {                          /* inject test: the player always runs, the game decides where it is heard */
        if (!g_rc_play) { player_cmd("resume"); g_rc_play = 1; lg("Radio inject: player resume"); }
        return;
    }
    uint64_t obj = 0, veh = 0, cur = 0; uint8_t on = 0;
    rc_rd(g_base + 0xDCEC6C0u, &obj, 8);
    if (obj) { rc_rd(obj + 0xF98, &veh, 8); rc_rd(obj + 0xF68, &cur, 8); rc_rd(obj + 0x1008, &on, 1); }
    int want = obj && veh && cur == g_base + RC_CLONE && on == 1, play = 0;
    static int64_t since;                     /* resume only after the condition held 1.0 s; pause at once */
    if (!want) since = 0; else if (!since) since = now_ms();
    play = want && now_ms() - since >= 1000;
    if (play != g_rc_play) {
        player_cmd(play ? "resume" : "pause");
        lg("Radio: D3 vehicle %llx, station %s, radio %s -> player %s", (unsigned long long)veh,
           cur == g_base + RC_CLONE ? "Custom" : "other", on == 1 ? "on" : "off", play ? "resume" : "pause");
        g_rc_play = play;
    }
}
/* Color filter (PR #105, SoftCastleCode): rows 15 / 16 of the VI-PATCH tab (runs/owntab TOG_ROWS) */
#define CFROW_TITLE_0 OWNTOG_TITLE_15
#define CFROW_VAL_0   OWNTOG_VAL_15
#define CFROW_TITLE_1 OWNTOG_TITLE_16
#define CFROW_VAL_1   OWNTOG_VAL_16
/* Color filter presets: row value = index, 0 = Off. hash = joaat of the game's timecycle modifier name */
/* own presets (CF_VARS, colorfilter.h): {var, value, value B} lists put on the host modifier */
#define CF_NV(a) (uint8_t)(sizeof a / sizeof a[0])
static const struct cf_prm CF_V_MEXICO[] = { {679, 1.0f, 0}, {680, 0.6f, 0}, {681, 0.2f, 0}, {654, 0.8f, 0} };
static const struct cf_prm CF_V_BLEACH[] = { {984, 1.0f, 1.0f}, {1003, 0.4f, 0}, {1007, 1.4f, 0} };
static const struct cf_prm CF_V_COLD[] = { {679, 0.5f, 0}, {680, 0.75f, 0}, {681, 1.0f, 0}, {654, 0.8f, 0} };
static const struct cf_prm CF_V_MATRIX[] = { {679, 0.6f, 0}, {680, 1.0f, 0}, {681, 0.6f, 0}, {984, 1.0f, 1.0f}, {1007, 1.2f, 0} };
static const struct cf_preset CF_PRESETS[] = {
  { "Off", CF_GAME, 0, 0, NULL, 0 },
  { "Vice Neon", CF_GAME, 0x31ff0742u, 10, NULL, 0 },
  { "Miami Pink", CF_GAME, 0x1ed22753u, 8, NULL, 0 },
  { "Mexico Filter", CF_VARS, 0, 10, CF_V_MEXICO, CF_NV(CF_V_MEXICO) },
  { "Golden Hour", CF_GAME, 0xbe2a1262u, 10, NULL, 0 },
  { "Synthwave", CF_GAME, 0x4c573bf2u, 10, NULL, 0 },
  { "Noir", CF_GAME, 0x4d59e4ecu, 10, NULL, 0 },
  { "Old Film", CF_GAME, 0x01057e68u, 10, NULL, 0 },
  { "Night Vision", CF_GAME, 0xcbb5568au, 10, NULL, 0 },
  { "Bleach", CF_VARS, 0, 10, CF_V_BLEACH, CF_NV(CF_V_BLEACH) },
  { "Cold Blue", CF_VARS, 0, 10, CF_V_COLD, CF_NV(CF_V_COLD) },
  { "Matrix", CF_VARS, 0, 10, CF_V_MATRIX, CF_NV(CF_V_MATRIX) },
};
#define CF_N (int)(sizeof CF_PRESETS / sizeof CF_PRESETS[0])
/* ---- Color filter rows (VI-PATCH tab, payload only): one of the game's own timecycle modifiers as a live color look,
   through the per-frame override slot. Steps aside while the game holds the slot (colorfilter.h). */
#define CFCFG DIR_ "/colorfilter.txt"
static struct cf_state g_cf; static struct cf_ui g_cfu; static int32_t g_cf_idx[CF_N];
static int g_cf_ready, g_cf_n_last, g_cf_err, g_cf_tries, g_cf_miss; static int64_t g_cf_try, g_cf_note_at;
static int32_t g_cf_host; static uint64_t g_cf_hobj; static int g_cf_loaded;   /* own presets: host modifier, preset on it */
static int cf_prd(void *c, uint64_t va, void *b, size_t n) { (void)c; return phys_rw(va, b, n, 0); }
static int cf_pwr(void *c, uint64_t va, const void *b, size_t n) { (void)c; return phys_rw(va, (void *)b, n, 1); }
static void cf_reset(void) {
    g_cf = (struct cf_state){ CF_OFF, -1, -1 }; memset(&g_cfu, 0, sizeof g_cfu);
    g_cf_ready = 0; g_cf_n_last = -1; g_cf_err = 0; g_cf_try = 0;
    g_cf_tries = 0; g_cf_miss = 0; g_cf_note_at = 0;
    g_cf_host = -1; g_cf_hobj = 0; g_cf_loaded = -1;
}
/* game and own presets: own ones need the host modifier (colorfilter.h) and the own memory block for its params */
static int cf_resolve_all(const struct cf_mem *m) {
    if (!g_own || cf_host_find(m, &g_cf_host, &g_cf_hobj)) g_cf_host = -1;
    g_cf_loaded = -1;
    return cf_resolve(m, CF_PRESETS, CF_N, g_cf_idx, g_cf_host);
}
static void cf_cfg_load(uint32_t *p, uint32_t *s) {
    char b[512]; size_t n = 0; FILE *f = fopen(CFCFG, "r");
    if (f) { n = fread(b, 1, sizeof b - 1, f); fclose(f); }
    b[n] = 0;
    if (cf_cfg_parse(b, p, s)) { *p = 0; *s = 0; }
    if (*p >= (uint32_t)CF_N) *p = 0;
    if (*s > 10) *s = 10;
}
static void cf_cfg_save(uint32_t p, uint32_t s) {
    char b[256]; FILE *f = fopen(CFCFG, "w");
    if (!f) { lg("Color filter: cannot write " CFCFG); return; }
    cf_cfg_format(b, sizeof b, p, s); fputs(b, f); fclose(f);
}
static void cf_tick(void) {
    if (!g_game) return;
    struct cf_mem m = { cf_prd, cf_pwr, NULL, g_base };
    int rows = row_here(CFROW_TITLE_0, joaat_l("vip_color_filter")) && row_here(CFROW_TITLE_1, joaat_l("vip_filter_strength"));
    g_cf_miss = rows ? 0 : g_cf_miss + 1;
    if (g_cf_miss >= 3) { cf_step(&m, &g_cf, -1, 0.0f); return; }
    if (!rows) return;                       /* a missed read: keep the filter as it is */
    int64_t t = now_ms();
    if (t >= g_cf_try) {                     /* once a second: modifier table stable for 1 s, then the presets */
        g_cf_try = t + 1000;
        int n = cf_mods_count(&m);
        if (!g_cf_ready) {
            if (g_own_pending) return;                       /* own presets need the own memory block: made first */
            g_cf_tries++;
            if (n <= 0 || n != g_cf_n_last) {
                g_cf_n_last = n;
                if (g_cf_tries == 60) { lg("Color filter: modifier table not ready after 60 s"); notify("Color filter not ready"); }
                return;
            }
            int ok = cf_resolve_all(&m);
            if (ok < CF_N - 1 && g_cf_tries < 30) return;       /* table may still be filling: try again */
            lg("Color filter: %d modifiers, %d of %d presets found, host modifier %d", n, ok, CF_N - 1, g_cf_host);
            for (int i = 1; i < CF_N; i++) if (g_cf_idx[i] < 0) {
                if (CF_PRESETS[i].kind == CF_VARS) lg("  preset '%s' not available: no empty modifier to put it on", CF_PRESETS[i].name);
                else lg("  preset '%s' (%08x) not found", CF_PRESETS[i].name, CF_PRESETS[i].hash);
            }
            uint32_t p, s; cf_cfg_load(&p, &s);  /* the game does not keep our rows: put the player's choice back */
            phys_rw(g_base + CFROW_VAL_0, &p, 4, 1); phys_rw(g_base + CFROW_VAL_1, &s, 4, 1);
            lg("Color filter: restored preset %u strength %u", p, s);
            if (cf_adopt(&m, &g_cf, g_cf_idx, CF_N)) lg("Color filter: took back the filter left in the slot (modifier %d)", g_cf.idx);
            g_cf_ready = 1;
        } else if (n > 0 && n != g_cf_n_last) {             /* table rebuilt (e.g. a load): indices may have moved */
            g_cf_n_last = n;
            int ok = cf_resolve_all(&m);
            lg("Color filter: modifier table changed (%d), %d of %d presets found", n, ok, CF_N - 1);
        }
    }
    if (!g_cf_ready) return;
    uint32_t p = 0, s = 0;
    if (phys_rw(g_base + CFROW_VAL_0, &p, 4, 0) || phys_rw(g_base + CFROW_VAL_1, &s, 4, 0)) return;
    uint32_t p0 = p, s0 = s;
    int f = cf_ui_update(&g_cfu, &p, &s, t, CF_N);
    if (p != p0) phys_rw(g_base + CFROW_VAL_0, &p, 4, 1);
    if (s != s0) phys_rw(g_base + CFROW_VAL_1, &s, 4, 1);
    if (f & (CF_UI_PRESET | CF_UI_STRENGTH)) {
        g_cf_note_at = t + 500;              /* one notification once the row stops moving */
        lg("Color filter row: preset %u (%s) strength %u", p, CF_PRESETS[p].name, s);
    }
    if (g_cf_note_at && t >= g_cf_note_at) {
        g_cf_note_at = 0;
        if (!p) notify("Color filter: Off");
        else if (g_cf_idx[p] < 0) notify("Color filter: %s not available", CF_PRESETS[p].name);
        else notify("Color filter: %s %u%%", CF_PRESETS[p].name, cf_strength(CF_PRESETS, CF_N, p, s) * 10);
    }
    if (f & CF_UI_SAVE) cf_cfg_save(p, s);
    if (p && CF_PRESETS[p].kind == CF_VARS && g_cf_idx[p] >= 0 && g_cf_loaded != (int)p) {
        if (cf_host_set(&m, g_cf_hobj, CF_PRESETS[p].vars, CF_PRESETS[p].nvars)) { lg("Color filter: host not writable"); return; }
        g_cf_loaded = (int)p;
    }
    int ev = cf_step(&m, &g_cf, p ? g_cf_idx[p] : -1, (float)cf_strength(CF_PRESETS, CF_N, p, s) / 10.0f);
    if (ev == CF_EV_YIELD) lg("Color filter: the game uses the slot (modifier %d), stepping aside", g_cf.game_idx);
    else if (ev == CF_EV_RESUME) lg("Color filter: slot free again, filter back on");
    else if (ev == CF_EV_ERR) { if (!g_cf_err) lg("Color filter: override slot not readable / writable"); g_cf_err = 1; }
    else g_cf_err = 0;
}
static void rows_tick(void) {
    vip_rows_tick(code_is(0x151bf25u, "e9d6e4a407cccc"));   /* Weather fix 3.3 site in place */
    tog_tick();
    uw_tick();
    mb_tick();
    hz_tick();
    fc_tick();
    gy_tick();
    rc_tick();
}
/* ------------------------------------------------------------ resident loop: fov.txt, with or without the game */
/* once a second: read fov.txt and (game running + cave present) write a new value */
/* once a second while the game runs: make the own memory block once the game has finished starting (timecycle modifier
   table filled and the same count two seconds running), then apply the enabled patches that live in it */
static void own_tick(void) {
    static int last_n = -1;
    if (!g_own_pending) { last_n = -1; return; }
    struct cf_mem m = { cf_prd, cf_pwr, NULL, g_base };
    int n = cf_mods_count(&m);
    if (n <= 0 || n != last_n) { last_n = n; return; }
    int r = own_ensure(g_pid, g_base);
    if (r < 0) return;                                  /* libkernel not there yet (cannot happen this late): again */
    g_own_pending = 0; last_n = -1;
    int ng = sizeof GROUPS / sizeof GROUPS[0], ok = 0, bad = 0;
    for (int i = 0; i < ng; i++) {
        const struct pgroup *g = &GROUPS[i];
        if (!g_on[i] || !in_own(g)) continue;
        int st = g_own ? group_state(g_base, g) : S_FAIL;
        if (st == S_DONE) { lg("%s: already in place (own memory block)", g->name); continue; }
        if (st != S_ORIG || apply_group(g_base, g)) { lg("%s: SKIPPED (own memory block %s, state %d)", g->name, g_own ? "there" : "not made", st); bad++; continue; }
        lg("%s: applied (own memory block)", g->name); ok++;
    }
    if (ok) memset(g_tog_last, 0xff, sizeof g_tog_last);   /* VI-PATCH rows show the new state (Gyro Aim row: on) */
    if (bad) notify("%d patches could not be added (see payload.log)", bad);
}
static void fov_tick(void) {
    int t, p;
    fpfov_tick();                            /* VI-PATCH > Camera > First Person FOV row -> g_fp_pct (100 = Off) */
    radvol_tick();                           /* VI-PATCH > Experimental > Radio Volume row -> player "vol N" */
    fov_read(&t, &p);
    if (g_game) rows_tick();
    /* third-person FOV menu row removed (user 2026-11-29: value not stable); third person follows fov.txt only */
    if (!g_game || !g_cave || (t == g_mem_t && p == g_mem_p)) return;
    int first = !g_mem_t, tch = t != g_mem_t;
    if (!fov_write(t, p)) {
        if (!first && tch) notify("FOV %d%%", t);   /* fov.txt edit while playing (the FP row notifies itself) */
        lg("FOV: third person %d%%, first person %d%%", t, p);
    } else { g_mem_t = t; g_mem_p = p; }                           /* failed: do not retry every second */
}
/* game running: follow fov.txt until the game closes. The view cave is checked every 5 s; values are
   written only while the FOV group bytes are exactly ours (our group, or the XML FOV / Ultrawide v0.4 entries).
   Any other content there (e.g. the v1 slider test cave) = nothing is written. */
static void game_loop(pid_t pid, uint64_t base, const struct pgroup *fovg) {
    int64_t cave_at = 0;
    g_pid = pid; g_base = base; g_game = 1; g_cave = 0; g_mem_t = g_mem_p = 0; g_own_last = 0xffffffffu; memset(g_tog_last, 0xff, sizeof g_tog_last); g_uw_last = -1; g_mb_on = -1; g_mb_saved = 0; g_hz_state = 0; g_hz_nre = 0; g_pad_state = 0; g_hz_arms = 0; g_rows_reset = 0; g_wx_last = 0; g_td_last = 0; g_sn_last = 0; g_fc_init = 0; g_gy_init = 0;
    g_gyr_last = -1; g_fpfov_last = -1; g_rv_last = -1;   /* new game: the rows start empty, put the saved values back */
    g_rc_state = 0; g_rc_stable = 0; g_rc_obj = 0; g_rc_play = 0; g_rc_cap = 0; g_ri = 0; g_ri_target = 0xFFFF; g_ri_st = 0; g_ri_blank = 0; g_lbl_obj = 0; g_lbl_orig = 0; g_lbl_last[0] = 0; g_lbl_pre = 0; g_lbl_on = 0; g_ri_iconkey = 0;
    /* vi-ytm 2.0 (console 2026-12-10: the game restarted with the radio running and the wheel showed Miami YT instead of
       the podcast's cover): a new game starts with no textures of ours (the old game's are gone with it), and the last
       picture the player handed over is made again for it (the player only sends one when what plays changes). */
    ic_reset(); pthread_mutex_lock(&g_icp_m); if (g_icp_key[0]) g_icp = 1; pthread_mutex_unlock(&g_icp_m);
    lv_reset(); memset(g_rbm, 0, sizeof g_rbm); g_rbm_dirty = 1; g_lv_mute = 0xFFFF; g_lv_blankhop = 0;
    cf_reset();
    for (;;) {
        int64_t t0 = now_ms();
        if (find_game() != g_pid) break;
        if (fovg && t0 >= cave_at) {
            cave_at = t0 + 5000;
            int c = group_state(g_base, fovg) == S_DONE;
            if (c != g_cave) lg(c ? "FOV: view cave present, following " FOVCFG : "FOV: view cave not present, nothing is written");
            g_cave = c;
        }
        own_tick();
        fov_tick();
        int alive = 1;
        int64_t fast_at = now_ms() + 250, cf_at = 0;
        for (int64_t wait; (wait = t0 + 1000 - now_ms()) > 0;) {   /* pad every 50 ms, Color filter every 100 ms, rc_fast every 250 ms */
            usleep((useconds_t)(wait < 50 ? wait : 50) * 1000);
            if (proc_cr3(g_pid) != g_cr3) { alive = 0; break; }   /* game gone: never walk its freed page tables */
            rc_pad();
            if (g_game && g_rc_state == 2 && g_ri == 1) ri_label();   /* new song text within 50 ms (was 250 ms) */
            lv_tick();
            ic_follow();
            if (now_ms() >= cf_at) { cf_at = now_ms() + 100; cf_tick(); }
            if (now_ms() >= fast_at) { fast_at = now_ms() + 250; rc_fast(); }
        }
        if (!alive) break;
    }
    g_game = g_cave = 0; g_mem_t = g_mem_p = 0; g_own = g_own_pending = 0;
    if (g_rc_play) { player_cmd("pause"); g_rc_play = 0; lg("Radio: game closed while Custom played: player pause"); }
    lg("Miami Simulator closed: waiting for the next launch");
}
/* game not running: wait for it (checked every 20 ms, as before, so Skip intro logos is in time) */
static pid_t wait_game(void) {
    int64_t next = 0;
    for (;;) {
        pid_t pid = find_game();
        if (pid > 0) return pid;
        if (now_ms() >= next) { next = now_ms() + 1000; fov_tick(); }
        usleep(20000);
    }
}

/* patch the game that just started (or was already running); returns its eboot base, 0 = not reachable */
static uint64_t patch_game(pid_t pid, int n) {
    uint64_t base = 0;
    for (int i = 0; i < 4000 && !(base = eboot_base(pid)); i++) usleep(5000);
    for (int i = 0; i < 1000 && !(g_cr3 = game_cr3(pid)); i++) usleep(10000);
    lg("game pid %d base 0x%llx cr3 %llx", pid, (unsigned long long)base, (unsigned long long)g_cr3);
    if (!base || !g_cr3) { notify("could not reach the game"); return 0; }
    /* own memory block: made later by own_tick, always (Gyro aim can be switched on live from its row, Color filter's
       own presets use it); patches that live in it are applied then */
    g_own = 0; g_own_pending = 1;

    int ok = 0, already = 0, skipped = 0, later = 0;
    int st[32];
    /* wait until the code is loaded: every group either original or already patched (max 60 s) */
    for (int t = 0; t < 3000; t++) {
        int ready = 1;
        for (int i = 0; i < n; i++) { if (!g_on[i] || (in_own(&GROUPS[i]) && !g_own)) continue; st[i] = group_state(base, &GROUPS[i]); if (st[i] == S_FAIL || st[i] == S_MIXED) ready = 0; }
        if (ready) break;
        usleep(20000);
    }
    for (int i = 0; i < n; i++) {
        const struct pgroup *g = &GROUPS[i];
        if (!g_on[i]) continue;
        if (g->l == gV) {                 /* FOV and Ultrawide share the projection hook: Ultrawide wins */
            int uw = 0;
            for (int j = 0; j < n; j++) if (g_on[j] && (GROUPS[j].l == gW21 || GROUPS[j].l == gW32)) uw = 1;
            if (uw) { lg("%s: off (an Ultrawide patch is on; they can't be used together)", g->name); continue; }
        }
        if (in_own(g)) { lg("%s: later, once the game has started (own memory block)", g->name); later++; continue; }
        if (g->l == g_names && base != 0x400000) { lg("%s: SKIPPED (eboot base is not 0x400000)", g->name); skipped++; continue; }
        if (st[i] == S_ORIG) st[i] = group_state(base, g);   /* re-check: an earlier patch may share these bytes */
        if (st[i] == S_DONE) { lg("%s: already in place", g->name); already++; continue; }
        if (st[i] != S_ORIG) { lg("%s: SKIPPED (bytes are not 01.002.001 originals, state %d)", g->name, st[i]); skipped++; continue; }
        if (apply_group(base, g)) { skipped++; continue; }
        lg("%s: applied", g->name); ok++;
        if (g->l == gNB) {                     /* No Bloom alone needs No lens flare's force line (shared) */
            struct pgroup f = { "", 0, 1, &gL[2] };
            if (group_state(base, &f) == S_ORIG && !apply_group(base, &f)) lg("No Bloom: force line added");
        }
        if (!strcmp(g->name, "60 FPS") || !strcmp(g->name, "40 FPS")) {   /* game already running: refresh the frame time it computed at 30 */
            uint32_t us = 1000000 / (g->name[0] == '4' ? 40 : FPS);
            phys_rw(base + 0xe3be220, &us, 4, 1);
            if (g->name[0] == '4') { uint8_t lock = 3; phys_rw(base + 0xe7bbb08, &lock, 1, 1); }   /* 3 vblanks at 120 Hz = 40 */
        }
    }
    if (skipped) notify("%d patches applied, %d skipped (see /data/vi-patch/payload.log)", ok + already, skipped);
    else notify("%d patches applied", ok + already);
    lg("done: %d applied, %d already, %d skipped, %d later", ok, already, skipped, later);
    return base;
}

#include <sys/time.h>
int main(void) {
    struct sockaddr_in sa; int lock = socket(AF_INET, SOCK_DGRAM, 0);
    memset(&sa, 0, sizeof sa); sa.sin_family = AF_INET; sa.sin_port = htons(LOCK_PORT);
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (lock < 0 || bind(lock, (struct sockaddr *)&sa, sizeof sa)) { notify("already running"); return 1; }
    syscall(SYS_thr_set_name, -1, "vi-patch.elf");
    mkdir(DIR_, 0777);
    g_log = fopen(DIR_ "/payload.log", "w");
    lg("VI-Patch Payload v%s fw %08x", VERSION, kernel_get_fw_version());

    int ng = sizeof GROUPS / sizeof GROUPS[0];
    const struct pgroup *fovg = NULL;
    for (int i = 0; i < ng; i++) if (!strcmp(GROUPS[i].name, "FOV")) fovg = &GROUPS[i];
    load_config(ng);
    for (int i = 0; i < ng; i++) lg("%s=%d", GROUPS[i].name, g_on[i]);
    if (hz_wanted() && !access(DIR_ "/hfr_shellcore.on", F_OK)) hfr_shellcore();   /* ShellCore HFR port: opt-in only (file hfr_shellcore.on) */       /* 120 Hz: let ShellCore keep the app's 120 Hz mode (PS Patch System port) */
    int ft, fp; fov_read(&ft, &fp);          /* writes a default fov.txt if there is none */
    lg("fov.txt: %d%% / %d%%", ft, fp);
    player_start();                          /* radio player (own process), when music exists */
    player_cmd("pause");                     /* an already running player may still be playing */

    /* stays running until the console is turned off or rest mode ends the process: every Miami Simulator launch is
       patched again, and fov.txt is followed while the game runs */
    pid_t pid = find_game();
    if (pid < 0) notify("ready. Start Miami Simulator now.");
    for (;;) {
        if (pid < 0) {
            pid = wait_game();
            load_config(ng);                 /* the game just started: read vipatch.txt again (edited while we waited) */
            for (int i = 0; i < ng; i++) lg("now %s=%d", GROUPS[i].name, g_on[i]);
            player_restart();                /* rescan: music added / USB plugged in while we waited */
        }
        if (hz_wanted() && !kill(pid, SIGSTOP)) {   /* early, before the game opens the screen / sets up memory */
            g_pid = pid; g_cr3 = 0;
            if (hz_wanted()) hz_install(pid);          /* 120 Hz: hook sceVideoOutOpen */
            kill(pid, SIGCONT);
        }
        uint64_t base = patch_game(pid, ng);
        game_loop(pid, base, base ? fovg : NULL);
        pid = -1;
    }
}
