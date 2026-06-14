
#include <Arduino.h>

// #define NMEA2000_TEENSYX_TX_PIN tNMEA2000_Teensyx::pinAlternate // Force alternate pin with TeensyX
// #define NMEA2000_TEENSYX_RX_PIN tNMEA2000_Teensyx::pinAlternate // Force alternate pin with TeensyX
// #define NMEA2000_TEENSYX_CAN_BUS tNMEA2000_Teensyx::CAN1 // Force CAN bus for TeensyX
// #define NMEA2000_TEENSY_CAN_BUS 1 // If you use Teensy 3.5 or 3.6 and want to use second CAN bus, uncomment this.
#include "DHT22.h"
#include "VEDirect.h"
#include <N2kMessages.h>
#include <NMEA2000.h>
#include <NMEA2000_CAN.h>
#include <NMEA2000_Teensyx.h>

// Wiring: Connect the BMV-712's VE.Direct TX pin to Teensy 4.0 pin 0 (Serial1 RX).
// The VE.Direct cable pinout for Producer is pin 1 = GND, pin 3 = TX (3.3V logic, safe for Teensy).

// BMV-712 connected via VE.Direct on Serial1 (Teensy 4.0 pins 0/1)
VEDirect bmv712(Serial1);

// DHT22 temperature/humidity sensor on pin 3
DHT22 dht22(3);

bool dht22Present = false;
bool veDirectPresent = false;

// List here messages your device will transmit.
const unsigned long TransmitMessages[] PROGMEM = {127506L, 127508L, 127513L, 130313L, 130316L, 0};

// ---  Example of using PROGMEM to hold Product ID.  However, doing this will prevent any updating of
//      these details outside of recompiling the program.
const tNMEA2000::tProductInformation BatteryMonitorProductInformation PROGMEM = {
    2100,                    // N2kVersion
    101,                     // Manufacturer's product code
    "Battery monitor",       // Manufacturer's Model ID
    "1.2.0.16 (2022-10-01)", // Manufacturer's Software version code
    "1.2.0.0 (2022-10-01)",  // Manufacturer's Model version
    "D22X00001",             // Manufacturer's Model serial code
    0,                       // SertificationLevel
    1                        // LoadEquivalency
};

// ---  Example of using PROGMEM to hold Configuration information.  However, doing this will prevent any updating of
//      these details outside of recompiling the program.
const char BatteryMonitorManufacturerInformation[] PROGMEM = "House Battery of Heihei Rere";
const char BatteryMonitorInstallationDescription1[] PROGMEM = "Connected to Victron BMV-712 via VE.Direct";
const char BatteryMonitorInstallationDescription2[] PROGMEM = "";

// Define schedulers for messages. Define schedulers here disabled. Schedulers will be enabled
// on OnN2kOpen so they will be synchronized with system.
// We use own scheduler for each message so that each can have different offset and period.
// Setup periods according PGN definition (see comments on IsDefaultSingleFrameMessage and
// IsDefaultFastPacketMessage) and message first start offsets. Use a bit different offset for
// each message so they will not be sent at same time.
tN2kSyncScheduler DCBatStatusScheduler(false, 1500, 500);
tN2kSyncScheduler DCStatusScheduler(false, 1500, 510);
tN2kSyncScheduler BatConfScheduler(false, 5000, 520); // Non periodic
tN2kSyncScheduler CabinEnvScheduler(false, 5000, 530);

// *****************************************************************************
// Call back for NMEA2000 open. This will be called, when library starts bus communication.
// See NMEA2000.SetOnOpen(OnN2kOpen); on setup()
void OnN2kOpen()
{
    // Start schedulers now.
    DCBatStatusScheduler.UpdateNextTime();
    DCStatusScheduler.UpdateNextTime();
    BatConfScheduler.UpdateNextTime();
    CabinEnvScheduler.UpdateNextTime();
}

// *****************************************************************************
void setup()
{
    // Set Product information
    NMEA2000.SetProductInformation(&BatteryMonitorProductInformation);
    // Set Configuration information
    NMEA2000.SetProgmemConfigurationInformation(BatteryMonitorManufacturerInformation,
                                                BatteryMonitorInstallationDescription1,
                                                BatteryMonitorInstallationDescription2);
    // Set device information
    NMEA2000.SetDeviceInformation(
        1,   // Unique number. Use e.g. Serial number.
        170, // Device function=Battery. See codes on
             // https://web.archive.org/web/20190531120557/https://www.nmea.org/Assets/20120726%20nmea%202000%20class%20&%20function%20codes%20v%202.00.pdf
        35,  // Device class=Electrical Generation. See codes on
            // https://web.archive.org/web/20190531120557/https://www.nmea.org/Assets/20120726%20nmea%202000%20class%20&%20function%20codes%20v%202.00.pdf
        2046, // Just choosen free from code list on
              // https://web.archive.org/web/20190529161431/http://www.nmea.org/Assets/20121020%20nmea%202000%20registration%20list.pdf
        4, 0);

    // Uncomment 3 rows below to see, what device will send to bus
    Serial.begin(115200);
    while (!Serial)
        ;

    // Initialise VE.Direct connection to BMV-712
    bmv712.begin();

    // Initialise DHT22 sensor
    dht22.begin();

    // Detect DHT22
    dht22Present = dht22.read(true);
    Serial.println(dht22Present ? "DHT22: present" : "DHT22: not detected");

    // Detect VEDirect – wait for a valid data block
    {
        uint32_t start = millis();
        while ((millis() - start) < 10000)
        {
            bmv712.update();
            if (bmv712.data().valid)
            {
                veDirectPresent = true;
                break;
            }
        }
    }
    Serial.println(veDirectPresent ? "VEDirect: present" : "VEDirect: not detected");

    // NMEA2000.SetForwardStream(&Serial);
    // NMEA2000.SetForwardType(tNMEA2000::fwdt_Text); // Show in clear text. Leave uncommented for default Actisense
    // format.

    // If you also want to see all traffic on the bus use N2km_ListenAndNode instead of N2km_NodeOnly below
    NMEA2000.SetMode(tNMEA2000::N2km_NodeOnly, 25);
    // NMEA2000.SetDebugMode(tNMEA2000::dm_ClearText);     // Uncomment this, so you can test code without CAN bus chips
    // on Arduino Mega NMEA2000.EnableForward(false);                      // Disable all msg forwarding to USB
    // (=Serial)

    //  NMEA2000.SetN2kCANMsgBufSize(2);                    // For this simple example, limit buffer size to 2, since we
    //  are only sending data
    // Define OnOpen call back. This will be called, when CAN is open and system starts address claiming.
    NMEA2000.SetOnOpen(OnN2kOpen);
    NMEA2000.Open();
}

// *****************************************************************************
void SendN2kBattery()
{
    tN2kMsg N2kMsg;
    const VEDirect::Data &bmvData = bmv712.data();

    if (DCBatStatusScheduler.IsTime())
    {
        DCBatStatusScheduler.UpdateNextTime();
        if (veDirectPresent && bmvData.valid)
        {
            double voltage = bmvData.voltage / 1000.0; // mV -> V
            double current = bmvData.current / 1000.0; // mA -> A
            double tempK = (bmvData.temperature != INT32_MIN) ? CToKelvin(bmvData.temperature) : N2kDoubleNA;
            SetN2kDCBatStatus(N2kMsg, 1, voltage, current, tempK, 1);
            NMEA2000.SendMsg(N2kMsg);
        }
    }

    if (DCStatusScheduler.IsTime())
    {
        DCStatusScheduler.UpdateNextTime();
        if (veDirectPresent && bmvData.valid)
        {
            double soc = bmvData.soc / 10.0; // ‰ -> %
            // TTG: -1 means infinite/not available
            double timeRemaining = (bmvData.timeToGo > 0) ? bmvData.timeToGo * 60.0 // min -> s
                                                          : N2kDoubleNA;
            SetN2kDCStatus(N2kMsg, 1, 1, N2kDCt_Battery, soc, 90, timeRemaining, AhToCoulomb(1800));
            NMEA2000.SendMsg(N2kMsg);
        }
    }

    if (BatConfScheduler.IsTime())
    {
        BatConfScheduler.UpdateNextTime();
        SetN2kBatConf(N2kMsg, 1, N2kDCbt_AGM, N2kDCES_Yes, N2kDCbnv_12v, N2kDCbc_LiIon, AhToCoulomb(1800), 53, 1.05,
                      99);
        NMEA2000.SendMsg(N2kMsg);
    }
}

// *****************************************************************************
void SendN2kCabinEnvironment()
{
    if (!CabinEnvScheduler.IsTime())
        return;
    CabinEnvScheduler.UpdateNextTime();

    if (!dht22Present)
        return;

    const DHT22::Reading &env = dht22.data();
    if (!env.valid)
    {
        return;
    }

    Serial.println("Temperature: " + String(env.temperature) + " °C");
    Serial.println("Humidity: " + String(env.humidity) + " %");

    tN2kMsg N2kMsg;

    // PGN 130316 - Temperature, Extended Range (inside)
    SetN2kTemperatureExt(N2kMsg, 0xff, 0, N2kts_MainCabinTemperature, CToKelvin(env.temperature));
    NMEA2000.SendMsg(N2kMsg);

    // PGN 130313 - Humidity (inside)
    SetN2kHumidity(N2kMsg, 0xff, 0, N2khs_InsideHumidity, env.humidity);
    NMEA2000.SendMsg(N2kMsg);
}

// *****************************************************************************
void loop()
{
    bmv712.update();
    dht22.read();
    SendN2kBattery();
    SendN2kCabinEnvironment();
    NMEA2000.ParseMessages();
}