#include "receivers.h"
#include "meter.h"
#include "protocol.h"

#include <algorithm>
#include <vector>

namespace rx {

namespace {

constexpr size_t kQuickLevelsLen = 18;  // QUICKLEVELS_BITS
constexpr size_t kSubChannelLen = 52;   // SUBCH_INFO_BITS; cSUBCH carries one per side
constexpr float kModuleTimeout = 6.f;   // the old RX12 page's offline time
// A quick-levels block outside these is garbage. rx8_desktop accepts 450.0-1000.0
// MHz; the top is raised to the 1200.0 MHz an RX12 head accepts.
constexpr int kLowestFreq = 4500;
constexpr int kHighestFreq = 12000;
constexpr int kMaxFormat = 10;  // highest modulation code
constexpr int kStereo = 2;      // modulation code while hearing a stereo transmitter

int U16(const unsigned char* b) { return b[0] | (b[1] << 8); }

// Audio bytes are signed dB where 0 is -20 dBFS. The meters show the 40 dB below full scale.
float AudioLevel(unsigned char raw) {
    float db = (float)(signed char)raw - 20.f;
    return std::clamp((db + 40.f) / 40.f, 0.f, 1.f);
}

std::string Text(const unsigned char* b, size_t max) {
    std::string s;
    for (size_t i = 0; i < max && b[i]; ++i)
        s += (b[i] >= 32 && b[i] < 127) ? (char)b[i] : '?';
    return s;
}

// Transmitter names are padded to their field width with underscores.
std::string TxName(const unsigned char* b) {
    std::string s = Text(b, 15);
    for (char& c : s)
        if (c == '_') c = ' ';
    s.erase(s.find_last_not_of(' ') + 1);
    return s;
}

} // namespace

// QUICKLEVELS_BITS: RF A and B, audio A left, flags A, audio A right, flags B,
// battery nibbles, audio B left and right, three error counts, frequency A and
// B, then transport (2 bits per side) and quality.
void Receivers::quickLevels(int m, const unsigned char* b, bool wholeUnit) {
    const int format[2] = { b[3] & 0x0F, b[5] & 0x0F };
    const int freq[2] = { U16(b + 12), U16(b + 14) };
    const bool single = (b[5] & 0x10) != 0;
    if (format[0] > kMaxFormat || format[1] > kMaxFormat) return;
    if (freq[0] < kLowestFreq || freq[0] > kHighestFreq) return;
    if (!single && (freq[1] < kLowestFreq || freq[1] > kHighestFreq)) return;
    Module& mod = modules[m];
    // In a packet for the whole unit, struct version 1 and later clear the valid
    // bit for a slot with no module.
    const bool versioned = ((b[5] >> 5) & 3) != 0;
    const bool valid = (b[5] & 0x80) != 0;
    if (wholeUnit && versioned && !valid) {
        mod.present = false;
        return;
    }
    mod.present = mod.heard = true;
    mod.silent = 0;
    mod.single = single;
    const bool lock[2] = { (b[3] & 0x40) != 0, (b[3] & 0x80) != 0 };
    for (int s = 0; s < 2; ++s) {
        Side& side = mod.side[s];
        side.rf = b[s];
        side.freq = freq[s];
        side.battery = s ? b[6] >> 4 : b[6] & 0x0F;
        // A single-mode module may report its lock on either bit.
        side.locked = single ? (lock[0] || lock[1]) : lock[s];
        side.stereo = format[s] == kStereo;
        side.transport = (b[16] >> (2 * s)) & 3;
    }
    MeterBank::instance().setLevels(MeterSource(meterPrefix, m), { AudioLevel(b[2]), AudioLevel(b[4]),
                                                                   AudioLevel(b[7]), AudioLevel(b[8]) });
}

bool Receivers::handle(uint8_t cmd, uint8_t src, const std::string& data) {
    if (!IsReceiverPacket(cmd, data)) return false;
    const auto* b = (const unsigned char*)data.data();
    const size_t n = data.size();
    const bool fromModule = src < kMaxModules;
    switch (cmd) {
    case proto::cVersion:
        version = Text(b, n);
        model = ModelFromVersion(version);
        break;
    case proto::cQUICKLEVELS:
        // An RX8 sends one packet from module 0 with every module in order. An
        // RX12 sends one packet per module, from that module.
        if (n >= 4 * kQuickLevelsLen) {
            for (int m = 0; m < kMaxModules && (m + 1) * kQuickLevelsLen <= n; ++m)
                quickLevels(m, b + m * kQuickLevelsLen, true);
        } else if (fromModule) {
            quickLevels(src, b, false);
        }
        break;
    case proto::cSUBCH:
        if (fromModule) {
            Module& mod = modules[src];
            mod.heard = true;
            for (int s = 0; s < 2 && (s + 1) * kSubChannelLen <= n; ++s) {
                // An unlocked side reports zeros, not its last transmitter.
                if (!mod.side[s].locked) continue;
                const unsigned char* p = b + s * kSubChannelLen;
                mod.side[s].txId = p[23];
                mod.side[s].txName = TxName(p + 24);
            }
        }
        break;
    case proto::cSOFTVER:
        if (fromModule) {
            modules[src].heard = true;
            modules[src].software = Text(b, n);
        }
        break;
    case proto::cRXFORMAT:
        // Side A's range in whole MHz at bytes 4-7. rx8_desktop uses it for
        // both sides; side B's fields read wider than the hardware.
        if (fromModule && n >= 8) {
            modules[src].heard = true;
            modules[src].minFreq = U16(b + 4) * 10;
            modules[src].maxFreq = U16(b + 6) * 10;
        }
        break;
    default:
        break;
    }
    return true;
}

void Receivers::tick(float seconds) {
    for (Module& m : modules) {
        if (!m.present) continue;
        m.silent += seconds;
        if (m.silent >= kModuleTimeout) m.present = false;
    }
}

void Receivers::clear() {
    std::string prefix = meterPrefix;
    *this = Receivers();
    meterPrefix = prefix;
}

int Receivers::moduleCount() const {
    int n = model == Model::RX12 ? 6 : model == Model::RX16 ? 8 : 4;
    for (int m = 0; m < kMaxModules; ++m)
        if (modules[m].heard) n = std::max(n, m + 1);
    return n;
}

bool Receivers::anyPresent() const {
    for (const Module& m : modules)
        if (m.present) return true;
    return false;
}

bool Receivers::needsModeBytes() const {
    return model == Model::RX8 || model == Model::RX16 || model == Model::MRX;
}

void Receivers::frequencyRange(int module, int* lo, int* hi) const {
    const Module& m = modules[module];
    if (m.minFreq > 0 && m.maxFreq > m.minFreq) {
        *lo = std::max(m.minFreq, kLowestFreq);
        *hi = std::min(m.maxFreq, kHighestFreq);
    } else {
        // No cRXFORMAT reply (an RX12 head does not answer one): what the RX12
        // head accepts (Parse_FreqBlock_Remote).
        *lo = 4700;
        *hi = 12000;
    }
}

bool IsReceiverPacket(uint8_t cmd, const std::string& data) {
    switch (cmd) {
    case proto::cQUICKLEVELS: return data.size() >= kQuickLevelsLen;
    case proto::cSUBCH: return data.size() >= kSubChannelLen;
    case proto::cCHANNEL:
    case proto::cIDCODE:
    case proto::cMODEBYTES:
    case proto::cSOFTVER:
    case proto::cRXFORMAT:
        return true;
    case proto::cVersion: return ModelFromVersion(data) != Model::Unknown;
    default: return false;
    }
}

Model ModelFromVersion(const std::string& text) {
    // The model is the first word: "RX-12" or "RX-12RM" for an RX12, "RX8", or
    // "MRX" for a lone module. An RX12 may end the string with a user-set name.
    std::string s;
    for (char c : text) {
        if (!c || c == ' ') break;
        if (c != '-') s += c;
    }
    if (s.find("RX8") != std::string::npos) return Model::RX8;
    if (s.find("RX12") != std::string::npos) return Model::RX12;
    if (s.find("RX16") != std::string::npos) return Model::RX16;
    if (s.find("MRX") != std::string::npos) return Model::MRX;
    return Model::Unknown;
}

const char* ModelName(Model m) {
    switch (m) {
    case Model::RX8: return "RX8";
    case Model::RX12: return "RX12";
    case Model::RX16: return "RX16";
    case Model::MRX: return "MRX";
    default: return "Receiver";
    }
}

std::string MeterSource(const std::string& prefix, int module) {
    return prefix + std::to_string(module);
}

// CHANNEL_BITS: frequency A and B as little-endian 32-bit, 100 kHz units. -1
// leaves a side alone: an MRX skips values of 0 or less, an RX12 head skips
// anything outside 470.0-1200.0 MHz. A single-mode module tunes both sides to A.
std::string FrequencyPayload(int side, int freq) {
    std::string out;
    for (int s = 0; s < 2; ++s) {
        uint32_t v = s == side ? (uint32_t)freq : 0xFFFFFFFFu;
        for (int i = 0; i < 4; ++i) out += (char)((v >> (8 * i)) & 0xFF);
    }
    return out;
}

// MODE_BYTES: version 1, then the quick-levels, sub-channel and QRX program
// intervals in 4 ms ticks. The module turns off anything faster than it allows,
// so the QRX program report is sent as the shortest tick, as rx8_desktop does.
std::string ModeBytesPayload(int quickLevelsMs, int subChannelMs) {
    auto ticks = [](int ms) { return (char)std::clamp(ms / 4, 4, 255); };
    return std::string{ (char)1, ticks(quickLevelsMs), ticks(subChannelMs), ticks(0) };
}

} // namespace rx
