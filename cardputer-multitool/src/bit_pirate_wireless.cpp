#include "bit_pirate.h"

#include <BLEAdvertisedDevice.h>
#include <BLEDevice.h>
#include <BLEScan.h>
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
}

void BitPirateTools::enterWifi() {
    cleanupMode();
    mode_ = Mode::Wifi;
    wifiCount_ = 0;
    wifiScanning_ = false;
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false, false);
    std::strcpy(status_, "ENTER scans nearby 2.4GHz Wi-Fi");
    draw(true);
}

void BitPirateTools::tickWifi(const BitPirateInput& input) {
    if (input.enter && !wifiScanning_) startWifiScan();
}

void BitPirateTools::startWifiScan() {
    WiFi.scanDelete();
    wifiCount_ = 0;
    // Passive scans do not transmit probe requests to nearby access points.
    const int16_t result = WiFi.scanNetworks(true, true, true, 120);
    if (result == WIFI_SCAN_FAILED) {
        std::strcpy(status_, "Wi-Fi scan failed to start");
        return;
    }
    wifiScanning_ = true;
    std::strcpy(status_, "Wi-Fi scan running...");
    draw(true);
}

void BitPirateTools::pollWifi() {
    const int16_t result = WiFi.scanComplete();
    if (result == WIFI_SCAN_RUNNING) return;
    wifiScanning_ = false;
    if (result < 0) {
        std::strcpy(status_, "Wi-Fi scan failed");
        draw(true);
        return;
    }
    wifiCount_ = static_cast<uint8_t>(std::min<int16_t>(result, 5));
    for (uint8_t i = 0; i < wifiCount_; ++i) {
        const String ssid = WiFi.SSID(i);
        std::strncpy(wifiSsid_[i], ssid.length() ? ssid.c_str() : "(hidden)", sizeof(wifiSsid_[i]) - 1);
        wifiRssi_[i] = static_cast<int8_t>(std::clamp<int32_t>(WiFi.RSSI(i), -127, 20));
        wifiChannel_[i] = static_cast<uint8_t>(WiFi.channel(i));
        wifiOpen_[i] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    }
    std::snprintf(status_, sizeof(status_), "Wi-Fi scan complete: %d network(s)", result);
    WiFi.scanDelete();
    draw(true);
}

void BitPirateTools::enterBluetooth() {
    cleanupMode();
    mode_ = Mode::Bluetooth;
    bleCount_ = 0;
    bleScanning_ = false;
    BLEDevice::init("Cardputer Multi-Tool");
    bleInitialized_ = true;
    BLEScan* scan = BLEDevice::getScan();
    if (scan != nullptr) {
        // Passive BLE scanning receives advertisements without sending scan
        // requests to advertisers.
        scan->setActiveScan(false);
        scan->setInterval(80);
        scan->setWindow(60);
    }
    std::strcpy(status_, "ENTER scans BLE advertisements");
    draw(true);
}

void BitPirateTools::tickBluetooth(const BitPirateInput& input) {
    if (input.enter && !bleScanning_) startBleScan();
}

void BitPirateTools::startBleScan() {
    if (!bleInitialized_) {
        std::strcpy(status_, "Bluetooth is not initialized");
        return;
    }
    BLEScan* scan = BLEDevice::getScan();
    if (scan == nullptr) {
        std::strcpy(status_, "BLE scanner unavailable");
        return;
    }
    portENTER_CRITICAL(&gBleMux);
    gBleSnapshot = BleSnapshot{};
    portEXIT_CRITICAL(&gBleMux);
    scan->clearResults();
    if (!scan->start(4, onBleScanComplete, false)) {
        std::strcpy(status_, "BLE scan failed to start");
        return;
    }
    bleCount_ = 0;
    bleScanning_ = true;
    std::strcpy(status_, "BLE scan running for 4 seconds...");
    draw(true);
}

void BitPirateTools::pollBluetooth() {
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

    bleScanning_ = false;
    bleCount_ = snapshot.count;
    for (uint8_t i = 0; i < bleCount_; ++i) {
        std::memcpy(bleName_[i], snapshot.name[i], sizeof(bleName_[i]));
        std::memcpy(bleAddress_[i], snapshot.address[i], sizeof(bleAddress_[i]));
        bleRssi_[i] = snapshot.rssi[i];
    }
    BLEScan* scan = BLEDevice::getScan();
    if (scan != nullptr) scan->clearResults();
    std::snprintf(status_, sizeof(status_), "BLE scan complete: showing %u strongest", bleCount_);
    draw(true);
}
