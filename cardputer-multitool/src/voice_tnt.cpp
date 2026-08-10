#include "voice_tnt.h"

#include <M5Unified.h>
#include <algorithm>
#include <cstring>

#include "version.h"

void VoiceTnt::enter() {
    state_ = State::Idle;
    bridgeConnected_ = false;
    previousSpaceHeld_ = false;
    std::strcpy(message_, "Hold SPACE to talk");
    lastHelloAt_ = 0;
    draw(true);
}

void VoiceTnt::leave() {
    if (state_ == State::Recording) {
        cancel();
    }
    M5.Mic.end();
    state_ = State::Idle;
}

void VoiceTnt::tick(bool spaceHeld, bool cancelPressed) {
    handleIncoming();

    const uint32_t now = millis();
    if (state_ != State::Recording && now - lastHelloAt_ >= 3000) {
        static constexpr char hello[] = "Cardputer Multi-Tool " CARDPUTER_MULTITOOL_VERSION;
        transport_.send(VoiceProtocol::MessageType::Hello, 0,
                        reinterpret_cast<const uint8_t*>(hello), sizeof(hello) - 1);
        lastHelloAt_ = now;
    }

    if (cancelPressed) {
        cancel();
        draw(true);
        previousSpaceHeld_ = spaceHeld;
        return;
    }

    if (spaceHeld && !previousSpaceHeld_ && state_ != State::Recording) {
        startRecording();
    }
    if (spaceHeld && state_ == State::Recording) {
        captureChunk();
        if (millis() - recordStartedAt_ >= static_cast<uint32_t>(config_.voiceMaxSeconds) * 1000u) {
            finishRecording();
        }
    }
    if (!spaceHeld && previousSpaceHeld_ && state_ == State::Recording) {
        finishRecording();
    }

    previousSpaceHeld_ = spaceHeld;
    draw(false);
}

void VoiceTnt::startRecording() {
    ++requestId_;
    if (requestId_ == 0) {
        requestId_ = 1;
    }

    M5.Speaker.end();
    if (!M5.Mic.begin()) {
        state_ = State::Error;
        std::strcpy(message_, "Microphone init failed");
        return;
    }

    VoiceProtocol::AudioFormat format{
        config_.voiceSampleRate,
        1,
        16,
    };
    if (!transport_.send(VoiceProtocol::MessageType::AudioBegin, requestId_,
                         reinterpret_cast<const uint8_t*>(&format), sizeof(format))) {
        M5.Mic.end();
        state_ = State::Error;
        std::strcpy(message_, "USB transport failed");
        return;
    }

    audioBytes_ = 0;
    level_ = 0;
    recordQueueIndex_ = 0;
    queuedBuffers_ = 0;
    recordStartedAt_ = millis();
    state_ = State::Recording;
    std::strcpy(message_, "Release SPACE to send");
    draw(true);
}

void VoiceTnt::captureChunk() {
    const size_t samples = std::min<size_t>(config_.voiceChunkSamples, MaxChunkSamples);
    if (!M5.Mic.record(pcm_[recordQueueIndex_], samples, config_.voiceSampleRate)) {
        return;
    }

    // M5Unified records asynchronously. Keep three fixed buffers and only send
    // the buffer that is two queue positions behind the newly accepted one.
    recordQueueIndex_ = (recordQueueIndex_ + 1) % 3;
    if (queuedBuffers_ < 2) {
        ++queuedBuffers_;
        return;
    }
    int16_t* completed = pcm_[recordQueueIndex_];

    int32_t peak = 0;
    for (size_t index = 0; index < samples; ++index) {
        const int32_t sample = completed[index];
        peak = std::max<int32_t>(peak, sample < 0 ? -sample : sample);
    }
    level_ = static_cast<uint16_t>(std::min<int32_t>(100, peak * 100 / 32767));

    const uint32_t bytes = samples * sizeof(int16_t);
    if (!transport_.send(VoiceProtocol::MessageType::AudioChunk, requestId_,
                         reinterpret_cast<const uint8_t*>(completed), bytes)) {
        M5.Mic.end();
        state_ = State::Error;
        std::strcpy(message_, "Audio send failed");
        return;
    }
    audioBytes_ += bytes;
}

void VoiceTnt::finishRecording() {
    M5.Mic.end();
    if (audioBytes_ == 0) {
        state_ = State::Error;
        std::strcpy(message_, "No audio captured");
        return;
    }
    transport_.send(VoiceProtocol::MessageType::AudioEnd, requestId_);
    state_ = State::WaitingResult;
    std::strcpy(message_, "Recognizing speech...");
    draw(true);
}

void VoiceTnt::cancel() {
    if (state_ == State::Recording) {
        M5.Mic.end();
        static constexpr char cancelled[] = "cancelled";
        transport_.send(VoiceProtocol::MessageType::Status, requestId_,
                        reinterpret_cast<const uint8_t*>(cancelled), sizeof(cancelled) - 1);
    }
    state_ = State::Cancelled;
    std::strcpy(message_, "Cancelled");
}

void VoiceTnt::handleIncoming() {
    VoicePacket packet;
    while (transport_.poll(packet)) {
        if (packet.type == VoiceProtocol::MessageType::HelloAck) {
            bridgeConnected_ = true;
        } else if (packet.type == VoiceProtocol::MessageType::Transcript &&
                   packet.requestId == requestId_) {
            state_ = State::ResultReceived;
            setMessage(packet.payload, packet.length);
        } else if (packet.type == VoiceProtocol::MessageType::Status &&
                   (packet.requestId == requestId_ || packet.requestId == 0)) {
            setMessage(packet.payload, packet.length);
        } else if (packet.type == VoiceProtocol::MessageType::Error &&
                   (packet.requestId == requestId_ || packet.requestId == 0)) {
            state_ = State::Error;
            setMessage(packet.payload, packet.length);
        } else if (packet.type == VoiceProtocol::MessageType::Ping) {
            transport_.send(VoiceProtocol::MessageType::Pong, packet.requestId);
        }
    }
}

void VoiceTnt::setMessage(const uint8_t* bytes, uint32_t length) {
    const size_t copyLength = std::min<size_t>(length, sizeof(message_) - 1);
    std::memcpy(message_, bytes, copyLength);
    message_[copyLength] = '\0';
}

const char* VoiceTnt::stateLabel() const {
    switch (state_) {
        case State::Idle: return "Ready";
        case State::Recording: return "Recording";
        case State::WaitingResult: return "Waiting";
        case State::ResultReceived: return "Complete";
        case State::Error: return "Error";
        case State::Cancelled: return "Cancelled";
    }
    return "Unknown";
}

void VoiceTnt::draw(bool force) {
    const uint32_t now = millis();
    if (!force && now - lastDrawAt_ < 100) {
        return;
    }
    lastDrawAt_ = now;

    auto& display = M5.Display;
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_CYAN, TFT_BLACK);
    display.setTextSize(2);
    display.setCursor(8, 8);
    display.print("VOICE TNT");
    display.setTextSize(1);
    display.setTextColor(TFT_WHITE, TFT_BLACK);
    display.setCursor(8, 36);
    display.printf("Status: %s", stateLabel());
    display.setCursor(8, 50);
    display.printf("Bridge: %s", bridgeConnected_ ? "connected" : "waiting");

    if (state_ == State::Recording) {
        display.setCursor(8, 66);
        display.printf("Time: %.1fs  Level: %u%%",
                       (millis() - recordStartedAt_) / 1000.0f, level_);
        display.drawRect(8, 80, 220, 10, TFT_DARKGREY);
        display.fillRect(9, 81, static_cast<int>(218 * level_ / 100), 8, TFT_GREEN);
    }

    display.setCursor(8, 98);
    display.setTextColor(state_ == State::Error ? TFT_RED : TFT_YELLOW, TFT_BLACK);
    display.printf("%.38s", message_);
    display.setCursor(8, 119);
    display.setTextColor(TFT_DARKGREY, TFT_BLACK);
    display.print("DEL/ESC: Back or cancel");
}
