// Virtual changes to the game's one data file, bundles\quick.bundle (Diesel "BNDL" version 2), without touching the file on disk.
// A file can be given new contents: its directory entry is pointed past the real end of the bundle, where the new bytes are served from memory.
// Used for the PC Settings options, added to data/menues/mainmenu.xmb (the game's own menu definition) so the game draws and drives them itself.
//
// BNDL v2: "BNDL", u32 version (2), u32 directory size, u32 0, then the directory, a token stream:
//   01 <u8> name\0                                   enter folder
//   02 <u64 offset> <u32 size> <u8 flags> name\0     file (flags 1: stored as is)
//   03                                               leave folder
//   00                                               end
// Binary XML (.xmb): "XML\x01", u32 string count, NUL-terminated strings, then u32 words for one node tree:
//   {1, name, attribute count, (name, value) x count, child count, children}, then a 0 word. Names and values index the strings.
#include "bundle_overlay.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>
#include <functional>
#include <algorithm>

namespace {

// ---- binary XML ----
struct XNode { std::string name; std::vector<std::pair<std::string, std::string>> attrs; std::vector<XNode> kids; };

bool xmb_read(const std::vector<uint8_t>& d, XNode& root) {
    if (d.size() < 8 || memcmp(d.data(), "XML\x01", 4) != 0) return false;
    uint32_t n; memcpy(&n, &d[4], 4);
    std::vector<std::string> strs;
    size_t p = 8;
    for (uint32_t i = 0; i < n; i++) {
        size_t e = p; while (e < d.size() && d[e]) e++;
        if (e >= d.size()) return false;
        strs.emplace_back((const char*)&d[p], e - p); p = e + 1;
    }
    size_t at = p;
    bool ok = true;
    auto w = [&]() -> uint32_t { if (at + 4 > d.size()) { ok = false; return 0; } uint32_t v; memcpy(&v, &d[at], 4); at += 4; return v; };
    auto s = [&](uint32_t i) -> std::string { if (i >= strs.size()) { ok = false; return std::string(); } return strs[i]; };
    std::function<void(XNode&, int)> node = [&](XNode& x, int depth) {
        if (!ok || depth > 64) { ok = false; return; }
        w(); x.name = s(w());
        uint32_t na = w(); for (uint32_t i = 0; i < na && ok; i++) { std::string k = s(w()); x.attrs.push_back({ k, s(w()) }); }
        uint32_t nk = w(); if (nk > 100000) { ok = false; return; }
        x.kids.resize(nk);
        for (auto& k : x.kids) node(k, depth + 1);
    };
    node(root, 0);
    return ok;
}

std::vector<uint8_t> xmb_write(const XNode& root) {
    std::vector<std::string> strs; std::map<std::string, uint32_t> idx;
    auto id = [&](const std::string& v) { auto it = idx.find(v); if (it != idx.end()) return it->second; uint32_t i = (uint32_t)strs.size(); strs.push_back(v); idx[v] = i; return i; };
    std::vector<uint32_t> words;
    std::function<void(const XNode&)> node = [&](const XNode& x) {
        words.push_back(1); words.push_back(id(x.name));
        words.push_back((uint32_t)x.attrs.size());
        for (auto& a : x.attrs) { words.push_back(id(a.first)); words.push_back(id(a.second)); }
        words.push_back((uint32_t)x.kids.size());
        for (auto& k : x.kids) node(k);
    };
    node(root);
    words.push_back(0);
    std::vector<uint8_t> out(8);
    memcpy(out.data(), "XML\x01", 4);
    uint32_t n = (uint32_t)strs.size(); memcpy(&out[4], &n, 4);
    for (auto& st : strs) { out.insert(out.end(), st.begin(), st.end()); out.push_back(0); }
    size_t at = out.size(); out.resize(at + words.size() * 4); memcpy(&out[at], words.data(), words.size() * 4);
    return out;
}

XNode opt(const char* label, const char* op, std::initializer_list<std::pair<const char*, const char*>> alts) {
    XNode o; o.name = "MenuOption";
    o.attrs = { { "type", "option" }, { "loc_id", label }, { "op_id", op } };
    for (auto& a : alts) { XNode x; x.name = "Alternative"; x.attrs = { { "loc_id", a.first }, { "alt_id", a.second } }; o.kids.push_back(x); }
    return o;
}

// The PC Settings options, appended to the game's Settings page ("pause_options", reached from Help & Options and the pause menu). Labels and values
// are literal text: the localizer shows an unknown id as it is, as the game's own "Widescreen" and "0%" alternatives do. op_ids are "bcr_<ini key>"; the
// values land in managers.game._menu_settings, where the poll in settings.cpp collects them.
void add_pc_options(XNode& root) {
    for (auto& n : root.kids) {
        if (n.name != "MenuNode") continue;
        bool isOpts = false; for (auto& a : n.attrs) if (a.first == "name" && a.second == "pause_options") isOpts = true;
        if (!isOpts) continue;
        XNode sp; sp.name = "Space";
        n.kids.push_back(sp);
        n.kids.push_back(opt("Display", "bcr_display", { { "Window", "window" }, { "Borderless", "borderless" } }));
        n.kids.push_back(opt("Render Scale", "bcr_scale", { { "Auto", "auto" }, { "1x (720p)", "1" }, { "2x (1440p)", "2" }, { "3x (2160p)", "3" }, { "4x (2880p)", "4" } }));
        n.kids.push_back(opt("Window Size", "bcr_outres", { { "Auto", "auto" }, { "720p", "720" }, { "1080p", "1080" }, { "1440p", "1440" }, { "2160p", "2160" } }));
        n.kids.push_back(opt("VSync", "bcr_vsync", { { "On", "on" }, { "Off", "off" } }));
        n.kids.push_back(opt("Filtering", "bcr_filter", { { "Default", "default" }, { "Bilinear", "bilinear" }, { "Trilinear", "trilinear" }, { "Anisotropic 2x", "aniso2" }, { "Anisotropic 4x", "aniso4" }, { "Anisotropic 8x", "aniso8" }, { "Anisotropic 16x", "aniso16" } }));
        n.kids.push_back(opt("Antialiasing", "bcr_aa", { { "Off", "off" }, { "FXAA", "fxaa" }, { "FXAA High", "fxaahigh" } }));
        n.kids.push_back(opt("Gamma", "bcr_gamma", { { "50%", "50" }, { "60%", "60" }, { "70%", "70" }, { "80%", "80" }, { "90%", "90" }, { "100%", "100" }, { "110%", "110" }, { "120%", "120" }, { "130%", "130" }, { "140%", "140" }, { "150%", "150" } }));
        n.kids.push_back(opt("Show FPS", "bcr_fps", { { "Off", "off" }, { "On", "on" } }));
        n.kids.push_back(opt("God Mode", "bcr_god", { { "Off", "off" }, { "On", "on" } }));
        // "Restart Now: No / Yes", shown while a change needs a restart (Render Scale, Window Size, VSync: the poll in settings.cpp sets bcr_pending).
        // Options pages only render MenuOption rows (a MenuBtn with a notice never appears there), so choosing Yes is the confirmation; the poll then
        // restarts the host with the same command line.
        XNode rs = opt("Restart Now", "bcr_restart", { { "No", "no" }, { "Yes", "now" } });
        rs.attrs.push_back({ "active_check_class", "managers.game" });
        rs.attrs.push_back({ "active_check_function", "compare_menu_setting" });
        rs.attrs.push_back({ "check_active_param1", "bcr_pending" });
        rs.attrs.push_back({ "check_active_param2", "1" });
        if (getenv("BCR1_TESTBTN")) rs.attrs.resize(3);   // test: always shown
        n.kids.push_back(rs);
        fprintf(stderr, "[overlay] PC Settings options added to the Settings page\n");
        return;
    }
    fprintf(stderr, "[overlay] Settings page (pause_options) not found in mainmenu.xmb\n");
}

// ---- the virtual bundle ----
struct Replaced { uint64_t dirPos; uint64_t newOff; std::vector<uint8_t> data; };   // dirPos: file offset of the entry's u64 offset field
std::mutex g_lock;
bool g_ready = false, g_tried = false;
std::string g_pathLower;
uint64_t g_origSize = 0, g_end = 0;
std::vector<Replaced> g_repl;
std::vector<uint8_t> g_dirPatch;      // bytes 16 .. 16 + directory size, patched
std::vector<uint8_t> g_tail;          // what is served from g_origSize on

std::string lower(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }

void build(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return;
    _fseeki64(f, 0, SEEK_END); g_origSize = (uint64_t)_ftelli64(f); _fseeki64(f, 0, SEEK_SET);
    uint8_t head[16];
    if (fread(head, 1, 16, f) != 16 || memcmp(head, "BNDL", 4) != 0) { fclose(f); return; }
    uint32_t dirSize; memcpy(&dirSize, head + 8, 4);
    std::vector<uint8_t> dir(dirSize);
    if (fread(dir.data(), 1, dirSize, f) != dirSize) { fclose(f); return; }
    std::vector<std::string> stack;
    size_t p = 0;
    uint64_t next = (g_origSize + 0xFFF) & ~0xFFFull;
    while (p < dir.size() && dir[p] != 0) {
        uint8_t t = dir[p];
        if (t == 1) { const char* nm = (const char*)&dir[p + 2]; stack.push_back(nm); p += 2 + strlen(nm) + 1; }
        else if (t == 3) { if (!stack.empty()) stack.pop_back(); p++; }
        else if (t == 2) {
            uint64_t off; uint32_t size; memcpy(&off, &dir[p + 1], 8); memcpy(&size, &dir[p + 9], 4);
            const char* nm = (const char*)&dir[p + 14];
            std::string full; for (auto& s : stack) full += s + "/"; full += nm;
            const size_t entry = p; p += 14 + strlen(nm) + 1;
            if (full == "data/menues/mainmenu.xmb" && getenv("BCR1_NOPCMENU") == nullptr) {
                std::vector<uint8_t> orig(size);
                _fseeki64(f, (long long)off, SEEK_SET);
                if (fread(orig.data(), 1, size, f) != size) continue;
                XNode root;
                if (!xmb_read(orig, root)) { fprintf(stderr, "[overlay] could not parse %s\n", full.c_str()); continue; }
                add_pc_options(root);
                Replaced r{ 16 + entry + 1, next, xmb_write(root) };
                uint32_t ns = (uint32_t)r.data.size();
                memcpy(&dir[entry + 1], &r.newOff, 8); memcpy(&dir[entry + 9], &ns, 4);
                next = (next + ns + 0xFFF) & ~0xFFFull;
                g_repl.push_back(std::move(r));
            }
        } else break;
    }
    fclose(f);
    if (g_repl.empty()) return;
    g_dirPatch = std::move(dir);
    const uint64_t tailStart = g_origSize;
    g_tail.assign((size_t)(next - tailStart), 0);
    for (auto& r : g_repl) memcpy(&g_tail[(size_t)(r.newOff - tailStart)], r.data.data(), r.data.size());
    g_end = next;
    g_pathLower = lower(path);
    g_ready = true;
    fprintf(stderr, "[overlay] %zu file(s) replaced in %s; virtual size %llu (real %llu)\n", g_repl.size(), path.c_str(), (unsigned long long)g_end, (unsigned long long)g_origSize);
}

bool is_bundle(const std::string& path) {
    const std::string l = lower(path);
    if (l.size() < 21 || l.compare(l.size() - 21, 21, "\\bundles\\quick.bundle") != 0) return false;
    std::lock_guard<std::mutex> g(g_lock);
    if (!g_tried) { g_tried = true; build(path); }
    return g_ready && l == g_pathLower;
}

}  // namespace

uint64_t overlay_size(const std::string& path, uint64_t realSize) {
    return is_bundle(path) ? g_end : realSize;
}

uint32_t overlay_read(const std::string& path, uint64_t pos, uint8_t* dst, uint32_t len, uint32_t got) {
    if (!is_bundle(path)) return got;
    // the directory, patched
    const uint64_t dirStart = 16, dirEnd = 16 + g_dirPatch.size();
    const uint64_t a = std::max<uint64_t>(pos, dirStart), b = std::min<uint64_t>(pos + got, dirEnd);
    if (a < b) memcpy(dst + (a - pos), &g_dirPatch[(size_t)(a - dirStart)], (size_t)(b - a));
    // past the real end: the replacement files
    if (got < len && pos + got >= g_origSize) {
        const uint64_t from = pos + got;
        if (from < g_end) {
            const uint32_t n = (uint32_t)std::min<uint64_t>(len - got, g_end - from);
            memcpy(dst + got, &g_tail[(size_t)(from - g_origSize)], n);
            got += n;
        }
    }
    return got;
}
