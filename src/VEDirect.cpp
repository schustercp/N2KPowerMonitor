#include "VEDirect.h"
#include <cstdlib>
#include <cstring>

VEDirect::VEDirect(HardwareSerial &port)
    : _serial(port), _data{}, _state(IDLE), _checksum(0), _labelIdx(0), _valueIdx(0)
{
    _data.temperature = INT32_MIN;
    _data.timeToGo = -1;
    _data.valid = false;
    _label[0] = '\0';
    _value[0] = '\0';
}

void VEDirect::begin()
{
    // VE.Direct text protocol runs at 19200 8N1
    _serial.begin(19200);
}

void VEDirect::update()
{
    while (_serial.available())
    {
        processByte(static_cast<uint8_t>(_serial.read()));
    }
}

void VEDirect::processByte(uint8_t b)
{
    _checksum += b;

    switch (_state)
    {
    case IDLE:
        if (b == '\r')
        {
            _state = RECORD_BEGIN;
        }
        break;

    case RECORD_BEGIN:
        if (b == '\n')
        {
            _labelIdx = 0;
            _state = LABEL;
        }
        else
        {
            _state = IDLE;
        }
        break;

    case LABEL:
        if (b == '\t')
        {
            _label[_labelIdx] = '\0';
            _valueIdx = 0;

            // The "Checksum" field label means the next byte is the checksum value
            if (strcmp(_label, "Checksum") == 0)
            {
                _state = CHECKSUM;
            }
            else
            {
                _state = VALUE;
            }
        }
        else if (_labelIdx < kMaxLabel - 1)
        {
            _label[_labelIdx++] = static_cast<char>(b);
        }
        break;

    case VALUE:
        if (b == '\r')
        {
            _value[_valueIdx] = '\0';
            processField();
            _state = RECORD_BEGIN; // expect '\n' next
        }
        else if (_valueIdx < kMaxValue - 1)
        {
            _value[_valueIdx++] = static_cast<char>(b);
        }
        break;

    case CHECKSUM:
        // The checksum byte itself was already added to _checksum.
        // A valid block sums to 0 (mod 256).
        if (_checksum == 0)
        {
            _data.valid = true;
        }
        _checksum = 0;
        _state = IDLE;
        break;
    }
}

void VEDirect::processField()
{
    // Match label and store value.
    // All integer values are parsed with strtol for safety.

    if (strcmp(_label, "V") == 0)
    {
        _data.voltage = strtol(_value, nullptr, 10);
    }
    else if (strcmp(_label, "I") == 0)
    {
        _data.current = strtol(_value, nullptr, 10);
    }
    else if (strcmp(_label, "P") == 0)
    {
        _data.power = strtol(_value, nullptr, 10);
    }
    else if (strcmp(_label, "SOC") == 0)
    {
        _data.soc = static_cast<int16_t>(strtol(_value, nullptr, 10));
    }
    else if (strcmp(_label, "CE") == 0)
    {
        _data.consumedAh = strtol(_value, nullptr, 10);
    }
    else if (strcmp(_label, "TTG") == 0)
    {
        _data.timeToGo = strtol(_value, nullptr, 10);
    }
    else if (strcmp(_label, "T") == 0)
    {
        _data.temperature = strtol(_value, nullptr, 10);
    }
    else if (strcmp(_label, "AR") == 0)
    {
        _data.alarmReason = static_cast<uint16_t>(strtoul(_value, nullptr, 10));
    }
    else if (strcmp(_label, "PID") == 0)
    {
        _data.productId = static_cast<uint16_t>(strtoul(_value, nullptr, 16));
    }
    else if (strcmp(_label, "FW") == 0)
    {
        _data.fwVersion = static_cast<uint16_t>(strtoul(_value, nullptr, 16));
    }
}
