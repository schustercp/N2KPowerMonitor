#ifndef DHT22_H
#define DHT22_H

#include <Arduino.h>

class DHT22
{
  public:
    struct Reading
    {
        float humidity;    // %RH
        float temperature; // °C
        bool valid;
    };

    explicit DHT22(uint8_t pin);

    void begin(uint8_t pullUpTime = 55);
    bool read(bool force = false);

    const Reading &data() const
    {
        return reading_;
    }

  private:
    static constexpr uint32_t MIN_INTERVAL_MS = 5000;
    static constexpr uint32_t TIMEOUT = UINT32_MAX;

    uint8_t pin_;
    uint8_t pullTime_;
    uint32_t lastReadTime_;
    uint32_t maxCycles_;
    bool lastResult_;
    Reading reading_;

    uint32_t expectPulse(bool level);
};

#endif
