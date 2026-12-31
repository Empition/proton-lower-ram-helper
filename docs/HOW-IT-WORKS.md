# How it works

## The cause

A Windows program file (PE) consists of sections. Many are linked so that a section does not begin at a page boundary (4 KB) in the file. Linux can only map whole pages, so Wine reads such sections with `pread()` into private memory, **in every process**.

Programs built on Chromium (Epic's web view, Electron programs such as Vortex) have 5 to 10 processes, and program files of 200 to 400 MB. Every process then keeps its own copy.

A second, smaller part: Wine keeps one byte per page for the protection of its memory. A program that only reserves 1 TB of address space makes Wine write 256 MB of zeros.

## The solution

`libwinemem.so` is loaded with `LD_PRELOAD`. It looks only at calls that come from Wine's own `ntdll.so`:

1. **`pread()`** of 256 KB or more, at an unaligned place, in a file that begins with `MZ`: the library makes a page aligned copy of that part once, in `.winemem` inside the Windows environment, and answers the read with a private mapping (`MAP_PRIVATE`) of it. Pages that nobody writes exist once in memory for all processes. A page that is written (relocations, patches) becomes private to that process, as before.
2. **`memset()`** to zero of 1 MB or more on ordinary private memory: it gives the pages back (`MADV_DONTNEED`), which also reads as zero. Only the entry in `ntdll.so`'s own address table is changed, in memory.

On every doubt it does exactly what Wine would have done. Nothing on disk is changed in Wine, Proton or the program.

The name of a copy contains inode, size and time of the original file, so a changed program gets new copies. Copies that no program used for 30 days are deleted. They are readable only for the user.

## Where it stays out

- `BattlEye`, `EasyAntiCheat`, `EasyAntiCheat_EOS`, `AntiCheatExpert` or `EAAntiCheat.GameServiceLauncher.exe` beside the program or up to three folders above
- `RDR2.exe`, `PlayRDR2.exe`, `GTA5.exe`, `GTA5_Enhanced.exe`, `PlayGTAV.exe`
- your own list: `WINEMEM_SKIP="One.exe;Two.exe"`
- everything: `WINEMEM=0`

"Stays out" means that it passes every call on unchanged. The library itself is still loaded, so a protection that dislikes any `LD_PRELOAD` can still notice it. Messages: `WINEMEM_LOG=1`

## Files it writes

| Place | What |
|---|---|
| `~/.local/share/proton-lower-ram-helper` | the libraries, the command, `backups/` with your Lutris settings from before each change |
| `~/.local/bin/proton-lower-ram-helper` | link to the command |
| Lutris settings of the chosen programs | one entry `LD_PRELOAD` in `system: env:` |
| `<Windows environment>/.winemem` | the shared copies |

## Limits

- x86_64 only, 64 and 32 bit programs. glibc 2.6 or newer; no musl
- No Flatpak version of Lutris, Steam or Heroic: they cannot see the library
- A home folder with a space in its path does not work: `LD_PRELOAD` separates its entries with spaces
- Programs whose sections are already aligned gain nothing
