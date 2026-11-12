// Virtual changes to bundles\quick.bundle (see bundle_overlay.cpp): replaced files are served from past the real end of the file.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

// The size the game should see for a file (the bundle grows by the replaced files).
uint64_t overlay_size(const std::string& hostPath, uint64_t realSize);
// After a read of len bytes at pos that returned got bytes from disk: patches the directory and serves bytes past the real end.
// Returns the new count of bytes in dst. The caller moves its file position by the returned count.
uint32_t overlay_read(const std::string& hostPath, uint64_t pos, uint8_t* dst, uint32_t len, uint32_t got);
// A file of the bundle as it is on disk (by its full name, such as "db/texture/h/hud_btn_a.dds"), once the game has opened the bundle. Only the button
// prompt textures (db/texture/h/hud_btn_*) are indexed.
bool overlay_bundle_file(const std::string& name, std::vector<uint8_t>& out);
