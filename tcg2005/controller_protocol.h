#pragma once

#include "controller.h"
#include <cstring>
#include <stdexcept>

namespace tcg2005::protocol {
// v11 uses packed, native-endian integers. Never cast an unaligned pointer.
class Reader {
public:
    explicit Reader(const Message& bytes) : bytes(bytes) {}
    template<typename T> T read() {
        if (sizeof(T) > bytes.size() - offset)
            throw std::runtime_error("Truncated v11 data");
        T value;
        std::memcpy(&value, bytes.data() + offset, sizeof(T));
        offset += sizeof(T);
        return value;
    }
    uint8_t byte() { return read<uint8_t>(); }
    uint32_t word() { return read<uint32_t>(); }
    bool flag() {
        auto value = byte();
        if (value > 1) throw std::runtime_error("Invalid v11 flag");
        return value != 0;
    }
    void finish() const {
        if (offset != bytes.size()) throw std::runtime_error("Trailing v11 data");
    }
private:
    const Message& bytes;
    size_t offset = 0;
};

struct Decision {
    uint8_t player;
    std::vector<Choice> choices;
    std::vector<Message> responses;
    bool emptyChain = false;
    std::vector<std::pair<Zone, uint32_t>> searches;
};

Decision decode(const Message& prompt, const BoardView& board);
}  // namespace tcg2005::protocol
