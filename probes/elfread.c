// Does the payload's ELF reader work on a title's eboot.bin?
#include "common.h"
#include <errno.h>
static int elf_file_read_impl(const char *path, uint64_t vaddr, void *buf, size_t len)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    /* A title's eboot.bin is a fake-signed SELF: a table of entries, then the
     * ELF header and program headers, with each segment's bytes stored as
     * they are. A plain ELF is read the same way with no table. */
    uint8_t head[32];
    long elf_at = 0;
    uint16_t entries = 0;
    int got = -1;
    if (fread(head, 1, 32, f) != 32)
        goto done;
    if (!memcmp(head, "\x4f\x15\x3d\x1d", 4)) {
        memcpy(&entries, head + 24, 2);
        elf_at = 32 + 32L * entries;
    }
    uint8_t eh[64];
    if (fseek(f, elf_at, SEEK_SET) || fread(eh, 1, 64, f) != 64 || memcmp(eh, "\x7f" "ELF", 4) || eh[4] != 2)
        goto done;
    uint64_t phoff;
    uint16_t phentsize, phnum;
    memcpy(&phoff, eh + 32, 8);
    memcpy(&phentsize, eh + 54, 2);
    memcpy(&phnum, eh + 56, 2);
    for (unsigned i = 0; i < phnum && got < 0; i++) {
        uint8_t ph[56];
        if (fseek(f, elf_at + (long)(phoff + i * phentsize), SEEK_SET) || fread(ph, 1, 56, f) != 56)
            break;
        uint32_t type;
        uint64_t offset, va, filesz;
        memcpy(&type, ph, 4);
        memcpy(&offset, ph + 8, 8);
        memcpy(&va, ph + 16, 8);
        memcpy(&filesz, ph + 32, 8);
        if (type != 1 || vaddr < va || vaddr >= va + filesz)
            continue;
        if (entries) {
            /* the SELF entry holding this segment: its index in bits 20-31 of
               the properties, stored whole (the same size as the segment) */
            uint64_t found = 0;
            for (unsigned e = 0; e < entries && !found; e++) {
                uint64_t entry[4];
                if (fseek(f, 32 + 32L * e, SEEK_SET) || fread(entry, 1, 32, f) != 32)
                    break;
                if (((entry[0] >> 20) & 0xfff) == i && entry[2] == filesz)
                    found = entry[1];
            }
            if (!found)
                break;
            offset = found;
        }
        size_t n = len < va + filesz - vaddr ? len : (size_t)(va + filesz - vaddr);
        if (fseek(f, (long)(offset + vaddr - va), SEEK_SET) == 0)
            got = (int)fread(buf, 1, n, f);
    }
done:
    fclose(f);
    return got;
}

int main(void)
{
    g_log = fopen("/data/devtools-probe.log", "w");
    const char *path = "/data/homebrew/PPSA99312/eboot.bin";
    FILE *f = fopen(path, "rb");
    say("fopen: %p errno %d", (void *)f, errno);
    if (f) { uint8_t h[64]; size_t n = fread(h, 1, 64, f); say("read %zu: %02x %02x %02x %02x class %d", n, h[0], h[1], h[2], h[3], h[4]); fclose(f); }
    static uint8_t buf[65536];
    int got = elf_file_read_impl(path, 0, buf, sizeof buf);
    uint64_t hsh = 1469598103934665603ull;
    for (int i = 0; i < got; i++) hsh = (hsh ^ buf[i]) * 1099511628211ull;
    say("elf_file_read: %d, fnv64 %016lx", got, hsh);
    return 0;
}
