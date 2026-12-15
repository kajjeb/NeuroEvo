#pragma once
// ESP-NOW is Espressif's direct board-to-board radio link: short packets (up
// to 250 bytes) over the WiFi hardware, with no router.
// tttlink::Radio over ESP-NOW, with the official esp_now API of the
// Arduino-ESP32 core (2.x or 3.x). The receive callback runs in the WiFi
// task, so it only copies the packet into a FreeRTOS queue; loop() takes
// packets out with receive() and hands them to the protocol code.
#include <Arduino.h>
#include <WiFi.h>
#include <esp_idf_version.h>
#include <esp_now.h>
#include <esp_heap_caps.h>
#include <esp_wifi.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include <TttLink.h>

class EspNowRadio : public tttlink::Radio {
public:
    // WiFi in station mode (STA: a client, as opposed to an access point)
    // without joining a router, on `channel` (1..13).
    bool begin(uint8_t channel) {
        queue_ = xQueueCreate(kQueueLen, sizeof(tttlink::Frame));
        WiFi.mode(WIFI_STA);
        WiFi.disconnect();
        setChannel(channel);
        return startEspNow();
    }

    // With pacing on (setPaced, gateway 1.6.9), the packet only joins the
    // pacer's queue here and goes on the air from poll(): true then means
    // "queued". With pacing off it goes straight to esp_now_send(), as before.
    bool send(const tttlink::Mac& to, const uint8_t* buf, size_t len) override {
        if (!paced_) return sendNow(to, buf, len);
        bool queued = pacer_.push(to, buf, len);
        poll(millis());   // nothing in flight: send it at once, no wait for the next loop
        return queued;
    }

    // Call every loop when pacing is on: sends the next waiting packet once
    // the radio has reported the last one (or kDeadlineMs passed).
    void poll(uint32_t nowMs) {
        if (!paced_ || !pacer_.ready(inFlight(), nowMs)) return;
        const tttlink::Frame& f = pacer_.front();
        uint32_t before = inFlight();   // read before the send: was the radio still busy?
        bool ok = sendNow(f.peer, f.data, f.len);
        pacer_.sent(ok, before, nowMs);
    }

    // Pacing: one packet in flight at a time (see SendPacer.h for why).
    // Off by default, so the nodes keep sending at once.
    void setPaced(bool on) {
        paced_ = on;
        if (!on) {   // try once to send what was waiting, the old way; the protocol retries any refused one
            while (pacer_.waiting() > 0) {
                const tttlink::Frame& f = pacer_.front();
                sendNow(f.peer, f.data, f.len);
                pacer_.sent(true, 0, millis());   // taken off the queue whatever the answer
            }
        }
    }
    bool paced() const { return paced_; }
    const tttlink::SendPacer& pacer() const { return pacer_; }

    // Restarts ESP-NOW only (WiFi stays on, same channel) and adds the known
    // peers again. Step 2 of the RadioWatch ladder: if this cures a stall, the
    // stuck part was ESP-NOW's own send buffers, not the WiFi driver.
    bool reinit() {
        esp_now_deinit();
        // Sends still waiting for their callback are dropped with the old
        // session: count them as done, so "in flight" starts again from 0.
        done_.store(accepted_.load(std::memory_order_relaxed), std::memory_order_relaxed);
        return startEspNow();
    }

    // Stops and starts the whole WiFi driver (WiFi.mode OFF runs
    // esp_wifi_stop and esp_wifi_deinit), then ESP-NOW, same channel and peers.
    // Step 3 of the RadioWatch ladder: in esp-idf issue 18682 (the same "out of
    // memory" wedge on the ESP32-S3) only this cured it, not an ESP-NOW restart.
    bool wifiRestart() {
        esp_now_deinit();
        done_.store(accepted_.load(std::memory_order_relaxed), std::memory_order_relaxed);
        WiFi.mode(WIFI_OFF);
        delay(50);
        WiFi.mode(WIFI_STA);
        WiFi.disconnect();
        setChannel(channel_);
        return startEspNow();
    }

    // A send nobody answers, to test whether the radio accepts sends again
    // (used while sends are refused and the protocol has nothing to send).
    // Byte 0 is not the protocol's magic number, so nodes drop it unread.
    // Goes past the pacer's queue: it must reach the radio now.
    void probe() {
        const uint8_t b = 0;
        sendNow(tttlink::Mac::broadcast(), &b, 1);
    }

    tttlink::RadioWatch& watch() { return watch_; }

    void addPeer(const tttlink::Mac& mac) override {
        rememberPeer(mac);
        if (esp_now_is_peer_exist(mac.b)) return;
        esp_now_peer_info_t p = {};
        memcpy(p.peer_addr, mac.b, 6);
        p.channel = 0;   // 0 = whatever channel the radio is on now, so a channel change keeps peers working
        p.ifidx = WIFI_IF_STA;   // ifidx = which WiFi interface sends: the station one
        p.encrypt = false;
        esp_now_add_peer(&p);
    }

    // ESP-NOW has no channel of its own: it uses the WiFi channel. Without a
    // router connection the channel can only be set in promiscuous mode
    // (listen-to-everything mode, switched on just long enough to change it).
    void setChannel(uint8_t channel) {
        channel_ = channel;   // kept for wifiRestart()
        esp_wifi_set_promiscuous(true);
        esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
        esp_wifi_set_promiscuous(false);
    }

    uint8_t channel() const {
        uint8_t ch = 0;
        wifi_second_chan_t second;
        esp_wifi_get_channel(&ch, &second);
        return ch;
    }

    static tttlink::Mac ownMac() {
        tttlink::Mac m;
        esp_wifi_get_mac(WIFI_IF_STA, m.b);
        return m;
    }

    // Next received packet (peer = sender), if any. Call from loop().
    bool receive(tttlink::Frame& f) { return queue_ && xQueueReceive(queue_, &f, 0) == pdTRUE; }

    // Queues a packet as if it had come over the air (used for stand-in players).
    void inject(const tttlink::Mac& from, const uint8_t* buf, size_t len) { push(from.b, buf, len); }

    // Packets dropped because loop() fell behind; should stay 0.
    static uint32_t overflows() { return overflows_.load(std::memory_order_relaxed); }

    // Times esp_now_send() refused a packet since boot, and the last esp_err_t
    // code it gave (0 = none). Should stay 0; a growing count means the radio
    // is stuck (seen as a silent gateway on 2026-12-09, see doc/gateway-espnow.md).
    static uint32_t sendErrors() { return sendErrors_.load(std::memory_order_relaxed); }
    static int lastSendError() { return lastSendError_.load(std::memory_order_relaxed); }

    // Send bookkeeping (gateway 1.6.8), to find out why sends get refused.
    // Every send esp_now_send() accepts is later reported by the send callback
    // ("done": on the air and either acked by the peer, or failed after the
    // radio's own retries). accepted - done = sends still waiting inside the
    // radio ("in flight"). If this climbs and stays high while sends are
    // refused, the radio stopped putting packets on the air; if it is near 0,
    // the refusals come from something else (memory).
    static uint32_t accepted() { return accepted_.load(std::memory_order_relaxed); }
    static uint32_t done() { return done_.load(std::memory_order_relaxed); }
    // Clamped at 0: a callback for a send from before reinit() can arrive after it.
    static uint32_t inFlight() {
        uint32_t a = accepted(), d = done();
        return a > d ? a - d : 0;
    }
    // Done sends the peer never acked (a broadcast always counts as delivered).
    static uint32_t undelivered() { return undelivered_.load(std::memory_order_relaxed); }
    static uint32_t lastDoneMs() { return lastDoneMs_.load(std::memory_order_relaxed); }

    // Internal RAM (the WiFi driver's buffers come from it), in bytes.
    struct Heap {
        uint32_t freeNow, minEver, largest;
    };
    static Heap internalHeap() {
        return {uint32_t(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                uint32_t(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
                uint32_t(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL))};
    }

private:
    static constexpr int kQueueLen = 24;

    // The real send: hands the packet to esp_now_send() and counts the result.
    bool sendNow(const tttlink::Mac& to, const uint8_t* buf, size_t len) {
        esp_err_t err = esp_now_send(to.b, buf, len);
        if (err != ESP_OK) {   // e.g. the radio's send queue is full or stuck: counted so `s` can show it
            sendErrors_.fetch_add(1, std::memory_order_relaxed);
            lastSendError_.store(int(err), std::memory_order_relaxed);
        } else {
            accepted_.fetch_add(1, std::memory_order_relaxed);
        }
        watch_.onSend(err == ESP_OK, millis());
        return err == ESP_OK;
    }

    bool paced_ = false;
    tttlink::SendPacer pacer_;
    static constexpr int kMaxPeers = 4;   // broadcast + 2 nodes, and a spare

    bool startEspNow() {
        if (esp_now_init() != ESP_OK) return false;
        esp_now_register_recv_cb(onRecv);
        esp_now_register_send_cb(onSent);
        addPeer(tttlink::Mac::broadcast());   // sending to broadcast needs a peer entry too
        for (int i = 0; i < peerCount_; i++) addPeer(peers_[i]);   // after reinit()
        return true;
    }

    void rememberPeer(const tttlink::Mac& mac) {
        for (int i = 0; i < peerCount_; i++)
            if (peers_[i] == mac) return;
        if (peerCount_ < kMaxPeers) peers_[peerCount_++] = mac;
    }

    // Runs in the WiFi task: only counters, nothing slow.
    static void sentStatus(bool delivered) {
        done_.fetch_add(1, std::memory_order_relaxed);
        if (!delivered) undelivered_.fetch_add(1, std::memory_order_relaxed);
        lastDoneMs_.store(millis(), std::memory_order_relaxed);
    }
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 0)   // Arduino-ESP32 3.3 and later
    static void onSent(const wifi_tx_info_t*, esp_now_send_status_t st) { sentStatus(st == ESP_NOW_SEND_SUCCESS); }
#else
    static void onSent(const uint8_t*, esp_now_send_status_t st) { sentStatus(st == ESP_NOW_SEND_SUCCESS); }
#endif

    uint8_t channel_ = 1;
    tttlink::Mac peers_[kMaxPeers];
    int peerCount_ = 0;
    tttlink::RadioWatch watch_;

    // The queue is a FreeRTOS mailbox: the WiFi task puts packets in, loop() takes them out.
    static void push(const uint8_t* mac, const uint8_t* data, int len) {
        tttlink::Frame f;
        if (!queue_ || len <= 0 || !f.set(tttlink::Mac::from(mac), data, size_t(len))) return;
        if (xQueueSend(queue_, &f, 0) != pdTRUE) overflows_.fetch_add(1, std::memory_order_relaxed);
    }

#if ESP_IDF_VERSION_MAJOR >= 5   // Arduino-ESP32 3.x
    static void onRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) { push(info->src_addr, data, len); }
#else                            // Arduino-ESP32 2.x
    static void onRecv(const uint8_t* mac, const uint8_t* data, int len) { push(mac, data, len); }
#endif

    static inline QueueHandle_t queue_ = nullptr;
    // Written in the WiFi task, read in loop(): atomic, since ++ on volatile is deprecated in C++20.
    static inline std::atomic<uint32_t> overflows_{0};
    static inline std::atomic<uint32_t> sendErrors_{0};
    static inline std::atomic<int> lastSendError_{0};
    static inline std::atomic<uint32_t> accepted_{0};
    static inline std::atomic<uint32_t> done_{0};
    static inline std::atomic<uint32_t> undelivered_{0};
    static inline std::atomic<uint32_t> lastDoneMs_{0};
};
