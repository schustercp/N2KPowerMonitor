#include "DHT22.h"

DHT22::DHT22(uint8_t pin)
    : pin_(pin), pullTime_(55), lastReadTime_(0), maxCycles_(0), lastResult_(false), reading_{0.0f, 0.0f, false}
{
}

void DHT22::begin(uint8_t pullUpTime)
{
    pinMode(pin_, INPUT_PULLUP);
    // Set lastReadTime_ so that the first read() call won't be rate-limited.
    lastReadTime_ = millis() - MIN_INTERVAL_MS;
    maxCycles_ = microsecondsToClockCycles(1000); // 1ms timeout
    Serial.print(F("DHT max clock cycles: "));
    Serial.println(maxCycles_, DEC);
    pullTime_ = pullUpTime;
}

uint32_t DHT22::expectPulse(bool level)
{
    uint32_t count = 0;
    while (digitalRead(pin_) == level)
    {
        if (count++ >= maxCycles_)
        {
            return TIMEOUT;
        }
    }
    return count;
}

bool DHT22::read(bool force)
{
    uint32_t currenttime = millis();
    if (!force && ((currenttime - lastReadTime_) < MIN_INTERVAL_MS))
    {
        return lastResult_;
    }
    lastReadTime_ = currenttime;

    uint8_t rawData[5] = {0};

    // Go into high impedance state to let pull-up raise data line level and
    // start the reading process.
    pinMode(pin_, INPUT_PULLUP);
    delay(1);

    // Send start signal: pull low for at least 1ms, then release
    pinMode(pin_, OUTPUT);
    digitalWrite(pin_, LOW);
    delayMicroseconds(1100);

    uint32_t cycles[80];
    {
        // End the start signal by setting data line high for pullTime microseconds.
        pinMode(pin_, INPUT_PULLUP);
        delayMicroseconds(pullTime_);

        // Turn off interrupts temporarily because the next sections
        // are timing critical and we don't want any interruptions.
        noInterrupts();

        // First expect a low signal for ~80 microseconds followed by a high signal
        // for ~80 microseconds again.
        if (expectPulse(LOW) == TIMEOUT)
        {
            interrupts();
            Serial.println(F("DHT timeout waiting for start signal low pulse."));
            lastResult_ = false;
            return lastResult_;
        }
        if (expectPulse(HIGH) == TIMEOUT)
        {
            interrupts();
            Serial.println(F("DHT timeout waiting for start signal high pulse."));
            lastResult_ = false;
            return lastResult_;
        }

        // Now read the 40 bits sent by the sensor. Each bit is sent as a 50
        // microsecond low pulse followed by a variable length high pulse. If the
        // high pulse is ~28 microseconds then it's a 0 and if it's ~70 microseconds
        // then it's a 1. We measure the cycle count of the initial 50us low pulse
        // and use that to compare to the cycle count of the high pulse to determine
        // if the bit is a 0 (high state cycle count < low state cycle count), or a
        // 1 (high state cycle count > low state cycle count).
        for (int i = 0; i < 80; i += 2)
        {
            cycles[i] = expectPulse(LOW);
            cycles[i + 1] = expectPulse(HIGH);
        }

        interrupts();
    } // Timing critical code is now complete.

    // Inspect pulses and determine which ones are 0 or 1.
    for (int i = 0; i < 40; ++i)
    {
        uint32_t lowCycles = cycles[2 * i];
        uint32_t highCycles = cycles[2 * i + 1];
        if ((lowCycles == TIMEOUT) || (highCycles == TIMEOUT))
        {
            Serial.println(F("DHT timeout waiting for pulse."));
            lastResult_ = false;
            return lastResult_;
        }
        rawData[i / 8] <<= 1;
        if (highCycles > lowCycles)
        {
            rawData[i / 8] |= 1;
        }
    }

    // Verify checksum
    if (rawData[4] != ((rawData[0] + rawData[1] + rawData[2] + rawData[3]) & 0xFF))
    {
        Serial.println(F("DHT checksum failure!"));
        lastResult_ = false;
        return lastResult_;
    }

    // Decode humidity (unsigned 16-bit, 0.1% resolution)
    uint16_t rawHumidity = ((uint16_t)rawData[0] << 8) | rawData[1];
    reading_.humidity = rawHumidity * 0.1f;

    // Decode temperature (signed: bit 15 = sign, bits 0-14 = magnitude, 0.1°C resolution)
    float f = ((word)(rawData[2] & 0x7F)) << 8 | rawData[3];
    f *= 0.1f;
    if (rawData[2] & 0x80)
    {
        f *= -1;
    }
    reading_.temperature = f;

    reading_.valid = true;
    lastResult_ = true;
    return lastResult_;
}
