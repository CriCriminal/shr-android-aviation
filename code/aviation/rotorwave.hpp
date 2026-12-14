#pragma once
#include "rotormixer.h"
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace aviation {
struct RotorWave {
    std::unique_ptr<unsigned char, decltype(&std::free)> pcm{nullptr, &std::free};
    unsigned frames = 0;

    heli::RotorMixer::Clip Clip() const { return {pcm.get(), frames}; }

    bool Load(const char* path)
    {
        std::unique_ptr<std::FILE, decltype(&std::fclose)> file(std::fopen(path, "rb"), &std::fclose);
        auto* f = file.get();
        unsigned char b[16];
        auto read = [&](unsigned n) { return std::fread(b, 1, n, f) == n; };
        auto word = [&](int i) { return unsigned(b[i]) | (unsigned(b[i+1]) << 8); };
        auto size = [&](int i) { return word(i) | (word(i+2) << 16); };
        if (!f || !read(12) || std::memcmp(b, "RIFF", 4) || std::memcmp(b+8, "WAVE", 4)) return false;
        const unsigned length = size(4);
        if (length < 4 || length > 8*1024*1024 || std::fseek(f, 0, SEEK_END) ||
            std::ftell(f) < long(length + 8)) return false;
        bool valid = false;
        unsigned data = 0, bytes = 0;
        for (unsigned pos = 12; pos <= length; ) {
            if (std::fseek(f, pos, SEEK_SET) || !read(8)) return false;
            const unsigned n = size(4);
            if (n > length - pos || n + (n & 1) > length - pos) return false;
            if (!std::memcmp(b, "fmt ", 4)) {
                if (n < 16 || !read(16) || word(0) != 1 || word(2) != 2 || size(4) != 44100 ||
                    word(12) != 4 || word(14) != 16) return false;
                valid = true;
            } else if (!std::memcmp(b, "data", 4)) {
                data = pos + 8;
                bytes = n;
            }
            pos += 8 + n + (n & 1);
        }
        if (!valid || bytes < 4 || bytes % 4 || std::fseek(f, data, SEEK_SET)) return false;
        pcm.reset(static_cast<unsigned char*>(std::malloc(bytes)));
        if (!pcm || std::fread(pcm.get(), 1, bytes, f) != bytes) return false;
        frames = bytes / 4;
        return true;
    }
};
}
