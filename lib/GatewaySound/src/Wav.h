#pragma once
// Reads the header of a WAV sound file, to find where the sound itself starts.
//
// A WAV file is a short header followed by the raw sound: a list of numbers
// (samples), each one the speaker position at one moment. "PCM" (pulse-code
// modulation) is the name for that plain, uncompressed list. The header is made
// of labelled blocks called "chunks": "fmt " says how the sound is stored
// (rate, channels, bits), "data" holds the samples. Programs often add other
// chunks (names, dates); they are skipped here.
//
// All numbers in a WAV file are little-endian (lowest byte first).

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace gwsound {   // gwsound = gateway sound

struct WavInfo {
    uint32_t sampleRate = 0;        // samples per second per channel, e.g. 16000 (16 kHz)
    uint16_t channels = 0;          // 1 = mono, 2 = stereo (left and right samples take turns)
    const uint8_t* pcm = nullptr;   // first byte of the sound; 2 bytes per sample, little-endian
    size_t frames = 0;              // number of moments in the sound (a frame = one sample per channel)

    uint32_t durationMs() const { return sampleRate ? uint32_t(uint64_t(frames) * 1000 / sampleRate) : 0; }

    // The sample at `frame` on channel `ch`, read byte by byte: the data may not start on an
    // even address, and the ESP32 cannot read a 16-bit number from an odd one.
    int16_t sample(size_t frame, int ch = 0) const {
        const uint8_t* p = pcm + (frame * channels + ch) * 2;
        return int16_t(uint16_t(p[0] | (p[1] << 8)));
    }
};

namespace wavdetail {
inline uint32_t le32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
inline uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }
}  // namespace wavdetail

// Fills `out` and returns true for a 16-bit PCM WAV, mono or stereo.
// Returns false for anything else (MP3 renamed to .wav, 8-bit or 24-bit, compressed).
inline bool parseWav(const uint8_t* data, size_t len, WavInfo& out) {
    using namespace wavdetail;
    out = WavInfo();
    if (!data || len < 12 || memcmp(data, "RIFF", 4) != 0 || memcmp(data + 8, "WAVE", 4) != 0) return false;
    bool haveFmt = false;
    uint16_t bits = 0;
    size_t pos = 12;
    while (pos + 8 <= len) {
        const uint8_t* chunk = data + pos;
        uint32_t size = le32(chunk + 4);
        const uint8_t* body = chunk + 8;
        size_t room = len - pos - 8;   // bytes left after this chunk's 8-byte label
        if (memcmp(chunk, "fmt ", 4) == 0) {
            if (size < 16 || size > room) return false;
            uint16_t format = le16(body);   // 1 = PCM; 0xFFFE = "extensible", also plain PCM for 16-bit files
            out.channels = le16(body + 2);
            out.sampleRate = le32(body + 4);
            bits = le16(body + 14);
            if (format != 1 && format != 0xFFFE) return false;
            haveFmt = true;
        } else if (memcmp(chunk, "data", 4) == 0) {
            if (!haveFmt || bits != 16 || out.channels < 1 || out.channels > 2 || out.sampleRate == 0) return false;
            if (size > room) size = uint32_t(room);   // some tools write a wrong size: trust the file length
            out.pcm = body;
            out.frames = size / (2u * out.channels);
            return out.frames > 0;
        }
        pos += 8 + size + (size & 1);   // chunks are padded to an even length
    }
    return false;
}

}  // namespace gwsound
