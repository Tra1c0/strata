#include "legacy/IrDecode.h"

#include "core/Params.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace strata
{
bool decodeIR (const std::vector<uint8_t>& bytes, Impulse& out)
{
    if (bytes.size() < 44 || bytes.size() > 32 * 1024 * 1024)
        return false;
    auto u16 = [&] (size_t o) { return unsigned (bytes[o]) + (unsigned (bytes[o + 1]) << 8); };
    auto u32 = [&] (size_t o) { return u16 (o) + (u16 (o + 2) << 16); };
    auto id = [&] (size_t o, const char* s) { return ! std::memcmp (bytes.data() + o, s, 4); };
    if (! id (0, "RIFF") || ! id (8, "WAVE"))
        return false;
    unsigned format = 0, sr = 0, bits = 0, num = 0, align = 0;
    size_t data = 0, length = 0;
    for (size_t p = 12; p + 8 <= bytes.size();)
    {
        size_t n = u32 (p + 4), start = p + 8;
        if (n > bytes.size() - start)
            return false;
        if (id (p, "fmt ") && n >= 16)
        {
            format = u16 (start);
            num = u16 (start + 2);
            sr = u32 (start + 4);
            align = u16 (start + 12);
            bits = u16 (start + 14);
            if (format == 65534 && n >= 40)
                format = u16 (start + 24);
        }
        if (id (p, "data"))
        {
            data = start;
            length = n;
        }
        p = start + n + (n & 1);
    }
    if (num < 1 || num > 2 || ! data || sr < 8000 || sr > 384000 || align != num * bits / 8
        || ! ((format == 1 && (bits == 16 || bits == 24 || bits == 32)) || (format == 3 && bits == 32)))
        return false;
    size_t frames = std::min (length / align, size_t (sr) * 2048 / 48000 + 1);
    if (frames < 2)
        return false;
    std::vector<float> mono (frames);
    for (size_t k = 0; k < frames; k++)
        for (unsigned c = 0; c < num; c++)
        {
            size_t p = data + k * align + c * bits / 8;
            float x = 0;
            if (format == 3)
                std::memcpy (&x, &bytes[p], 4);
            else if (bits == 16)
                x = int16_t (u16 (p)) / 32768.f;
            else if (bits == 24)
                x = int32_t ((u16 (p) << 8) | (unsigned (bytes[p + 2]) << 24)) / 2147483648.f;
            else
                x = int32_t (u32 (p)) / 2147483648.f;
            if (! std::isfinite (x) || std::abs (x) > 64)
                return false;
            mono[k] += x / (float) num;
        }
    out = {};
    out.length = uint32_t (std::min<size_t> (2048, frames * 48000 / sr));
    float power = 0;
    for (unsigned i = 0; i < out.length; i++)
    {
        double pos = i * double (sr) / 48000.;
        size_t k = size_t (pos);
        float x = mix (mono[k], mono[std::min (k + 1, frames - 1)], float (pos - (double) k));
        if (out.length >= 2048 && i >= 2000)
            x *= (float) (2048 - i) / 48.f;
        out.data[i] = x;
        power += x * x;
    }
    if (power < 1.e-10f)
        return false;
    for (auto& x : out.data)
        x *= .45f / std::sqrt (power);
    return true;
}
} // namespace strata
