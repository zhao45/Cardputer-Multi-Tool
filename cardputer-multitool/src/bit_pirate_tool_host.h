#pragma once

#include <cstddef>

class BitPirateToolHost {
public:
    static constexpr size_t StatusBufferSize = 80;
    virtual ~BitPirateToolHost() = default;
    virtual char* statusBuffer() = 0;
    virtual void draw(bool force) = 0;
};
