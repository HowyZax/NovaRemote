#pragma once

// AI: Zaxcom wireless receivers on the serial port, 38400 8O1 like a Nova: an
// RX12 with its serial port mode set to REMOTE, an RX8 with RS422 MODE set to
// PC_OR_NOVA, and the coming RX16. Read docs/RX12-RX8-protocol.md first. A
// packet's source byte is the module address. Each module has an A and a B
// side, so module m carries channels 2m+1 and 2m+2; in single mode only A is
// used. An RX8 reports meters only after the PC sends cMODEBYTES. An RX12
// reports on its own. Nova 5.26 and later forward their own MRX packets the
// same way, with receivers 0-3 as the source, while the PC keeps sending it
// cMODEBYTES; app.cpp keeps those in a second Receivers with its own meterPrefix.

#include <cstdint>
#include <string>

namespace rx {

enum class Model { Unknown, RX8, RX12, RX16, MRX };

struct Side {
    int rf = 0;           // antenna RF level, about 30 (noise) to 80 (overload)
    int freq = 0;         // 100 kHz units: 5540 is 554.0 MHz
    int battery = 0;      // transmitter battery, 0-15
    int transport = 0;    // 0 unknown, 1 stop, 2 play, 3 record
    bool locked = false;  // hearing its transmitter
    bool stereo = false;
    int txId = 0;         // transmitter unit number
    std::string txName;
};

struct Module {
    bool present = false;  // quick levels arrived in the last 6 s
    bool heard = false;    // sent anything since the port connected
    bool single = false;   // one transmitter on both antennas
    float silent = 0;      // seconds since the last quick levels
    int minFreq = 0;       // tuning range from cRXFORMAT, 100 kHz units, 0 if unknown
    int maxFreq = 0;
    std::string software;  // cSOFTVER text, e.g. "2-48M(MRX)"
    Side side[2];
};

class Receivers {
public:
    static constexpr int kMaxModules = 16;

    Model model = Model::Unknown;
    std::string version;  // the unit's cVersion text, e.g. "RX8 v2-48 id=E660BCF3237E3433"
    Module modules[kMaxModules];
    std::string meterPrefix = "rx.audio.";  // meter groups are meterPrefix + module; clear() keeps it

    // Decodes one packet. Returns false when it is not from a receiver.
    bool handle(uint8_t cmd, uint8_t src, const std::string& data);
    void tick(float seconds);
    void clear();
    // Cells to show: 4 for an RX8, 6 for an RX12, 8 for an RX16, more if a
    // higher module was heard (two linked RX12 heads use modules 6-11).
    int moduleCount() const;
    bool anyPresent() const;
    bool needsModeBytes() const;
    // Frequencies the module accepts, 100 kHz units.
    void frequencyRange(int module, int* lo, int* hi) const;

private:
    void quickLevels(int module, const unsigned char* b, bool wholeUnit);
};

bool IsReceiverPacket(uint8_t cmd, const std::string& data);
Model ModelFromVersion(const std::string& text);
const char* ModelName(Model m);
// Meter group for a module: A left, A right, B left, B right.
std::string MeterSource(const std::string& prefix, int module);

// cCHANNEL payload that tunes one side and leaves the other alone.
std::string FrequencyPayload(int side, int freq);
// cMODEBYTES payload: how often the module sends quick levels and sub-channel blocks.
std::string ModeBytesPayload(int quickLevelsMs, int subChannelMs);

} // namespace rx
