#include "hardware.h"
#if defined(NEOPIXEL_LOCAL_INPUTS) || defined(NEOPIXEL_LOCAL_INPUT_TEST) || defined(NEOPIXEL_INPUT_SIZE_TEST)
#include "NeoPixelInputs.h"
#include "OpenKNX.h"
#include "HardwareProfileData.h"
#include "GpioBinaryInputModule.h"
#include "HardwareConfig/Helpers/HardwarePorts.h"

namespace NeoPixelInputs
{
    static uint8_t inputPins[2] = {255, 255};

    bool claims(uint8_t gpio)
    {
        return gpio != 255 && (inputPins[0] == gpio || inputPins[1] == gpio);
    }

    void prepare()
    {
        const bool enabled = knx.configured() && ParamBASE_ModuleEnabled_BI &&
                             HardwareProfile::selectionIsOwn(ParamNEOHW_HardwareSelect);
        for (uint8_t _channelIndex = 0; _channelIndex < 2; ++_channelIndex)
        {
            inputPins[_channelIndex] = 255;
            if (!enabled || !ParamBI_ChannelActive)
                continue;
            // input list of the board (HW_INPUT_<n>_GPIO) or manual GPIO (HardwareManifest.xml <Ports list="Input">, <Conflicts> Input1/Input2)
            const uint8_t gpio = HardwareProfile::signalInputGpio(ParamNEOHW_HardwareSelect, ParamBI_ChannelPort, ParamBI_ChannelManualGpio);
            if (gpio == 255 || HardwareProfile::isReservedGpio(gpio) || isHwRelayGpio(gpio))
            {
                logError("Inputs", "Input %u refused: unavailable or reserved connection", _channelIndex + 1);
                continue;
            }
            inputPins[_channelIndex] = gpio;
        }
        // Two inputs on one GPIO are both disabled, independently of registration order.
        if (inputPins[0] != 255 && inputPins[0] == inputPins[1])
        {
            logError("Inputs", "Both inputs refused: duplicate GPIO %u", inputPins[0]);
            inputPins[0] = inputPins[1] = 255;
        }
        // contact to GND: internal pull-up, active LOW
        for (uint8_t i = 0; i < 2; ++i)
            openknxGpioBinaryInputModule.configureChannel(i, inputPins[i], INPUT_PULLUP, false);
    }
}
#endif
