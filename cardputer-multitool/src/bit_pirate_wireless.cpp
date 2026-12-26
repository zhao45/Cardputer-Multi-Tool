#include "wireless_tools.h"

#include <BLEAdvertisedDevice.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <M5Unified.h>
#include <WiFi.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {
struct BleSnapshot {
    bool ready = false;
    uint8_t count = 0;
    char name[5][19]{};
    char address[5][18]{};
    int8_t rssi[5]{};
};

BleSnapshot gBleSnapshot;
portMUX_TYPE gBleMux = portMUX_INITIALIZER_UNLOCKED;

void onBleScanComplete(BLEScanResults results) {
    BleSnapshot snapshot;
    const int total = results.getCount();
    for (int i = 0; i < total; ++i) {
        BLEAdvertisedDevice device = results.getDevice(i);
        const int8_t rssi = static_cast<int8_t>(std::clamp(device.getRSSI(), -127, 20));
        uint8_t insertAt = snapshot.count;
        if (snapshot.count < 5) {
            ++snapshot.count;
        } else {
            if (rssi <= snapshot.rssi[4]) continue;
            insertAt = 4;
        }
        while (insertAt > 0 && rssi > snapshot.rssi[insertAt - 1]) {
            if (insertAt < 5) {
                std::memcpy(snapshot.name[insertAt], snapshot.name[insertAt - 1], sizeof(snapshot.name[insertAt]));
                std::memcpy(snapshot.address[insertAt], snapshot.address[insertAt - 1], sizeof(snapshot.address[insertAt]));
                snapshot.rssi[insertAt] = snapshot.rssi[insertAt - 1];
            }
            --insertAt;
        }
        const String name = device.haveName() ? device.getName() : String("(unnamed)");
        const String address = device.getAddress().toString();
        std::strncpy(snapshot.name[insertAt], name.c_str(), sizeof(snapshot.name[insertAt]) - 1);
        std::strncpy(snapshot.address[insertAt], address.c_str(), sizeof(snapshot.address[insertAt]) - 1);
        snapshot.rssi[insertAt] = rssi;
    }
    snapshot.ready = true;
    portENTER_CRITICAL(&gBleMux);
    gBleSnapshot = snapshot;
    portEXIT_CRITICAL(&gBleMux);
}
}  // namespace

void WifiScanTool::enter() {
    count_ = 0;
    scanning_ = false;
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false, false);
    std::strcpy(host_.statusBuffer(), "ENTER scans nearby 2.4GHz Wi-Fi");
    host_.draw(true);
}

void WifiScanTool::leave() {
    WiFi.scanDelete();
    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);
    scanning_ = false;
}

void WifiScanTool::tick(const BitPirateInput& input) {
    if (input.enter && !scanning_) startScan();
}

void WifiScanTool::startScan() {
    WiFi.scanDelete();
    count_ = 0;
    const int16_t result = WiFi.scanNetworks(true, true, true, 120);
    if (result == WIFI_SCAN_FAILED) {
        std::strcpy(host_.statusBuffer(), "Wi-Fi scan failed to start");
        host_.draw(true);
        return;
    }
    scanning_ = true;
    std::strcpy(host_.statusBuffer(), "Wi-Fi scan running...");
    host_.draw(true);
}

void WifiScanTool::poll() {
    if (!scanning_) return;
    const int16_t result = WiFi.scanComplete();
    if (result == WIFI_SCAN_RUNNING) return;
    scanning_ = false;
    if (result < 0) {
        std::strcpy(host_.statusBuffer(), "Wi-Fi scan failed");
        host_.draw(true);
        return;
    }
    count_ = static_cast<uint8_t>(std::min<int16_t>(result, 5));
    for (uint8_t i = 0; i < count_; ++i) {
        const String ssid = WiFi.SSID(i);
        std::strncpy(ssid_[i], ssid.length() ? ssid.c_str() : "(hidden)", sizeof(ssid_[i]) - 1);
        ssid_[i][sizeof(ssid_[i]) - 1] = '\0';
        rssi_[i] = static_cast<int8_t>(std::clamp<int32_t>(WiFi.RSSI(i), -127, 20));
        channel_[i] = static_cast<uint8_t>(WiFi.channel(i));
        open_[i] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    }
    std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                  "Wi-Fi scan complete: %d network(s)", result);
    WiFi.scanDelete();
    host_.draw(true);
}

void WifiScanTool::drawBody() {
    auto& d = M5.Display;
    d.setCursor(8, 29); d.printf("Wi-Fi 2.4GHz  found:%u", count_);
    int y = 40;
    for (uint8_t i = 0; i < count_ && i < 5; ++i) {
        d.setCursor(8, y); d.printf("%c ch%u %ddB %.17s", open_[i] ? 'O' : 'L', channel_[i], rssi_[i], ssid_[i]);
        y += 12;
    }
    d.setCursor(8, 99); d.print("ENTER: passive network scan");
}

void BleScanTool::enter() {
    count_ = 0;
    scanning_ = false;
    BLEDevice::init("Cardputer Multi-Tool");
    initialized_ = true;
    BLEScan* scan = BLEDevice::getScan();
    if (scan != nullptr) {
        scan->setActiveScan(false);
        scan->setInterval(80);
        scan->setWindow(60);
    }
    std::strcpy(host_.statusBuffer(), "ENTER scans BLE advertisements");
    host_.draw(true);
}

void BleScanTool::leave() {
    if (initialized_) {
        BLEScan* scan = BLEDevice::getScan();
        if (scan != nullptr) {
            scan->stop();
            scan->clearResults();
        }
        BLEDevice::deinit(false);
        initialized_ = false;
    }
    scanning_ = false;
}

void BleScanTool::tick(const BitPirateInput& input) {
    if (input.enter && !scanning_) startScan();
}

void BleScanTool::startScan() {
    if (!initialized_) {
        std::strcpy(host_.statusBuffer(), "Bluetooth is not initialized");
        host_.draw(true);
        return;
    }
    BLEScan* scan = BLEDevice::getScan();
    if (scan == nullptr) {
        std::strcpy(host_.statusBuffer(), "BLE scanner unavailable");
        host_.draw(true);
        return;
    }
    portENTER_CRITICAL(&gBleMux);
    gBleSnapshot = BleSnapshot{};
    portEXIT_CRITICAL(&gBleMux);
    scan->clearResults();
    if (!scan->start(4, onBleScanComplete, false)) {
        std::strcpy(host_.statusBuffer(), "BLE scan failed to start");
        host_.draw(true);
        return;
    }
    count_ = 0;
    scanning_ = true;
    std::strcpy(host_.statusBuffer(), "BLE scan running for 4 seconds...");
    host_.draw(true);
}

void BleScanTool::poll() {
    if (!scanning_) return;
    BleSnapshot snapshot;
    bool ready = false;
    portENTER_CRITICAL(&gBleMux);
    if (gBleSnapshot.ready) {
        snapshot = gBleSnapshot;
        gBleSnapshot.ready = false;
        ready = true;
    }
    portEXIT_CRITICAL(&gBleMux);
    if (!ready) return;

    scanning_ = false;
    count_ = snapshot.count;
    for (uint8_t i = 0; i < count_; ++i) {
        std::memcpy(name_[i], snapshot.name[i], sizeof(name_[i]));
        std::memcpy(address_[i], snapshot.address[i], sizeof(address_[i]));
        rssi_[i] = snapshot.rssi[i];
    }
    BLEScan* scan = BLEDevice::getScan();
    if (scan != nullptr) scan->clearResults();
    std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                  "BLE scan complete: showing %u strongest", count_);
    host_.draw(true);
}

void BleScanTool::drawBody() {
    auto& d = M5.Display;
    d.setCursor(8, 29); d.printf("BLE advertisements  found:%u", count_);
    int y = 40;
    for (uint8_t i = 0; i < count_ && i < 5; ++i) {
        d.setCursor(8, y); d.printf("%ddB %.12s %.8s", rssi_[i], name_[i], address_[i] + 9);
        y += 12;
    }
    d.setCursor(8, 99); d.print("ENTER: BLE advertisement scan");
}
