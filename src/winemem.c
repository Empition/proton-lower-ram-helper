/*
 * winemem - lets the processes of a Windows program share their program files under Wine and Proton
 *
 * Windows programs are linked with parts that do not start at a page boundary in the file. Wine cannot map those,
 * so it reads them with pread() into private memory of every process. Browser based programs have 5 to 10 processes
 * and a program file of 200 to 400 MB, so that adds up to gigabytes.
 *
 * This library is loaded with LD_PRELOAD. It answers exactly these reads with a private mapping of a page aligned copy
 * in the Wine prefix. Pages that nobody changes exist once in memory, for all processes. Nothing in Wine is changed.
 * On every doubt it does what Wine would have done.
 *
 * Copyright (c) 2026 Empition and the Proton Lower RAM Helper contributors. Licence: see LICENSE
 *
 * Games with anti-cheat are left alone.
 * Off: WINEMEM=0   Messages: WINEMEM_LOG=1
 */
#define _GNU_SOURCE
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <link.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#define PAGE 4096ul
#define SMALLEST_READ (256 * 1024ul)     /* smaller parts are not worth a file */
#define SMALLEST_CLEAR (1024 * 1024ul)   /* one byte per page: a reservation of 4 GB */

static ssize_t real_pread( int fd, void *buf, size_t n, off64_t pos )
{
#ifdef __i386__
    return syscall( SYS_pread64, fd, buf, n, (long)(pos & 0xffffffff), (long)(pos >> 32) );
#else
    return syscall( SYS_pread64, fd, buf, n, pos );
#endif
}

/* direct kernel calls, so that one file works with old and new glibc versions */
static int k_stat( int dir, const char *name, struct stat64 *st, int flags )
{
#ifdef __i386__
    return syscall( SYS_fstatat64, dir, name, st, flags );
#else
    return syscall( SYS_newfstatat, dir, name, st, flags );
#endif
}
static int k_fstat( int fd, struct stat64 *st ) { return k_stat( fd, "", st, AT_EMPTY_PATH ); }

/* Kept out on purpose: games with an online mode and their own protection, without an anti-cheat folder that has_anticheat() could find.
 * RDR2 starts with this library loaded (tested), GTA V is not tested.
 * More names: WINEMEM_SKIP="One.exe;Two.exe" */
static int is_skipped( void )
{
    static const char known[] = "RDR2.exe;PlayRDR2.exe;GTA5.exe;GTA5_Enhanced.exe;PlayGTAV.exe";
    const char *lists[2] = { known, getenv( "WINEMEM_SKIP" ) };
    char buf[4096], *arg = buf;
    int fd = open( "/proc/self/cmdline", O_RDONLY | O_CLOEXEC );
    ssize_t n = fd < 0 ? 0 : read( fd, buf, sizeof(buf) - 1 );
    if (fd >= 0) close( fd );
    if (n <= 0) return 0;
    buf[n] = 0;
    for (int i = 0; i < 4 && arg < buf + n; i++, arg += strlen( arg ) + 1)      /* wine64-preloader, wine64, the program */
    {
        const char *name = arg;
        size_t len;
        for (const char *c = arg; *c; c++) if (*c == '/' || *c == '\\') name = c + 1;
        if (!(len = strlen( name ))) continue;
        for (int l = 0; l < 2; l++)
            for (const char *e = lists[l]; e && *e; e = strchr( e, ';' ) ? strchr( e, ';' ) + 1 : NULL)
                if (!strncasecmp( e, name, len ) && (!e[len] || e[len] == ';')) return 1;
    }
    return 0;
}

static int is_on( void )
{
    static int on = -1;
    if (on < 0)
    {
        const char *e = getenv( "WINEMEM" );
        on = !(e && e[0] == '0') && geteuid() == getuid() && !is_skipped();
    }
    return on;
}

static void say( const char *fmt, ... )
{
    static int log = -1;
    char line[512];
    va_list args;
    int n;
    if (log < 0) log = getenv( "WINEMEM_LOG" ) != NULL;
    if (!log) return;
    va_start( args, fmt );
    n = vsnprintf( line, sizeof(line), fmt, args );
    va_end( args );
    if (n > 0) (void)!write( 2, line, n < (int)sizeof(line) ? n : (int)sizeof(line) - 1 );
}

/* Wine's ntdll.so: where it is loaded */
struct module { uintptr_t addr, base; const ElfW(Dyn) *dyn; };

static int look_at_module( struct dl_phdr_info *info, size_t size, void *arg )
{
    struct module *m = arg;
    const char *name = info->dlpi_name ? strrchr( info->dlpi_name, '/' ) : NULL;
    int inside = 0;
    (void)size;
    if (!name || strcmp( name + 1, "ntdll.so" )) return 0;
    for (int i = 0; i < info->dlpi_phnum; i++)
    {
        const ElfW(Phdr) *ph = &info->dlpi_phdr[i];
        uintptr_t start = info->dlpi_addr + ph->p_vaddr;
        if (ph->p_type == PT_LOAD && m->addr >= start && m->addr < start + ph->p_memsz) inside = 1;
        if (ph->p_type == PT_DYNAMIC) m->dyn = (const void *)start;
    }
    m->base = info->dlpi_addr;
    return inside;
}

/* is this address inside Wine's ntdll.so? */
static int from_ntdll( const void *addr, struct module *m )
{
    static uintptr_t good;               /* the caller is always the same place */
    m->addr = (uintptr_t)addr;
    m->dyn = NULL;
    if (m->addr == __atomic_load_n( &good, __ATOMIC_ACQUIRE )) return 1;
    if (dl_iterate_phdr( look_at_module, m ) != 1) return 0;
    __atomic_store_n( &good, m->addr, __ATOMIC_RELEASE );
    return 1;
}

/* ---- games with anti-cheat: stay out ---- */

/* Is there an anti-cheat folder or file beside the program, or in one of the three folders above it? */
static int has_anticheat( int fd )
{
    static const char *const names[] = { "BattlEye", "EasyAntiCheat", "EasyAntiCheat_EOS", "AntiCheatExpert", "EAAntiCheat.GameServiceLauncher.exe" };
    char link[40], path[1024], *slash;
    ssize_t n;
    int up;

    snprintf( link, sizeof(link), "/proc/self/fd/%d", fd );
    if ((n = readlink( link, path, sizeof(path) - 64 )) <= 0) return 0;
    path[n] = 0;
    for (up = 0; up < 4 && (slash = strrchr( path, '/' )) && slash != path; up++)
    {
        size_t len = slash - path;
        if (len > 8 && !strcmp( slash - 8, "/drive_c" )) break;
        for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        {
            strcpy( slash + 1, names[i] );
            if (!access( path, F_OK )) return 1;
        }
        *slash = 0;
    }
    return 0;
}

static int stay_out( int fd )
{
    static int out;                      /* once for the whole process */
    if (out) return 1;
    if (!has_anticheat( fd )) return 0;
    out = 1;
    say( "winemem: game with anti-cheat, doing nothing here\n" );
    return 1;
}

/* ---- the big program files ---- */

static int copy_all( int from, int to, size_t n, off64_t pos )
{
    static char buffer[256 * 1024];      /* only used with Wine's own lock held; guarded below as well */
    size_t done = 0;
    while (done < n)
    {
        ssize_t r = real_pread( from, buffer, n - done < sizeof(buffer) ? n - done : sizeof(buffer), pos + done );
        if (r <= 0) return 0;
        for (ssize_t w = 0; w < r;)
        {
            ssize_t k = write( to, buffer + w, r - w );
            if (k <= 0) return 0;
            w += k;
        }
        done += r;
    }
    return 1;
}

/* copies that no program used for 30 days belong to old versions */
static void remove_old( const char *prefix )
{
    char dir[600], buf[4096];
    int d, n;
    snprintf( dir, sizeof(dir), "%s/.winemem", prefix );
    if ((d = open( dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC )) < 0) return;
    while ((n = syscall( SYS_getdents64, d, buf, sizeof(buf) )) > 0)
        for (int i = 0; i < n;)
        {
            unsigned short len = *(unsigned short *)(buf + i + 16);
            const char *name = buf + i + 19;
            struct stat64 st;
            if (strchr( name, '-' ) && !k_stat( d, name, &st, AT_SYMLINK_NOFOLLOW ) && S_ISREG( st.st_mode ) &&
                time( NULL ) - st.st_mtim.tv_sec > 30 * 86400) unlinkat( d, name, 0 );
            i += len;
        }
    close( d );
}

/* opens the page aligned copy of one part of a file, makes it first if it does not exist yet.
 * The name has no device number: on Btrfs that can change at every start of the computer. */
static int open_copy( int fd, const struct stat64 *st, size_t n, off64_t pos )
{
    static int busy;
    const char *prefix = getenv( "WINEPREFIX" );
    char name[600], tmp[640];
    struct stat64 cs;
    int c = -1, ok = 0;

    if (!prefix || prefix[0] != '/') return -1;
    if (snprintf( name, sizeof(name), "%s/.winemem/%llx-%llx-%llx.%lx-%llx-%zx", prefix, (long long)st->st_ino,
                  (long long)st->st_size, (long long)st->st_mtim.tv_sec,
                  (long)st->st_mtim.tv_nsec, (long long)pos, n ) >= (int)sizeof(name)) return -1;
    if ((c = open64( name, O_RDONLY | O_CLOEXEC | O_NOFOLLOW )) >= 0)
    {
        if (!k_fstat( c, &cs ) && S_ISREG( cs.st_mode ) && cs.st_uid == getuid() && cs.st_size == (off64_t)n)
        {
            if (time( NULL ) - cs.st_mtim.tv_sec > 86400) futimens( c, NULL );   /* still in use, see remove_old() */
            return c;
        }
        close( c );
        if (unlink( name )) return -1;   /* not complete: make it again */
    }
    else if (errno != ENOENT) return -1;
    if (__atomic_exchange_n( &busy, 1, __ATOMIC_ACQUIRE )) return -1;
    snprintf( tmp, sizeof(tmp), "%s/.winemem", prefix );
    mkdir( tmp, 0700 );
    snprintf( tmp, sizeof(tmp), "%s.%d", name, (int)getpid() );
    if ((c = open64( tmp, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600 )) >= 0)
    {
        /* link() and not rename(): when two processes make the same copy at once, all use the first one */
        ok = copy_all( fd, c, n, pos ) && !fchmod( c, 0400 ) && (!link( tmp, name ) || errno == EEXIST);
        unlink( tmp );
        close( c );
        if (ok) remove_old( prefix );
    }
    __atomic_store_n( &busy, 0, __ATOMIC_RELEASE );
    if (!ok) return -1;
    say( "winemem: made a shared copy, %zu MB\n", n >> 20 );
    return open64( name, O_RDONLY | O_CLOEXEC | O_NOFOLLOW );
}

static int share( int fd, void *buf, size_t n, off64_t pos )
{
    struct stat64 st;
    char magic[2];
    int c, ok;

    if (n < SMALLEST_READ || !(pos % PAGE) || (uintptr_t)buf % PAGE || pos < 0) return 0;
    if (k_fstat( fd, &st ) || !S_ISREG( st.st_mode ) || pos + (off64_t)n > st.st_size) return 0;
    if (real_pread( fd, magic, 2, 0 ) != 2 || magic[0] != 'M' || magic[1] != 'Z') return 0;
    if ((c = open_copy( fd, &st, n, pos )) < 0) return 0;
    ok = mmap64( buf, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED, c, 0 ) != MAP_FAILED;
    close( c );
    return ok;
}

/* ---- the table of page protections: Wine writes one zero for every page that a program only reserves ---- */

static void *(*wine_memset)( void *, int, size_t ) = memset;

static unsigned long long hex( char *p, char **end )
{
    unsigned long long v = 0;
    for (;; p++)
    {
        if (*p >= '0' && *p <= '9') v = v * 16 + *p - '0';
        else if (*p >= 'a' && *p <= 'f') v = v * 16 + *p - 'a' + 10;
        else break;
    }
    *end = p;
    return v;
}

/* is the whole range ordinary private memory without a file behind it? */
static int is_anonymous( uintptr_t start, uintptr_t end )
{
    char buf[4096];
    size_t have = 0;
    int fd = open( "/proc/self/maps", O_RDONLY | O_CLOEXEC ), ok = 0;
    ssize_t r;
    if (fd < 0) return 0;
    while ((r = read( fd, buf + have, sizeof(buf) - 1 - have )) > 0)
    {
        char *line = buf, *nl;
        buf[have += r] = 0;
        while ((nl = strchr( line, '\n' )))
        {
            /* 7f0000000000-7f0000021000 rw-p 00000000 00:00 0    offset, device and inode are 0 when no file is behind it */
            unsigned long long a, b;
            char *p;
            *nl = 0;
            a = hex( line, &p );
            if (*p != '-') goto done;
            b = hex( p + 1, &p );
            if (b > start)
            {
                if (a > start || strncmp( p, " rw", 3 ) || strncmp( p + 4, "p 00000000 00:00 0", 18 )) goto done;
                if (b >= end) { ok = 1; goto done; }
                start = b;
            }
            line = nl + 1;
        }
        have -= line - buf;
        memmove( buf, line, have );
        if (have == sizeof(buf) - 1) break;
    }
done:
    close( fd );
    return ok;
}

static void *lazy_memset( void *p, int c, size_t n )
{
    uintptr_t a = ((uintptr_t)p + PAGE - 1) & ~(PAGE - 1), e = ((uintptr_t)p + n) & ~(PAGE - 1);
    int err = errno;
    if (c || n < SMALLEST_CLEAR || a >= e || !is_anonymous( a, e ) || madvise( (void *)a, e - a, MADV_DONTNEED ))
    {
        errno = err;
        return wine_memset( p, c, n );
    }
    errno = err;
    wine_memset( p, 0, a - (uintptr_t)p );
    wine_memset( (void *)e, 0, (uintptr_t)p + n - e );
    return p;
}

/* ntdll.so finds memset through its own address table: put ours there, for ntdll.so only */
static void hook_ntdll( const struct module *map )
{
    static int done;
    const ElfW(Dyn) *d;
    const ElfW(Sym) *sym = NULL;
    const char *str = NULL;
    uintptr_t tables[2] = {0}, sizes[2] = {0}, rel_type = DT_RELA;
    int found = 0;

    if (!map->dyn || __atomic_exchange_n( &done, 1, __ATOMIC_ACQ_REL )) return;
    for (d = map->dyn; d->d_tag != DT_NULL; d++)
        switch (d->d_tag)
        {
        case DT_SYMTAB: sym = (const void *)d->d_un.d_ptr; break;
        case DT_STRTAB: str = (const void *)d->d_un.d_ptr; break;
        case DT_JMPREL: tables[0] = d->d_un.d_ptr; break;
        case DT_PLTRELSZ: sizes[0] = d->d_un.d_val; break;
        case DT_PLTREL: rel_type = d->d_un.d_val; break;
#ifdef __x86_64__
        case DT_RELA: tables[1] = d->d_un.d_ptr; break;
        case DT_RELASZ: sizes[1] = d->d_un.d_val; break;
#else
        case DT_REL: tables[1] = d->d_un.d_ptr; break;
        case DT_RELSZ: sizes[1] = d->d_un.d_val; break;
#endif
        }
    if (!sym || !str || (sizeof(void *) == 8) != (rel_type == DT_RELA)) return;
    for (int t = 0; t < 2; t++)
    {
#ifdef __x86_64__
        const Elf64_Rela *r = (const void *)tables[t], *end = (const void *)(tables[t] + sizes[t]);
        for (; tables[t] && r < end; r++)
        {
            unsigned type = ELF64_R_TYPE( r->r_info ), s = ELF64_R_SYM( r->r_info );
            if (type != R_X86_64_JUMP_SLOT && type != R_X86_64_GLOB_DAT) continue;
#else
        const Elf32_Rel *r = (const void *)tables[t], *end = (const void *)(tables[t] + sizes[t]);
        for (; tables[t] && r < end; r++)
        {
            unsigned type = ELF32_R_TYPE( r->r_info ), s = ELF32_R_SYM( r->r_info );
            if (type != R_386_JMP_SLOT && type != R_386_GLOB_DAT) continue;
#endif
            if (strcmp( str + sym[s].st_name, "memset" )) continue;
            void **slot = (void **)(map->base + r->r_offset);
            uintptr_t pg = (uintptr_t)slot & ~(PAGE - 1);
            if (mprotect( (void *)pg, PAGE, PROT_READ | PROT_WRITE )) continue;
            __atomic_store_n( slot, (void *)lazy_memset, __ATOMIC_RELEASE );
            found++;
        }
    }
    say( "winemem: ntdll.so found, memset entries: %d\n", found );
}

/* ---- entry points ---- */

static ssize_t do_pread( int fd, void *buf, size_t n, off64_t pos, const void *caller )
{
    struct module ntdll;
    if (n >= SMALLEST_READ && is_on() && from_ntdll( caller, &ntdll ))
    {
        int err = errno;
        if (stay_out( fd )) { errno = err; return real_pread( fd, buf, n, pos ); }
        hook_ntdll( &ntdll );
        if (share( fd, buf, n, pos )) { errno = err; return n; }
        errno = err;
    }
    return real_pread( fd, buf, n, pos );
}

__attribute__((visibility("default"))) ssize_t pread64( int fd, void *buf, size_t n, off64_t pos )
{ return do_pread( fd, buf, n, pos, __builtin_return_address( 0 ) ); }
#undef pread
__attribute__((visibility("default"))) ssize_t pread( int fd, void *buf, size_t n, off_t pos )
{ return do_pread( fd, buf, n, pos, __builtin_return_address( 0 ) ); }
