#include "bit_pirate.h"

#include <M5Unified.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <driver/gpio.h>

namespace {
constexpr uint32_t BaudRates[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400};
}

void BitPirateTools::enterUart(bool halfDuplex) {
    cleanupMode();
    mode_ = halfDuplex ? Mode::HdUart : Mode::Uart;
    const PinOwner owner = halfDuplex ? PinOwner::HdUart : PinOwner::Uart;
    if (!pins_.acquire(BoardPins::GroveSdaRx, owner) ||
        (!halfDuplex && !pins_.acquire(BoardPins::GroveSclTx, owner))) {
        pins_.releaseAll(owner);
        std::strcpy(status_, "UART pins unavailable");
        return;
    }
    uartBaudIndex_ = 0;
    uint32_t bestDifference = UINT32_MAX;
    for (uint8_t i = 0; i < sizeof(BaudRates) / sizeof(BaudRates[0]); ++i) {
        const uint32_t difference = BaudRates[i] > config_.uartBaud ? BaudRates[i] - config_.uartBaud : config_.uartBaud - BaudRates[i];
        if (difference < bestDifference) {
            bestDifference = difference;
            uartBaudIndex_ = i;
        }
    }
    serialInputLength_ = serialOutputLength_ = 0;
    serialInput_[0] = serialOutput_[0] = '\0';
    restartUart(halfDuplex);
    std::strcpy(status_, halfDuplex ? "Half-duplex UART ready on G1" : "UART ready; TTL 3.3V only");
    draw(true);
}

void BitPirateTools::restartUart(bool halfDuplex) {
    Serial1.end();
    const int8_t rx = BoardPins::GroveSdaRx;
    // Half-duplex idles as RX-only/Hi-Z. TX is attached only while a line is
    // intentionally being sent, preventing continuous drive on a shared wire.
    const int8_t tx = halfDuplex ? -1 : BoardPins::GroveSclTx;
    Serial1.begin(BaudRates[uartBaudIndex_], SERIAL_8N1, rx, tx);
    halfDuplexTransmitting_ = false;
}

void BitPirateTools::tickUart(const BitPirateInput& input, bool halfDuplex) {
    if (halfDuplexTransmitting_) return;
    if (input.tab) {
        uartBaudIndex_ = static_cast<uint8_t>((uartBaudIndex_ + 1) % (sizeof(BaudRates) / sizeof(BaudRates[0])));
        restartUart(halfDuplex);
        std::snprintf(status_, sizeof(status_), "Baud changed to %lu", BaudRates[uartBaudIndex_]);
        draw(true);
        return;
    }
    const char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(input.key)));
    if (upper == 'C') {
        serialOutputLength_ = 0;
        serialOutput_[0] = '\0';
        std::strcpy(status_, "Receive buffer cleared");
        draw(true);
        return;
    }
    if (input.enter) {
        sendUartLine(halfDuplex);
    } else if (input.key >= 32 && input.key <= 126 && serialInputLength_ < sizeof(serialInput_) - 1) {
        serialInput_[serialInputLength_++] = input.key;
        serialInput_[serialInputLength_] = '\0';
        draw(true);
    }
}

void BitPirateTools::sendUartLine(bool halfDuplex) {
    const size_t bytesToSend = serialInputLength_ + 2;
    if (halfDuplex) {
        Serial1.end();
        Serial1.begin(BaudRates[uartBaudIndex_], SERIAL_8N1, -1, BoardPins::GroveSdaRx);
    }
    Serial1.write(reinterpret_cast<const uint8_t*>(serialInput_), serialInputLength_);
    Serial1.write('\r');
    Serial1.write('\n');
    serialInputLength_ = 0;
    serialInput_[0] = '\0';
    if (halfDuplex) {
        const uint32_t transmitMs = static_cast<uint32_t>(
            (bytesToSend * 10ULL * 1000ULL + BaudRates[uartBaudIndex_] - 1) /
            BaudRates[uartBaudIndex_]);
        halfDuplexTransmitting_ = true;
        halfDuplexRxAt_ = millis() + transmitMs + 3;
        std::strcpy(status_, "Half-duplex TX; RX resumes automatically");
    } else {
        // The UART ring buffer transmits in the background; do not block the UI
        // with Serial.flush().
        std::strcpy(status_, "Queued with CRLF");
    }
    draw(true);
}

void BitPirateTools::finishHalfDuplexTransmit() {
    Serial1.flush(false);
    Serial1.end();
    pins_.setInput(BoardPins::GroveSdaRx, PinOwner::HdUart);
    Serial1.begin(BaudRates[uartBaudIndex_], SERIAL_8N1, BoardPins::GroveSdaRx, -1);
    halfDuplexTransmitting_ = false;
    std::strcpy(status_, "Half-duplex RX ready (wire is Hi-Z)");
    draw(true);
}

void BitPirateTools::pollUart() {
    if (halfDuplexTransmitting_) return;
    bool changed = false;
    for (uint8_t processed = 0; processed < 64 && Serial1.available() > 0; ++processed) {
        const int value = Serial1.read();
        if (value >= 0) {
            appendSerial(static_cast<char>(value));
            changed = true;
        }
    }
    if (changed) draw(false);
}

void BitPirateTools::appendSerial(char value) {
    if (value != '\n' && value != '\r' && (value < 32 || value > 126)) value = '.';
    if (serialOutputLength_ >= sizeof(serialOutput_) - 1) {
        std::memmove(serialOutput_, serialOutput_ + 1, sizeof(serialOutput_) - 2);
        serialOutputLength_ = sizeof(serialOutput_) - 2;
    }
    serialOutput_[serialOutputLength_++] = value;
    serialOutput_[serialOutputLength_] = '\0';
}


void BitPirateTools::drawUart(bool halfDuplex) {
    static constexpr uint32_t BaudRates[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400};
    auto& d = M5.Display;
    d.setCursor(8, 29); d.printf("%s %lu 8N1%s", halfDuplex ? "HD G1" : "RX:G1 TX:G2",
                                BaudRates[uartBaudIndex_], halfDuplexTransmitting_ ? " TX" : "");
    d.setCursor(8, 44); d.printf("RX: %.34s", serialOutput_ + (serialOutputLength_ > 34 ? serialOutputLength_ - 34 : 0));
    d.setCursor(8, 72); d.printf("> %.34s", serialInput_);
    d.setCursor(8, 90); d.print("ENTER send CRLF | TAB baud | C clear");
}
