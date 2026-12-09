#pragma once
// The gateway's speaker: plays the voice clips of lib/GatewaySound on real hardware.
// Picked at build time with GW_SOUND (Config.h, set per env in platformio.ini):
//   0  no sound
//   1  MAX98357A I2S amplifier board on the N16R8 (pins below)
//   2  the Cardputer's own speaker, through M5Unified (env gateway_cardputer)
//
// I2S ("I-squared-S") is a 3-wire digital audio link built into the ESP32:
//   BCLK (bit clock) ticks once per bit, LRC (left/right clock, also called WS,
//   word select) says which ear the current sample is for, DIN/DOUT carries the
//   sample bits. The amplifier turns them straight into speaker current.
//
// The sound files are built into the firmware (board_build.embed_files in
// platformio.ini), so they upload with it: no SD card, no file system.

#include <Arduino.h>
#include <GatewaySound.h>

#include "Config.h"

// Start and end of each sound file inside the firmware. PlatformIO names these
// after the file's path, with "/" and "." turned into "_".
extern const uint8_t kArrivalWavStart[] asm("_binary_data_sounds_arrival_ttt_wav_start");
extern const uint8_t kArrivalWavEnd[] asm("_binary_data_sounds_arrival_ttt_wav_end");

namespace sound {

// Where a sound file sits in the firmware, and how long it is in bytes.
struct ClipFile {
    const uint8_t* data = nullptr;
    size_t len = 0;
};

// The sound file for each clip.
inline ClipFile clipFile(gwsound::Clip c) {
    switch (c) {
        case gwsound::Clip::Arrival: return {kArrivalWavStart, size_t(kArrivalWavEnd - kArrivalWavStart)};
    }
    return {};
}

// The clip's file, read as WAV. Returns false if it is missing or not 16-bit PCM WAV.
inline bool clipWav(gwsound::Clip c, gwsound::WavInfo& out) {
    ClipFile f = clipFile(c);
    return gwsound::parseWav(f.data, f.len, out);
}

// A speaker that plays nothing, for GW_SOUND=0.
class Silent : public gwsound::Speaker {
public:
    bool begin(uint16_t) { return true; }
    bool start(gwsound::Clip) override { return false; }
    bool busy() const override { return false; }
};

}  // namespace sound

#if GW_SOUND == 1
// ---------------------------------------------------------------------------
// MAX98357A amplifier board on the N16R8. These pins are free: the screen uses
// 3/9/14/21/45/46/47, touch 1/2/41/42, the PSRAM inside the module 35-37.
// Board pin   N16R8
//   VIN        5V
//   GND        GND
//   BCLK       GPIO 4
//   LRC        GPIO 5
//   DIN        GPIO 6
//   SD, GAIN   leave open (on; 9 dB gain)

#include <esp_idf_version.h>
#if ESP_IDF_VERSION_MAJOR >= 5
#include <driver/i2s_std.h>   // Arduino-ESP32 3.x and 4.x (kajjeb's builds: 4.0.0): ESP-IDF 5 I2S driver
#else
#include <driver/i2s.h>       // older Arduino-ESP32 2.x: ESP-IDF 4 I2S driver
#endif

namespace sound {

namespace pins {
constexpr int kI2sBclk = 4, kI2sLrc = 5, kI2sDout = 6;
}

// Plays in its own FreeRTOS task (a second little program running beside loop()),
// so the gateway keeps answering ESP-NOW messages while it talks.
class I2sAmp : public gwsound::Speaker {
public:
    // volume: 0 (silent) .. 256 (full). Returns false if the I2S driver would not start.
    bool begin(uint16_t volume) {
        volume_ = volume;
        if (!openI2s(16000)) return false;
        rate_ = 16000;
        // 4 KB of stack is plenty: the task only copies samples. Priority 2, just above loop().
        return xTaskCreatePinnedToCore(task, "sound", 4096, this, 2, &task_, ARDUINO_RUNNING_CORE) == pdPASS;
    }

    bool start(gwsound::Clip c) override {
        if (busy_ || !clipWav(c, wav_)) return false;
        busy_ = true;
        xTaskNotifyGive(task_);   // wake the task: it plays wav_ and clears busy_ when done
        return true;
    }
    bool busy() const override { return busy_; }

private:
    static constexpr size_t kChunk = 256;   // frames copied per write (1 KB of stereo samples)

    static void task(void* arg) {
        I2sAmp* self = static_cast<I2sAmp*>(arg);
        for (;;) {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);   // sleep until start() wakes us
            self->playWav();
            self->busy_ = false;
        }
    }

    // Copies the clip to the amplifier, chunk by chunk. The amplifier gets the
    // same sample on left and right (it plays their average), whether the file is mono or stereo.
    void playWav() {
        if (wav_.sampleRate != rate_ && setRate(wav_.sampleRate)) rate_ = wav_.sampleRate;
        int16_t buf[kChunk * 2];
        for (size_t done = 0; done < wav_.frames;) {
            size_t n = wav_.frames - done < kChunk ? wav_.frames - done : kChunk;
            for (size_t i = 0; i < n; i++) {
                int32_t s = wav_.sample(done + i, 0);
                if (wav_.channels == 2) s = (s + wav_.sample(done + i, 1)) / 2;
                s = s * int32_t(volume_) / 256;
                buf[2 * i] = buf[2 * i + 1] = int16_t(s);
            }
            write(buf, n * 4);
            done += n;
        }
        // Then a short silence, so the end of the clip is pushed out and the
        // amplifier is left quiet instead of repeating the last few samples.
        memset(buf, 0, sizeof buf);
        for (int i = 0; i < 4; i++) write(buf, sizeof buf);
    }

#if ESP_IDF_VERSION_MAJOR >= 5
    bool openI2s(uint32_t rate) {
        i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
        cc.auto_clear = true;   // send silence, not old samples, when nothing new is written
        if (i2s_new_channel(&cc, &tx_, nullptr) != ESP_OK) return false;
        i2s_std_config_t sc = {
            .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(rate),
            .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
            .gpio_cfg = {.mclk = I2S_GPIO_UNUSED,
                         .bclk = gpio_num_t(pins::kI2sBclk),
                         .ws = gpio_num_t(pins::kI2sLrc),
                         .dout = gpio_num_t(pins::kI2sDout),
                         .din = I2S_GPIO_UNUSED,
                         .invert_flags = {.mclk_inv = false, .bclk_inv = false, .ws_inv = false}},
        };
        return i2s_channel_init_std_mode(tx_, &sc) == ESP_OK && i2s_channel_enable(tx_) == ESP_OK;
    }
    bool setRate(uint32_t rate) {
        i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG(rate);
        i2s_channel_disable(tx_);
        bool ok = i2s_channel_reconfig_std_clock(tx_, &clk) == ESP_OK;
        i2s_channel_enable(tx_);
        return ok;
    }
    void write(const void* data, size_t bytes) {
        size_t written = 0;
        i2s_channel_write(tx_, data, bytes, &written, portMAX_DELAY);
    }
    i2s_chan_handle_t tx_ = nullptr;   // the I2S transmit channel
#else
    bool openI2s(uint32_t rate) {
        i2s_config_t cfg = {};
        cfg.mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_TX);
        cfg.sample_rate = rate;
        cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
        cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;   // stereo frames
        cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
        cfg.dma_buf_count = 4;     // DMA (direct memory access): the I2S hardware reads these buffers on its own
        cfg.dma_buf_len = kChunk;
        cfg.tx_desc_auto_clear = true;   // send silence, not old samples, when nothing new is written
        if (i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr) != ESP_OK) return false;
        i2s_pin_config_t p = {};
        p.mck_io_num = I2S_PIN_NO_CHANGE;
        p.bck_io_num = pins::kI2sBclk;
        p.ws_io_num = pins::kI2sLrc;
        p.data_out_num = pins::kI2sDout;
        p.data_in_num = I2S_PIN_NO_CHANGE;
        return i2s_set_pin(I2S_NUM_0, &p) == ESP_OK;
    }
    bool setRate(uint32_t rate) { return i2s_set_sample_rates(I2S_NUM_0, rate) == ESP_OK; }
    void write(const void* data, size_t bytes) {
        size_t written = 0;
        i2s_write(I2S_NUM_0, data, bytes, &written, portMAX_DELAY);
    }
#endif

    gwsound::WavInfo wav_;          // the clip being played
    uint32_t rate_ = 0;             // sample rate the I2S clock is set to now
    uint16_t volume_ = 256;
    volatile bool busy_ = false;    // volatile: written by the sound task, read by loop()
    TaskHandle_t task_ = nullptr;   // the sound task, woken by start()
};

using GatewaySpeaker = I2sAmp;

}  // namespace sound

#elif GW_SOUND == 2
// ---------------------------------------------------------------------------
// The Cardputer's built-in speaker, for testing the headless gateway before the
// N16R8 parts arrive. M5Unified (MIT license, M5Stack's official library) knows
// both the original Cardputer and the Cardputer ADV (whose speaker sits behind
// an ES8311 sound chip that must be set up first) and plays WAV files itself.

#include <M5Unified.h>

namespace sound {

class Cardputer : public gwsound::Speaker {
public:
    // volume: 0 (silent) .. 256 (full).
    bool begin(uint16_t volume) {
        auto cfg = M5.config();
        cfg.serial_baudrate = 0;   // Serial is already started by setup()
        cfg.clear_display = true;  // the gateway does not use the Cardputer's screen; leave it dark
        M5.begin(cfg);
        M5.Display.setBrightness(0);
        M5.Speaker.begin();
        M5.Speaker.setVolume(volume > 255 ? 255 : uint8_t(volume));
        return M5.Speaker.isEnabled();
    }
    bool start(gwsound::Clip c) override {
        gwsound::WavInfo info;   // checked here too, so a bad file is reported the same way as on the N16R8
        if (!clipWav(c, info)) return false;
        startMs_ = millis();
        lengthMs_ = info.durationMs();
        ClipFile f = clipFile(c);
        return M5.Speaker.playWav(f.data, f.len);
    }
    // M5Unified starts the sound a moment later, so isPlaying() alone could read
    // false right after start(): also count the clip's own length.
    bool busy() const override { return M5.Speaker.isPlaying() || millis() - startMs_ < lengthMs_; }

private:
    uint32_t startMs_ = 0, lengthMs_ = 0;
};

using GatewaySpeaker = Cardputer;

}  // namespace sound

#else
namespace sound {
using GatewaySpeaker = Silent;
}
#endif
