#pragma once
// mem.h - reads the game through pagemap + kcore, no ptrace involved.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <dirent.h>
#include <ctype.h>
#include <elf.h>

#define PAGE 0x1000ULL

struct Mem {
    int   kcore = -1;
    int   pagemap = -1;
    int   phn = 0;
    int   phSorted = 0;
    Elf64_Phdr ph[128];
    pid_t pid = 0;
    uint64_t base = 0;

    // vpn -> physical page
    static constexpr int PTC_BITS = 15;
    static constexpr int PTC_SIZE = 1 << PTC_BITS;
    static constexpr int PTC_WAYS = 8;
    struct PTEntry { uint64_t vpn; uint64_t pa; };
    PTEntry *pt = nullptr;
};

static inline int mem_is_num(const char *s) {
    if (!*s) return 0;
    for (; *s; s++) if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}

static inline pid_t mem_find_pid(const char *needle) {
    DIR *d = opendir("/proc");
    if (!d) return -1;
    struct dirent *e;
    pid_t found = -1;
    while ((e = readdir(d))) {
        if (!mem_is_num(e->d_name)) continue;
        char p[512];
        snprintf(p, sizeof p, "/proc/%s/maps", e->d_name);
        FILE *fp = fopen(p, "r");
        if (!fp) continue;
        char ln[4096];
        while (fgets(ln, sizeof ln, fp))
            if (strstr(ln, needle)) { found = (pid_t)atoi(e->d_name); break; }
        fclose(fp);
        if (found > 0) break;
    }
    closedir(d);
    return found;
}

static inline uint64_t mem_find_base(pid_t pid) {
    char p[64], ln[4096];
    snprintf(p, sizeof p, "/proc/%d/maps", pid);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    uint64_t best = 0;
    while (fgets(ln, sizeof ln, f)) {
        uint64_t s, e, off;
        char perms[8], dev[16], path[2048] = {0};
        unsigned long ino;
        int k = sscanf(ln, "%lx-%lx %7s %lx %15s %lu %2047s", &s, &e, perms, &off, dev, &ino, path);
        if (k < 6) continue;
        if (strchr(perms, 'x') && strstr(path, "wine-mapping")) {
            if (!best || s < best) best = s;
        }
    }
    fclose(f);
    return best ? (best & ~0xFFFFULL) : 0;
}

static inline int mem_open(struct Mem *m, const char *needle) {
    m->pid = mem_find_pid(needle);
    if (m->pid <= 0) return -1;
    m->base = mem_find_base(m->pid);
    if (!m->base) return -2;

    char p[64];
    snprintf(p, sizeof p, "/proc/%d/pagemap", m->pid);
    m->pagemap = open(p, O_RDONLY);
    if (m->pagemap < 0) return -3;

    m->kcore = open("/proc/kcore", O_RDONLY);
    if (m->kcore < 0) return -4;

    Elf64_Ehdr eh;
    if (pread(m->kcore, &eh, sizeof eh, 0) != (ssize_t)sizeof eh) return -5;
    if (memcmp(eh.e_ident, ELFMAG, 4)) return -6;
    m->phn = eh.e_phnum > 128 ? 128 : eh.e_phnum;
    if (pread(m->kcore, m->ph, sizeof(Elf64_Phdr) * m->phn, eh.e_phoff)
        != (ssize_t)(sizeof(Elf64_Phdr) * m->phn)) return -7;

    m->phSorted = 1;
    for (int i = 1; i < m->phn; i++)
        if (m->ph[i].p_paddr < m->ph[i - 1].p_paddr) { m->phSorted = 0; break; }

    if (!m->pt) {
        m->pt = (Mem::PTEntry *)malloc(sizeof(Mem::PTEntry) * Mem::PTC_SIZE);
        if (!m->pt) return -8;
        memset(m->pt, 0xFF, sizeof(Mem::PTEntry) * Mem::PTC_SIZE);   // ~0 = empty slot
    }
    return 0;
}

// pages get remapped, called on a timer
static inline void mem_cache_reset(struct Mem *m) {
    if (!m->pt) return;
    memset(m->pt, 0xFF, sizeof(Mem::PTEntry) * Mem::PTC_SIZE);
}

static inline int pt_get(struct Mem *m, uint64_t vpn, uint64_t *pa) {
    uint64_t h = (vpn * 0x9E3779B97F4A7C15ULL) >> (64 - Mem::PTC_BITS);
    for (int i = 0; i < Mem::PTC_WAYS; i++) {
        Mem::PTEntry &e = m->pt[(h + (uint64_t)i) & (Mem::PTC_SIZE - 1)];
        if (e.vpn == vpn) { *pa = e.pa; return 1; }
        if (e.vpn == ~0ULL) return 0;
    }
    return 0;
}

static inline void pt_put(struct Mem *m, uint64_t vpn, uint64_t pa) {
    uint64_t h = (vpn * 0x9E3779B97F4A7C15ULL) >> (64 - Mem::PTC_BITS);
    int victim = (int)((h + Mem::PTC_WAYS - 1) & (Mem::PTC_SIZE - 1));
    for (int i = 0; i < Mem::PTC_WAYS; i++) {
        Mem::PTEntry &e = m->pt[(h + (uint64_t)i) & (Mem::PTC_SIZE - 1)];
        if (e.vpn == vpn) { e.pa = pa; return; }
        if (e.vpn == ~0ULL) { e.vpn = vpn; e.pa = pa; return; }
    }
    m->pt[victim].vpn = vpn;
    m->pt[victim].pa = pa;
}

static inline uint64_t mem_va2pa(struct Mem *m, uint64_t v) {
    if (m->pagemap < 0) return 0;
    uint64_t vpn = v >> 12, pa;
    if (m->pt && pt_get(m, vpn, &pa))
        return pa | (v & (PAGE - 1));

    uint64_t e = 0;
    if (pread(m->pagemap, &e, 8, (off_t)(vpn * 8)) != 8) return 0;
    if (!(e >> 63)) return 0;                 // not resident
    if (e & (1ULL << 62)) return 0;           // swapped
    uint64_t pfn = e & ((1ULL << 55) - 1);
    if (!pfn) return 0;
    pa = pfn << 12;
    if (m->pt) pt_put(m, vpn, pa);
    return pa | (v & (PAGE - 1));
}

static inline int ph_find(struct Mem *m, uint64_t phys, uint64_t len) {
    if (m->phSorted) {
        int lo = 0, hi = m->phn - 1;
        while (lo <= hi) {
            int mid = (lo + hi) >> 1;
            Elf64_Phdr *h = &m->ph[mid];
            if (h->p_type != PT_LOAD || h->p_paddr == 0xffffffffffffffffULL) return -1;
            if (phys < h->p_paddr) hi = mid - 1;
            else if (phys >= h->p_paddr + h->p_filesz) lo = mid + 1;
            else return (phys + len <= h->p_paddr + h->p_filesz) ? mid : -1;
        }
        return -1;
    }
    for (int i = 0; i < m->phn; i++) {
        Elf64_Phdr *h = &m->ph[i];
        if (h->p_type != PT_LOAD || h->p_paddr == 0xffffffffffffffffULL) continue;
        if (phys >= h->p_paddr && phys + len <= h->p_paddr + h->p_filesz) return i;
    }
    return -1;
}

static inline ssize_t mem_phys_read(struct Mem *m, uint64_t phys, void *buf, size_t len) {
    int i = ph_find(m, phys, len);
    if (i < 0) {
        for (int k = 0; k < m->phn; k++) {
            Elf64_Phdr *h = &m->ph[k];
            if (h->p_type != PT_LOAD || h->p_paddr == 0xffffffffffffffffULL) continue;
            if (phys >= h->p_paddr && phys < h->p_paddr + h->p_filesz) {
                size_t avail = (size_t)(h->p_paddr + h->p_filesz - phys);
                if (avail < len) len = avail;
                i = k;
                break;
            }
        }
    }
    if (i < 0) { errno = EFAULT; return -1; }
    Elf64_Phdr *h = &m->ph[i];
    off_t off = (off_t)(h->p_offset + (phys - h->p_paddr));
    return pread(m->kcore, buf, len, off);
}

// coalesce physically contiguous pages into one pread
static inline ssize_t mem_rd(struct Mem *m, uint64_t va, void *buf, size_t len) {
    uint8_t *out = (uint8_t *)buf;
    size_t done = 0;
    while (done < len) {
        uint64_t a = va + done;
        size_t ch = PAGE - (a & (PAGE - 1));
        if (ch > len - done) ch = len - done;
        uint64_t pa = mem_va2pa(m, a);
        if (!pa) { if (done) return (ssize_t)done; errno = EFAULT; return -1; }

        size_t run = ch;
        while (done + run < len) {
            uint64_t na = va + done + run;              // page aligned
            uint64_t npa = mem_va2pa(m, na);
            if (!npa || npa != pa + run) break;
            size_t nch = PAGE;
            if (nch > len - done - run) nch = len - done - run;
            run += nch;
        }

        ssize_t r = mem_phys_read(m, pa, out + done, run);
        if (r <= 0) { if (done) return (ssize_t)done; errno = EIO; return -1; }
        done += (size_t)r;
        if ((size_t)r < run) return (ssize_t)done;
    }
    return (ssize_t)done;
}

template <typename T>
static inline T rd(struct Mem *m, uint64_t va) {
    T v{};
    mem_rd(m, va, &v, sizeof(T));
    return v;
}

static inline uint64_t rd64(struct Mem *m, uint64_t va) { return rd<uint64_t>(m, va); }
static inline uint32_t rd32(struct Mem *m, uint64_t va) { return rd<uint32_t>(m, va); }
static inline float    rdF (struct Mem *m, uint64_t va) { return rd<float>(m, va); }

// resident check, pagemap only
static inline int mem_present(struct Mem *m, uint64_t va) {
    if (va < 0x10000ULL || va >= 0x0000800000000000ULL) return 0;
    return mem_va2pa(m, va) != 0;
}

static inline int mem_readable(struct Mem *m, uint64_t va) {
    uint8_t b;
    return mem_rd(m, va, &b, 1) == 1;
}

static inline int ptr_ok(struct Mem *m, uint64_t p) {
    return mem_present(m, p);
}
