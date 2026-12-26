#pragma once

#include <M5Cardputer.h>

#include <app_config.h>
#include "protocol.h"

class VoiceTnt {
public:
    enum class State {
        Idle,
        Recording,
        WaitingResult,
        ResultReceived,
        Error,
        Cancelled,
    };

    VoiceTnt(UsbSerialTransport& transport, const AppConfig& config)
        : transport_(transport), config_(config) {}

    void enter();
    void leave();
    void tick(bool spaceHeld, bool cancelPressed);
    void draw(bool force = false);
    void drawRecordingMeter();
    bool isRecording() const { return state_ == State::Recording; }
    bool isBusy() const { return state_ == State::Recording || state_ == State::WaitingResult; }

private:
    static constexpr size_t MaxChunkSamples = 512;
    void startRecording();
    void captureChunk();
    bool sendChunkBuffer(const int16_t* completed, size_t samples);
    void drainQueuedAudio();
    void finishRecording();
    void cancel();
    void handleIncoming();
    void setMessage(const uint8_t* bytes, uint32_t length);
    const char* stateLabel() const;

    UsbSerialTransport& transport_;
    const AppConfig& config_;
    State state_ = State::Idle;
    uint32_t requestId_ = 0;
    uint32_t recordStartedAt_ = 0;
    uint32_t waitingStartedAt_ = 0;
    uint32_t audioBytes_ = 0;
    uint32_t lastHelloAt_ = 0;
    uint32_t lastBridgeSeenAt_ = 0;
    uint32_t lastDrawAt_ = 0;
    uint16_t level_ = 0;
    bool previousSpaceHeld_ = false;
    bool bridgeConnected_ = false;
    char message_[161] = "Hold SPACE to talk";
    int16_t pcm_[3][MaxChunkSamples]{};
    uint8_t recordQueueIndex_ = 0;
    uint8_t queuedBuffers_ = 0;
};
