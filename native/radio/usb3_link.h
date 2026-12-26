// kepyur (test build 7): the adapter's switch to USB 3, with its USB 3 transceiver set up first as Linux's driver does.
//
// The RTL8812BU comes up at USB 2 when it is plugged in, and once told to leaves the bus and comes back at USB 3. On a Quest
// often it does not: it has power, but its USB 3 link does not come up, and only a replug ends that. wifi-sdr's switch
// (usbmode.cpp) has rtw88's register writes for it, but not what rtw88 does ahead of them (rtw_usb_phy_cfg, since a TP-Link
// Archer T3U that kept dropping off USB 3): register 1 of the chip's USB 3 PHY set to 0xA841, on chips of cut D. It is done
// again at every start on USB 3, as there.
#pragma once
#include <string>

namespace kp {

// On an open usbfs fd (Android's UsbDeviceConnection). "requested": the adapter is leaving the bus, wait for the new one.
// "not_needed": at USB 3 already. Or as wsdr::usb3_switch_name has it, and why. What was found and set goes to the log.
// delay: how long the chip stays off the bus, 1 to 255, about 40 ms each (REG_PAD_CTRL2's second byte: 4 in rtw88).
// (MEASURED on the owner's Quest 3: the PHY's value is gone again when the chip is back at USB 3, so it cannot help the link
// to come up; it is set for the link once up, as rtw88 has it.)
std::string usb3_link(int fd, int delay);

}  // namespace kp
