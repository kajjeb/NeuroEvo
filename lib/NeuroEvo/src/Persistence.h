#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "Genome.h"

namespace neuroevo {

// Persistence = keeping the champion across power-off.
//
// Key-value storage, so the engine does not depend on NVS (Non-Volatile
// Storage, the ESP32's small key-value area in flash). On the ESP32 use
// PreferencesStorage.h; on the PC use MemoryStorage.h.
// "virtual ... = 0" makes this an interface: a list of functions that another
// class fills in, which is how the same engine code runs on both.
class Storage {
public:
    virtual ~Storage() {}
    virtual bool write(const char* key, const void* data, size_t len) = 0;
    // Returns the stored length (0 if missing); copies at most `cap` bytes.
    virtual size_t read(const char* key, void* data, size_t cap) = 0;
    virtual void clear() = 0;
};

// Everything a champion record needs besides the weights ("meta" = data about
// the data). The application decides what the fields mean (curriculum phase,
// generation count...).
struct ChampionMeta {
    uint32_t generations;
    uint8_t phase;
    uint8_t reserved[3];
};

// Flash wears out: each 4 KB sector takes about 100,000 erases (Espressif's
// typical figure; we plan with 10,000 to be safe). NVS spreads its writes over
// its pages, but a firmware that saved every few seconds would still use the
// sectors up in months. So automatic saves of a champion that keeps improving
// happen at most this often, on every board. Saves the user asks for (a key,
// a serial command) and once-off events (a phase change) are not held back.
constexpr uint32_t kAutoSaveMinIntervalMs = 15UL * 60000;   // kajjeb's choice, 2026-12-08

// "detail" holds helpers the application should not call directly.
namespace detail {
// Magic number: a fixed value at the start of every record, to recognise our own data.
constexpr uint32_t kMagic = 0x4F56454Eu;   // "NEVO" in ASCII

struct RecordHeader {
    uint32_t magic;
    uint16_t version;     // application's data version: bump it when the network shape or meaning changes
    uint16_t genomeSize;
    uint32_t checksum;    // over meta + weights: a mismatch on load means the record is damaged
    ChampionMeta meta;
};

uint32_t checksum(const void* a, size_t na, const void* b, size_t nb);
bool writeRecord(Storage& s, const char* key, uint16_t version, const ChampionMeta& meta,
                 const int8_t* w, size_t n);
bool readRecord(Storage& s, const char* key, uint16_t version, ChampionMeta& meta, int8_t* w, size_t n);
}  // namespace detail

// One record per key: header, then the weights. A record is rejected on load
// if its magic, version, size or checksum does not match, so a firmware with
// a different network never loads stale weights.
template <size_t N>
bool saveChampion(Storage& s, const char* key, uint16_t version, const Genome<N>& g, const ChampionMeta& meta) {
    static_assert(N <= 0xFFFF, "genome too large for the record header");
    return detail::writeRecord(s, key, version, meta, g.w, N);
}

template <size_t N>
bool loadChampion(Storage& s, const char* key, uint16_t version, Genome<N>& g, ChampionMeta& meta) {
    if (!detail::readRecord(s, key, version, meta, g.w, N)) return false;
    g.fitness = 0;
    return true;
}

}  // namespace neuroevo
