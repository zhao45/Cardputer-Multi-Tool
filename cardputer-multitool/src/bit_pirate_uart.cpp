#include "uart_tool.h"

#include <M5Unified.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <driver/gpio.h>

#include "bit_pirate_parsers.h"

namespace {
constexpr uint32_t BaudRates[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400};
constexpr size_t BaudRateCount = sizeof(BaudRates) / sizeof(BaudRates[0]);
constexpr uint32_t AutoBaudWindowMs = 400;

volatile uint32_t gLastUartEdgeUs = 0;
volatile uint32_t gMinUartPulseUs = UINT32_MAX;
volatile uint32_t gUartEdgeCount = 0;
portMUX_TYPE gAutoBaudMux = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR captureUartBitEdge() {
    const uint32_t now = micros();
    portENTER_CRITICAL_ISR(&gAutoBaudMux);
    if (gLastUartEdgeUs != 0) {
        const uint32_t width = now - gLastUartEdgeUs;
        if (width >= 3) {
            if (width < gMinUartPulseUs) gMinUartPulseUs = width;
            gUartEdgeCount = gUartEdgeCount + 1;
        }
    }
    gLastUartEdgeUs = now;
    portEXIT_CRITICAL_ISR(&gAutoBaudMux);
}
}  // namespace

void UartTool::enter(bool halfDuplex) {
    stopAutoBaud();
    halfDuplexMode_ = halfDuplex;
    const PinOwner owner = halfDuplex ? PinOwner::HdUart : PinOwner::Uart;
    if (!pins_.acquire(BoardPins::GroveSdaRx, owner) ||
        (!halfDuplex && !pins_.acquire(BoardPins::GroveSclTx, owner))) {
        pins_.releaseAll(owner);
        std::strcpy(host_.statusBuffer(), "UART pins unavailable");
        host_.draw(true);
        return;
    }
    baudIndex_ = 0;
    uint32_t bestDifference = UINT32_MAX;
    for (uint8_t i = 0; i < BaudRateCount; ++i) {
        const uint32_t difference = BaudRates[i] > config_.uartBaud
                                        ? BaudRates[i] - config_.uartBaud
                                        : config_.uartBaud - BaudRates[i];
        if (difference < bestDifference) {
            bestDifference = difference;
            baudIndex_ = i;
        }
    }
    hexMode_ = false;
    serialInputLength_ = 0;
    serialInput_[0] = '\0';
    clearReceiveBuffers();
    restart(halfDuplex);
    std::strcpy(host_.statusBuffer(),
                halfDuplex ? "Half-duplex G1 ready (Hi-Z RX)" : "UART ready; 3.3V TTL only");
    host_.draw(true);
}

void UartTool::clearReceiveBuffers() {
    serialOutputLength_ = 0;
    serialOutput_[0] = '\0';
    rawRxCount_ = 0;
}

void UartTool::restart(bool halfDuplex) {
    stopAutoBaud();
    Serial1.end();
    const int8_t rx = BoardPins::GroveSdaRx;
    const int8_t tx = halfDuplex ? -1 : BoardPins::GroveSclTx;
    Serial1.begin(BaudRates[baudIndex_], SERIAL_8N1, rx, tx);
    halfDuplexTransmitting_ = false;
}

void UartTool::tick(const BitPirateInput& input, bool halfDuplex) {
    halfDuplexMode_ = halfDuplex;
    if (halfDuplexTransmitting_ || autoBaudActive_) return;

    if (input.tab) {
        baudIndex_ = static_cast<uint8_t>((baudIndex_ + 1) % BaudRateCount);
        restart(halfDuplex);
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                      "Baud changed to %lu", BaudRates[baudIndex_]);
        host_.draw(true);
        return;
    }
    if (input.right) {
        hexMode_ = !hexMode_;
        serialInputLength_ = 0;
        serialInput_[0] = '\0';
        std::strcpy(host_.statusBuffer(),
                    hexMode_ ? "HEX mode (e.g. AA 55 0D)" : "ASCII mode (sends CRLF)");
        host_.draw(true);
        return;
    }
    if (input.left) {
        clearReceiveBuffers();
        std::strcpy(host_.statusBuffer(), "Receive buffer cleared");
        host_.draw(true);
        return;
    }
    if (input.up) {
        startAutoBaud(halfDuplex);
        return;
    }
    if (input.backspace) {
        if (serialInputLength_ > 0) {
            serialInput_[--serialInputLength_] = '\0';
            host_.draw(true);
        }
        return;
    }
    if (input.enter) {
        sendLine(halfDuplex);
        return;
    }
    if (input.key >= 32 && input.key <= 126 && serialInputLength_ < sizeof(serialInput_) - 1) {
        if (hexMode_) {
            const char c = input.key;
            const bool validHexChar = std::isxdigit(static_cast<unsigned char>(c)) ||
                                      c == ' ' || c == 'x' || c == 'X';
            if (!validHexChar) return;
        }
        serialInput_[serialInputLength_++] = input.key;
        serialInput_[serialInputLength_] = '\0';
        host_.draw(true);
    }
}

void UartTool::sendLine(bool halfDuplex) {
    uint8_t hexBytes[24]{};
    size_t bytesToSend = 0;

    if (hexMode_) {
        if (!BitPirateParsers::parseHexBytes(serialInput_, hexBytes, sizeof(hexBytes), bytesToSend)) {
            std::strcpy(host_.statusBuffer(), "Invalid HEX (use e.g. AA 55 0D)");
            host_.draw(true);
            return;
        }
    } else {
        bytesToSend = serialInputLength_ + 2;
    }

    if (halfDuplex) {
        Serial1.end();
        Serial1.begin(BaudRates[baudIndex_], SERIAL_8N1, -1, BoardPins::GroveSdaRx);
    }

    if (hexMode_) {
        Serial1.write(hexBytes, bytesToSend);
    } else {
        Serial1.write(reinterpret_cast<const uint8_t*>(serialInput_), serialInputLength_);
        Serial1.write('\r');
        Serial1.write('\n');
    }

    serialInputLength_ = 0;
    serialInput_[0] = '\0';

    if (halfDuplex) {
        const uint32_t transmitMs = static_cast<uint32_t>(
            (bytesToSend * 10ULL * 1000ULL + BaudRates[baudIndex_] - 1) /
            BaudRates[baudIndex_]);
        halfDuplexTransmitting_ = true;
        halfDuplexRxAt_ = millis() + transmitMs + 3;
        std::strcpy(host_.statusBuffer(), "Half-duplex TX; auto-resuming RX");
    } else if (hexMode_) {
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                      "Sent %u raw byte(s)", static_cast<unsigned>(bytesToSend));
    } else {
        std::strcpy(host_.statusBuffer(), "Queued line with CRLF");
    }
    host_.draw(true);
}

void UartTool::finishHalfDuplexTransmit() {
    Serial1.flush(false);
    Serial1.end();
    pins_.setInput(BoardPins::GroveSdaRx, PinOwner::HdUart);
    Serial1.begin(BaudRates[baudIndex_], SERIAL_8N1, BoardPins::GroveSdaRx, -1);
    halfDuplexTransmitting_ = false;
    std::strcpy(host_.statusBuffer(), "Half-duplex RX ready (wire is Hi-Z)");
    host_.draw(true);
}

void UartTool::startAutoBaud(bool halfDuplex) {
    stopAutoBaud();
    Serial1.end();
    const PinOwner owner = halfDuplex ? PinOwner::HdUart : PinOwner::Uart;
    pins_.setInput(BoardPins::GroveSdaRx, owner);

    portENTER_CRITICAL(&gAutoBaudMux);
    gLastUartEdgeUs = 0;
    gMinUartPulseUs = UINT32_MAX;
    gUartEdgeCount = 0;
    portEXIT_CRITICAL(&gAutoBaudMux);

    attachInterrupt(BoardPins::GroveSdaRx, captureUartBitEdge, CHANGE);
    autoBaudActive_ = true;
    autoBaudDeadline_ = millis() + AutoBaudWindowMs;
    std::strcpy(host_.statusBuffer(), "Auto-baud: listening on G1 (400ms)...");
    host_.draw(true);
}

void UartTool::pollAutoBaud() {
    uint32_t edges;
    uint32_t minPulse;
    portENTER_CRITICAL(&gAutoBaudMux);
    edges = gUartEdgeCount;
    minPulse = gMinUartPulseUs;
    portEXIT_CRITICAL(&gAutoBaudMux);

    const bool expired = static_cast<int32_t>(millis() - autoBaudDeadline_) >= 0;
    if (!expired && edges < 40) {
        return;
    }

    stopAutoBaud();
    const uint32_t detected = edges >= 6 ? BitPirateParsers::estimateBaudFromPulseUs(minPulse) : 0;
    if (detected != 0) {
        for (uint8_t i = 0; i < BaudRateCount; ++i) {
            if (BaudRates[i] == detected) {
                baudIndex_ = i;
                break;
            }
        }
        restart(halfDuplexMode_);
        std::snprintf(host_.statusBuffer(), BitPirateToolHost::StatusBufferSize,
                      "Auto-baud: %lu (%lu us min bit)", detected, minPulse);
    } else {
        restart(halfDuplexMode_);
        std::strcpy(host_.statusBuffer(), "Auto-baud: no clean signal on G1");
    }
    host_.draw(true);
}

void UartTool::stopAutoBaud() {
    if (autoBaudActive_) {
        detachInterrupt(BoardPins::GroveSdaRx);
        autoBaudActive_ = false;
    }
}

void UartTool::poll() {
    if (autoBaudActive_) {
        pollAutoBaud();
        return;
    }
    if (halfDuplexTransmitting_) return;
    bool changed = false;
    for (uint8_t processed = 0; processed < 64 && Serial1.available() > 0; ++processed) {
        const int value = Serial1.read();
        if (value >= 0) {
            appendReceivedByte(static_cast<uint8_t>(value));
            changed = true;
        }
    }
    if (changed) host_.draw(false);
}

void UartTool::appendReceivedByte(uint8_t value) {
    if (rawRxCount_ >= sizeof(rawRx_)) {
        std::memmove(rawRx_, rawRx_ + 1, sizeof(rawRx_) - 1);
        rawRxCount_ = sizeof(rawRx_) - 1;
    }
    rawRx_[rawRxCount_++] = value;

    if (value == '\r') return;
    char displayChar = (value == '\n') ? ' ' : static_cast<char>(value);
    if (displayChar < 32 || displayChar > 126) displayChar = '.';
    if (displayChar == ' ' && serialOutputLength_ > 0 &&
        serialOutput_[serialOutputLength_ - 1] == ' ') {
        return;
    }
    if (serialOutputLength_ >= sizeof(serialOutput_) - 1) {
        std::memmove(serialOutput_, serialOutput_ + 1, sizeof(serialOutput_) - 2);
        serialOutputLength_ = sizeof(serialOutput_) - 2;
    }
    serialOutput_[serialOutputLength_++] = displayChar;
    serialOutput_[serialOutputLength_] = '\0';
}

void UartTool::drawBody(bool halfDuplex) {
    auto& d = M5.Display;
    d.setCursor(8, 29);
    d.printf("%s %lu [%s]%s", halfDuplex ? "HD G1" : "G1:RX G2:TX",
             BaudRates[baudIndex_], hexMode_ ? "HEX" : "ASCII",
             halfDuplexTransmitting_ ? " TX" : "");

    if (hexMode_) {
        d.setCursor(8, 43);
        d.print("RX:");
        const uint8_t firstRow = std::min<uint8_t>(rawRxCount_, 11);
        for (uint8_t i = 0; i < firstRow; ++i) d.printf(" %02X", rawRx_[i]);
        if (rawRxCount_ > 11) {
            d.setCursor(8, 55);
            d.print("   ");
            for (uint8_t i = 11; i < rawRxCount_; ++i) d.printf(" %02X", rawRx_[i]);
        }
    } else {
        const size_t len = serialOutputLength_;
        if (len <= 33) {
            d.setCursor(8, 43);
            d.printf("RX: %.33s", serialOutput_);
        } else {
            const size_t start = len > 66 ? (len - 66) : 0;
            d.setCursor(8, 43);
            d.printf("RX: %.33s", serialOutput_ + start);
            d.setCursor(8, 55);
            d.printf("    %.33s", serialOutput_ + start + 33);
        }
    }

    const size_t inputOffset = serialInputLength_ > 35 ? (serialInputLength_ - 35) : 0;
    d.setCursor(8, 70);
    d.printf("> %.35s", serialInput_ + inputOffset);
    d.setCursor(8, 84);
    d.print("ENTER send | TAB baud | BKSP del");
    d.setCursor(8, 96);
    d.print("Fn+R hex | Fn+U autobaud | Fn+L clr");
}

void UartTool::leave() {
    stopAutoBaud();
    Serial1.end();
    halfDuplexTransmitting_ = false;
    pins_.releaseAll(PinOwner::Uart);
    pins_.releaseAll(PinOwner::HdUart);
}

void UartTool::finishTransmitIfReady() {
    if (halfDuplexTransmitting_ && static_cast<int32_t>(millis() - halfDuplexRxAt_) >= 0) {
        finishHalfDuplexTransmit();
    }
}
