#ifndef VEDIRECT_H
#define VEDIRECT_H

#include <Arduino.h>

// VE.Direct text protocol parser for Victron BMV-712 Smart Shunt.
// Processes incoming serial bytes via a state machine and exposes
// the latest parsed values.

class VEDirect
{
  public:
    // Parsed battery data from the BMV-712
    struct Data
    {
        int32_t voltage;      // V   – battery voltage in mV
        int32_t current;      // I   – current in mA (negative = discharging)
        int32_t power;        // P   – instantaneous power in W
        int16_t soc;          // SOC – state of charge in ‰ (0–1000)
        int32_t consumedAh;   // CE  – consumed energy in mAh
        int32_t timeToGo;     // TTG – time to go in minutes (-1 = infinite)
        int32_t temperature;  // T   – temperature in °C (INT32_MIN if unavailable)
        uint16_t alarmReason; // AR  – alarm reason bitmask
        uint16_t productId;   // PID – product ID
        uint16_t fwVersion;   // FW  – firmware version
        bool valid;           // true after first complete, checksum-verified block
    };

    explicit VEDirect(HardwareSerial &port);

    // Call once in setup(). Begins serial at 19200 baud (VE.Direct default).
    void begin();

    // Call every loop iteration. Reads all available bytes from the serial port.
    void update();

    // Returns the most recent parsed data.
    const Data &data() const
    {
        return _data;
    }

  private:
    enum State
    {
        IDLE,
        RECORD_BEGIN,
        LABEL,
        VALUE,
        CHECKSUM
    };

    void processByte(uint8_t b);
    void processField();

    HardwareSerial &_serial;
    Data _data;

    State _state;
    uint8_t _checksum;

    static constexpr size_t kMaxLabel = 16;
    static constexpr size_t kMaxValue = 48;
    char _label[kMaxLabel];
    char _value[kMaxValue];
    uint8_t _labelIdx;
    uint8_t _valueIdx;
};

#endif // VEDIRECT_H
