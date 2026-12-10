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
        if (esp_now_init() != ESP_OK) return false;
        esp_now_register_recv_cb(onRecv);
        addPeer(tttlink::Mac::broadcast());   // sending to broadcast needs a peer entry too
        return true;
    }

    bool send(const tttlink::Mac& to, const uint8_t* buf, size_t len) override {
        esp_err_t err = esp_now_send(to.b, buf, len);
        if (err != ESP_OK) {   // e.g. the radio's send queue is full or stuck: counted so `s` can show it
            sendErrors_.fetch_add(1, std::memory_order_relaxed);
            lastSendError_.store(int(err), std::memory_order_relaxed);
        }
        return err == ESP_OK;
    }

    void addPeer(const tttlink::Mac& mac) override {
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

private:
    static constexpr int kQueueLen = 24;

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
};
