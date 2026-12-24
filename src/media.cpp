#include "media.h"
#include "sound.h"
#include <windows.h>
#include <algorithm>
extern "C" {
#include "libchdr/chd.h"
#define MINIZ_NO_DEFLATE_APIS
#define MINIZ_NO_ARCHIVE_WRITING_APIS
#define MINIZ_NO_TIME
#include "miniz.h"
}
static struct Rom { const char *name; u32 crc; u8 *to; } roms[] = { { "420b03.27p", 0xaab391b1, bios }, { "420a01.2g", 0x84fc2613, snd_rom }, { "420a02.3m", 0x2169c3c4, pcm_rom } };
static bool slurp(const std::wstring &p, std::vector<u8> &d) {
    FILE *f = _wfopen(p.c_str(), L"rb"); if (!f) return false; _fseeki64(f, 0, SEEK_END); s64 n = _ftelli64(f); rewind(f);
    d.resize(n > 0 && n < (64 << 20) ? (size_t)n : 0); bool ok = !d.empty() && fread(d.data(), 1, d.size(), f) == d.size(); fclose(f); return ok;
}
static chd_file *chd; static std::vector<u8> hunk; static u32 hunk_no = ~0u;
static bool chd_blocks(u32 lba, u32 n, u8 *to) {
    u32 per = (u32)hunk.size() / 512;
    for (; n; n--, lba++, to += 512) { u32 h = lba / per;
        if (h != hunk_no) { hunk_no = ~0u; if (chd_read(chd, h, hunk.data()) != CHDERR_NONE) return false; hunk_no = h; }
        memcpy(to, hunk.data() + lba % per * 512, 512); }
    return true;
}
static std::wstring find(const std::wstring &dir, const wchar_t *pat) {
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + pat).c_str(), &fd); if (h == INVALID_HANDLE_VALUE) return L""; FindClose(h); return dir + fd.cFileName;
}
int media_load(const std::wstring &dir, const std::wstring &rom, const std::wstring &disk, std::wstring &err) {
    std::vector<u8> z, d; std::wstring zp = rom.empty() ? find(dir, L"cryptklr*.zip") : rom; mz_zip_archive za{}; bool zip = !zp.empty() && slurp(zp, z) && mz_zip_reader_init_mem(&za, z.data(), z.size(), 0);
    for (auto &r : roms) {
        std::wstring wn(r.name, r.name + strlen(r.name)); bool ok = rom.empty() && slurp(dir + wn, d);
        if (!ok && zip) { int i = mz_zip_reader_locate_file(&za, r.name, nullptr, MZ_ZIP_FLAG_IGNORE_PATH); mz_zip_archive_file_stat st;
            if (i >= 0 && mz_zip_reader_file_stat(&za, i, &st) && st.m_uncomp_size == 0x80000) { d.resize(0x80000); ok = mz_zip_reader_extract_to_mem(&za, i, d.data(), d.size(), 0); } }
        if (!ok) { err = L"Cannot find ROM file " + wn + (rom.empty() ? L".\n\nPut cryptklr.zip in the same folder as this program:\n" + dir : L" in " + rom); return NO_ROM; }
        if (d.size() != 0x80000 || (u32)mz_crc32(MZ_CRC32_INIT, d.data(), d.size()) != r.crc) { err = L"ROM file " + wn + L" is damaged or from a different version."; return NO_ROM; }
        memcpy(r.to, d.data(), 0x80000);
    }
    if (zip) mz_zip_reader_end(&za);
    for (int i = 0; i < 0x80000; i += 2) std::swap(snd_rom[i], snd_rom[i + 1]);   // word-swapped dump
    std::wstring cp = disk.empty() ? find(dir, L"420uaa04*.chd") : disk; FILE *f = cp.empty() ? nullptr : _wfopen(cp.c_str(), L"rb");
    if (!f) { err = disk.empty() ? L"Cannot find 420uaa04.chd.\n\nPut that file in the same folder as this program:\n" + dir : L"Cannot open " + disk; return NO_DISK; }
    chd_error e = chd_open_file(f, CHD_OPEN_READ, nullptr, &chd);
    if (e != CHDERR_NONE) { const char *m = chd_error_string(e); err = L"Cannot open 420uaa04.chd (" + std::wstring(m, m + strlen(m)) + L")."; return NO_DISK; }
    const chd_header *h = chd_get_header(chd); static const u8 want[4] = { 0x67, 0xcb, 0x14, 0x18 };
    if (memcmp(h->sha1, want, 4) || h->hunkbytes % 512) { err = L"420uaa04.chd is not the expected version."; return NO_DISK; }
    hunk.resize(h->hunkbytes); disk_attach((u32)(h->logicalbytes / 512), chd_blocks); return 0;
}
