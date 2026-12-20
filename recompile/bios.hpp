#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>

namespace retroport {
// Per invocation of a translated program. Models the BIOS interrupt gate
// only, without modifying host thread scheduling or Windows interrupts.
struct Bios {
    bool enabled = false;
    void syscall(uint32_t* regs, uint32_t pc) {
        switch (regs[4]) {
        case 1:
            regs[2] = enabled ? 1u : 0u;
            enabled = false;
            break;
        case 2:
            enabled = true;
            break;
        default:
            throw std::runtime_error("Unsupported BIOS service r4=" +
                std::to_string(regs[4]) + " at PC " + std::to_string(pc));
        }
    }
};
}
