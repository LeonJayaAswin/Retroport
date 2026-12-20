#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <cstdint>
#include <stdexcept>

namespace retroport {
// A bounded view of a data track in a file or appended to an executable.
// One reader per worker. Offsets are logical ISO bytes, excluding sector framing.
class DiscStream {
    std::ifstream file;
    uint64_t base, capacity;
    unsigned stride, skip;
public:
    DiscStream(const std::filesystem::path& path, uint64_t start, uint64_t bytes,
               unsigned sector, unsigned header)
        : file(path,std::ios::binary | std::ios::ate), base(start), stride(sector), skip(header) {
        const auto end = file.tellg();
        if (end < 0 || start > uint64_t(end) || bytes > uint64_t(end)-start)
            throw std::runtime_error("Missing or truncated track");
        if (!((sector==2048 && header==0) || (sector==2336 && header==8) ||
              (sector==2352 && (header==16 || header==24))) || !bytes || bytes%sector)
            throw std::invalid_argument("Invalid sector layout or partial sector");
        capacity = bytes/stride*2048;
    }
    void read(uint64_t lba, uint64_t length, uint64_t offset, char* dst, size_t count) {
        if (lba > capacity/2048 || length > capacity-lba*2048 ||
            offset > length || count > length-offset || (count && !dst))
            throw std::out_of_range("Read outside disc asset");
        uint64_t pos = lba*2048 + offset;
        while (count) {
            const auto chunk = std::min<size_t>(count,2048-pos%2048);
            file.seekg(base + pos/2048*stride + skip + pos%2048);
            if (!file.read(dst,chunk)) throw std::runtime_error("Short disc read");
            dst += chunk;
            count -= chunk;
            pos += chunk;
        }
    }
};
}
