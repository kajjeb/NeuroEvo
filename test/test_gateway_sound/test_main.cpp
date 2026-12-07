// Tests for lib/GatewaySound: the WAV header reader and the clip queue.
#include <GatewaySound.h>
#include <unity.h>

#include <vector>

using namespace gwsound;

void setUp() {}
void tearDown() {}

// Builds a WAV file in memory, optionally with an extra chunk before "data"
// (as Audacity adds a "LIST" chunk with the title).
static std::vector<uint8_t> makeWav(uint32_t rate, uint16_t channels, uint16_t bits, const std::vector<int16_t>& samples,
                                    bool extraChunk = false, uint16_t format = 1) {
    std::vector<uint8_t> w;
    auto put = [&](const void* p, size_t n) { w.insert(w.end(), (const uint8_t*)p, (const uint8_t*)p + n); };
    auto u32 = [&](uint32_t v) { uint8_t b[4] = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)}; put(b, 4); };
    auto u16 = [&](uint16_t v) { uint8_t b[2] = {uint8_t(v), uint8_t(v >> 8)}; put(b, 2); };
    put("RIFF", 4); u32(0); put("WAVE", 4);
    put("fmt ", 4); u32(16); u16(format); u16(channels); u32(rate); u32(rate * channels * bits / 8);
    u16(channels * bits / 8); u16(bits);
    if (extraChunk) { put("LIST", 4); u32(5); put("hello", 5); w.push_back(0); }   // odd size: one pad byte
    put("data", 4); u32(uint32_t(samples.size() * 2));
    for (int16_t s : samples) u16(uint16_t(s));
    return w;
}

static void test_reads_a_mono_16_bit_wav() {
    auto w = makeWav(16000, 1, 16, {0, 1000, -1000, 32767, -32768});
    WavInfo info;
    TEST_ASSERT_TRUE(parseWav(w.data(), w.size(), info));
    TEST_ASSERT_EQUAL_UINT32(16000, info.sampleRate);
    TEST_ASSERT_EQUAL_UINT16(1, info.channels);
    TEST_ASSERT_EQUAL(5, (int)info.frames);
    TEST_ASSERT_EQUAL_INT16(1000, info.sample(1));
    TEST_ASSERT_EQUAL_INT16(-1000, info.sample(2));
    TEST_ASSERT_EQUAL_INT16(-32768, info.sample(4));
}

static void test_reads_stereo_and_skips_extra_chunks() {
    auto w = makeWav(22050, 2, 16, {1, -1, 2, -2}, true);
    WavInfo info;
    TEST_ASSERT_TRUE(parseWav(w.data(), w.size(), info));
    TEST_ASSERT_EQUAL(2, (int)info.frames);
    TEST_ASSERT_EQUAL_INT16(2, info.sample(1, 0));
    TEST_ASSERT_EQUAL_INT16(-2, info.sample(1, 1));
}

static void test_reads_samples_at_an_odd_address() {
    auto w = makeWav(16000, 1, 16, {1234, -4321});
    std::vector<uint8_t> shifted(1, 0);
    shifted.insert(shifted.end(), w.begin(), w.end());
    WavInfo info;
    TEST_ASSERT_TRUE(parseWav(shifted.data() + 1, w.size(), info));
    TEST_ASSERT_EQUAL_INT16(-4321, info.sample(1));
}

static void test_refuses_what_it_cannot_play() {
    WavInfo info;
    auto eight = makeWav(16000, 1, 8, {0, 0});
    TEST_ASSERT_FALSE(parseWav(eight.data(), eight.size(), info));
    auto compressed = makeWav(16000, 1, 16, {0, 0}, false, 2);   // 2 = ADPCM
    TEST_ASSERT_FALSE(parseWav(compressed.data(), compressed.size(), info));
    const uint8_t mp3[] = {'I', 'D', '3', 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    TEST_ASSERT_FALSE(parseWav(mp3, sizeof mp3, info));
    auto ok = makeWav(16000, 1, 16, {0, 0});
    TEST_ASSERT_FALSE(parseWav(ok.data(), 30, info));   // cut off before the data
    TEST_ASSERT_FALSE(parseWav(nullptr, 0, info));
}

static void test_a_too_large_data_size_is_cut_to_the_file() {
    auto w = makeWav(16000, 1, 16, {5, 6, 7});
    w[w.size() - 6 - 4] = 0xFF;   // data size low byte: claims far more than the file holds
    WavInfo info;
    TEST_ASSERT_TRUE(parseWav(w.data(), w.size(), info));
    TEST_ASSERT_EQUAL(3, (int)info.frames);
}

static void test_duration() {
    auto w = makeWav(16000, 1, 16, std::vector<int16_t>(8000));
    WavInfo info;
    TEST_ASSERT_TRUE(parseWav(w.data(), w.size(), info));
    TEST_ASSERT_EQUAL_UINT32(500, info.durationMs());
}

// A pretend speaker: "plays" for as many polls as the test says.
struct FakeSpeaker : Speaker {
    std::vector<Clip> started;
    bool playing = false;
    bool start(Clip c) override { started.push_back(c); playing = true; return true; }
    bool busy() const override { return playing; }
};

static void test_clips_play_one_after_another() {
    FakeSpeaker s;
    Announcer a(s);
    TEST_ASSERT_TRUE(a.play(Clip::Arrival));
    TEST_ASSERT_TRUE(a.play(Clip::Arrival));
    a.poll();
    TEST_ASSERT_EQUAL(1, (int)s.started.size());
    a.poll();   // still playing: the second one waits
    TEST_ASSERT_EQUAL(1, (int)s.started.size());
    TEST_ASSERT_EQUAL(1, a.waiting());
    s.playing = false;
    a.poll();
    TEST_ASSERT_EQUAL(2, (int)s.started.size());
    TEST_ASSERT_EQUAL(0, a.waiting());
}

static void test_a_full_queue_drops_extra_clips() {
    FakeSpeaker s;
    Announcer a(s);
    for (int i = 0; i < Announcer::kQueueSize; i++) TEST_ASSERT_TRUE(a.play(Clip::Arrival));
    TEST_ASSERT_FALSE(a.play(Clip::Arrival));
    TEST_ASSERT_EQUAL(Announcer::kQueueSize, a.waiting());
}

static void test_mute_drops_waiting_and_new_clips() {
    FakeSpeaker s;
    Announcer a(s);
    a.play(Clip::Arrival);
    a.setMuted(true);
    TEST_ASSERT_FALSE(a.play(Clip::Arrival));
    a.poll();
    TEST_ASSERT_EQUAL(0, (int)s.started.size());
    a.setMuted(false);
    TEST_ASSERT_TRUE(a.play(Clip::Arrival));
    a.poll();
    TEST_ASSERT_EQUAL(1, (int)s.started.size());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_reads_a_mono_16_bit_wav);
    RUN_TEST(test_reads_stereo_and_skips_extra_chunks);
    RUN_TEST(test_reads_samples_at_an_odd_address);
    RUN_TEST(test_refuses_what_it_cannot_play);
    RUN_TEST(test_a_too_large_data_size_is_cut_to_the_file);
    RUN_TEST(test_duration);
    RUN_TEST(test_clips_play_one_after_another);
    RUN_TEST(test_a_full_queue_drops_extra_clips);
    RUN_TEST(test_mute_drops_waiting_and_new_clips);
    return UNITY_END();
}
