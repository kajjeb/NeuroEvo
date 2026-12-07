#pragma once
#include <stddef.h>
#include <stdint.h>

#include "Genome.h"
#include "Persistence.h"

namespace neuroevo {

// A champion as one line of text, so it can be copied off a board over the
// serial port and loaded into a PC program (or the other way round):
//
//   NEVO <dataVersion> <phase> <generations> <hex>
//
// hex = two hexadecimal digits per weight byte (weight as 0..255, so -1 is "ff").
// A 457-weight Tic-Tac-Toe genome is a line of about 940 characters.

// Writes the line (no newline) into out. Returns false if cap is too small.
template <size_t N>
bool genomeToText(const Genome<N>& g, uint16_t version, const ChampionMeta& meta, char* out, size_t cap) {
    static const char kHex[] = "0123456789abcdef";
    // "NEVO 65535 255 4294967295 " is at most 26 characters, plus 2 per byte and the 0 at the end.
    if (cap < 27 + 2 * N) return false;
    int n = 0;
    const char* head = "NEVO ";
    while (*head) out[n++] = *head++;
    uint32_t nums[3] = {version, meta.phase, meta.generations};
    for (int k = 0; k < 3; k++) {
        char tmp[11];
        int t = 0;
        uint32_t v = nums[k];
        do { tmp[t++] = (char)('0' + v % 10); v /= 10; } while (v);
        while (t) out[n++] = tmp[--t];
        out[n++] = ' ';
    }
    for (size_t i = 0; i < N; i++) {
        uint8_t b = (uint8_t)g.w[i];
        out[n++] = kHex[b >> 4];
        out[n++] = kHex[b & 15];
    }
    out[n] = 0;
    return true;
}

namespace detail {
inline int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
inline bool readNumber(const char*& p, uint32_t& v) {
    while (*p == ' ') p++;
    if (*p < '0' || *p > '9') return false;
    v = 0;
    while (*p >= '0' && *p <= '9') v = v * 10 + (uint32_t)(*p++ - '0');
    return true;
}
}  // namespace detail

// Reads a line written by genomeToText. Rejects a wrong data version, a wrong
// length or a bad character, so a mismatched network is never loaded.
template <size_t N>
bool genomeFromText(const char* text, uint16_t version, Genome<N>& g, ChampionMeta& meta) {
    const char* p = text;
    while (*p == ' ') p++;
    if (p[0] != 'N' || p[1] != 'E' || p[2] != 'V' || p[3] != 'O') return false;
    p += 4;
    uint32_t ver, phase, gens;
    if (!detail::readNumber(p, ver) || !detail::readNumber(p, phase) || !detail::readNumber(p, gens)) return false;
    if (ver != version || phase > 255) return false;
    while (*p == ' ') p++;
    for (size_t i = 0; i < N; i++) {
        int hi = detail::hexDigit(p[2 * i]), lo = hi < 0 ? -1 : detail::hexDigit(p[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        g.w[i] = clampWeight((int8_t)(uint8_t)(hi * 16 + lo));
    }
    char end = p[2 * N];
    if (end != 0 && end != '\r' && end != '\n' && end != ' ') return false;   // too long
    meta = {};
    meta.phase = (uint8_t)phase;
    meta.generations = gens;
    g.fitness = 0;
    return true;
}

}  // namespace neuroevo
