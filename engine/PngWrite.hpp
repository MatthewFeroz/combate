#pragma once
#include <cstdint>
#include <cstdio>
#include <vector>

namespace fl {
// Minimal zero-dependency valid PNG writer (RGBA8, uncompressed zlib stored blocks).
inline bool writePngRgba(const char *path, int width, int height, const uint8_t *rgba, bool flipY = false) {
    if (!path || width <= 0 || height <= 0 || !rgba) return false;
    FILE *f = std::fopen(path, "wb");
    if (!f) return false;

    auto be32 = [](uint32_t v, uint8_t out[4]) {
        out[0] = uint8_t(v >> 24);
        out[1] = uint8_t(v >> 16);
        out[2] = uint8_t(v >> 8);
        out[3] = uint8_t(v);
    };
    auto crc32 = [](const uint8_t *data, size_t len, uint32_t crc = 0xffffffffu) {
        for (size_t i = 0; i < len; ++i) {
            crc ^= data[i];
            for (int b = 0; b < 8; ++b)
                crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
        }
        return crc;
    };
    auto writeChunk = [&](const char type[4], const uint8_t *data, size_t len) {
        uint8_t hdr[8];
        be32(uint32_t(len), hdr);
        for (int i = 0; i < 4; ++i) hdr[4 + i] = uint8_t(type[i]);
        std::fwrite(hdr, 1, 8, f);
        if (len) std::fwrite(data, 1, len, f);
        uint32_t c = crc32(hdr + 4, 4);
        if (len) c = crc32(data, len, c);
        c ^= 0xffffffffu;
        uint8_t tail[4];
        be32(c, tail);
        std::fwrite(tail, 1, 4, f);
    };

    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    std::fwrite(sig, 1, 8, f);

    uint8_t ihdr[13]{};
    be32(uint32_t(width), ihdr);
    be32(uint32_t(height), ihdr + 4);
    ihdr[8] = 8; // bit depth
    ihdr[9] = 6; // RGBA
    writeChunk("IHDR", ihdr, 13);

    const size_t rowBytes = size_t(width) * 4 + 1;
    std::vector<uint8_t> raw(rowBytes * size_t(height));
    uint32_t s1 = 1, s2 = 0;
    for (int y = 0; y < height; ++y) {
        int srcY = flipY ? (height - 1 - y) : y;
        uint8_t *dst = raw.data() + size_t(y) * rowBytes;
        dst[0] = 0; // filter None
        const uint8_t *src = rgba + size_t(srcY) * size_t(width) * 4;
        for (size_t i = 0; i < size_t(width) * 4; ++i) dst[1 + i] = src[i];
        for (size_t i = 0; i < rowBytes; ++i) {
            s1 = (s1 + dst[i]) % 65521u;
            s2 = (s2 + s1) % 65521u;
        }
    }

    // Wrap raw scanlines in zlib stored (no-compression) blocks
    std::vector<uint8_t> zdata;
    zdata.reserve(raw.size() + (raw.size() / 65535 + 1) * 5 + 6);
    zdata.push_back(0x78);
    zdata.push_back(0x01);
    size_t off = 0;
    while (off < raw.size()) {
        size_t chunk = std::min<size_t>(65535, raw.size() - off);
        bool last = (off + chunk == raw.size());
        zdata.push_back(last ? 1 : 0);
        uint16_t len16 = uint16_t(chunk);
        uint16_t nlen16 = uint16_t(~len16);
        zdata.push_back(uint8_t(len16 & 0xff));
        zdata.push_back(uint8_t(len16 >> 8));
        zdata.push_back(uint8_t(nlen16 & 0xff));
        zdata.push_back(uint8_t(nlen16 >> 8));
        zdata.insert(zdata.end(), raw.begin() + off, raw.begin() + off + chunk);
        off += chunk;
    }
    uint8_t adler[4];
    be32((s2 << 16) | s1, adler);
    zdata.insert(zdata.end(), adler, adler + 4);
    writeChunk("IDAT", zdata.data(), zdata.size());
    writeChunk("IEND", nullptr, 0);

    bool ok = std::ferror(f) == 0;
    std::fclose(f);
    return ok;
}
}
