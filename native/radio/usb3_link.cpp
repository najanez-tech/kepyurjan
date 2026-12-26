// kepyur (test build 7): the adapter's switch to USB 3. See usb3_link.h.
#include "usb3_link.h"

#include <libusb.h>

#include <chrono>
#include <cstdint>
#include <exception>
#include <memory>
#include <thread>

#include "log.h"
#include "receiver.h"
#include "rtlreg.h"

namespace kp {
namespace {

// The registers, by rtw88's names (reg.h)
constexpr uint16_t kSwMdio3 = 0x10c3, kPadCtrl2 = 0x00c4, kSysPwCtrl = 0x0004, kSysCfg1 = 0x00f0, kSysCfg2_3 = 0x00ff;
constexpr uint16_t kPhyAdr = 0xff0c, kPhyDatL = 0xff0d, kPhyDatH = 0xff0e;
constexpr uint8_t kPhyWr = 1 << 7, kPhyRd = 1 << 6;
constexpr uint32_t kModeMask = 3u << 18, kModeU3 = 2u << 18, kTransition = 1u << 20, kRsmEn = 1u << 16, kOffBus = 1u << 17;
constexpr int kCutD = 3;
constexpr uint8_t kPhyReg = 1;
constexpr uint16_t kPhyValue = 0xa841;

void ms(int n) { std::this_thread::sleep_for(std::chrono::milliseconds(n)); }

uint16_t phy_read(wsdr::Reg &r, uint8_t reg) {
  r.w8(kPhyAdr, reg | kPhyRd);
  ms(1);
  const uint8_t lo = r.r8(kPhyDatL);
  return static_cast<uint16_t>(lo | r.r8(kPhyDatH) << 8);
}

// (Not a reason to stop, should it fail: without it the adapter is as it was before this build)
void phy_setup(wsdr::Reg &r, const char *at) {
  try {
    const int cut = static_cast<int>(r.r32(kSysCfg1) >> 12 & 15);
    const uint16_t was = phy_read(r, kPhyReg);
    if (cut != kCutD) {
      KP_LOGI("usb3 link: %s, chip cut %c, phy %04x left as it is", at, 'A' + cut, was);
      return;
    }
    r.w8(kPhyDatL, kPhyValue & 0xff);
    r.w8(kPhyDatH, kPhyValue >> 8);
    r.w8(kPhyAdr, kPhyReg | kPhyWr);
    ms(1);
    KP_LOGI("usb3 link: %s, chip cut D, phy %04x -> %04x (wanted %04x)", at, was, phy_read(r, kPhyReg), kPhyValue);
  } catch (const std::exception &e) {
    KP_LOGW("usb3 link: %s, the phy was not set: %s", at, e.what());
  }
}

std::string switch_over(libusb_device_handle *h, int attempt) {
  libusb_set_auto_detach_kernel_driver(h, 1);
  if (const int rc = libusb_claim_interface(h, 0); rc != 0) return std::string("failed: claim: ") + libusb_error_name(rc);
  struct Release {
    libusb_device_handle *h;
    ~Release() { libusb_release_interface(h, 0); }
  } release{h};
  const bool super = libusb_get_device_speed(libusb_get_device(h)) >= LIBUSB_SPEED_SUPER;
  uint32_t pad = 0;
  try {
    wsdr::Reg r(h, super);
    if (super || r.r8(kSysCfg2_3) == 0x20) {
      phy_setup(r, "at USB 3");
      return "not_needed";
    }
    pad = r.r32(kPadCtrl2);
    if (!(pad & (kModeMask | kTransition))) return "unsupported";
    if ((pad & kModeMask) == kModeU3) return "already_tried";
    phy_setup(r, "at USB 2");
    // How long the chip is off the bus: 4 as rtw88 has it, 15 as rtw89 has it for the chips after this one
    const uint8_t off = attempt % 2 ? 15 : 4;
    r.w8(kSwMdio3, static_cast<uint8_t>(r.r8(kSwMdio3) & ~1u));
    pad = (pad & ~kModeMask) | kModeU3 | kRsmEn;
    r.w32(kPadCtrl2, pad);
    r.w8(kPadCtrl2 + 1, off);
    r.w16(kSysPwCtrl, static_cast<uint16_t>(r.r16(kSysPwCtrl) | 1u << 9));
    ms(1);
    pad = r.r32(kPadCtrl2);
    KP_LOGI("usb3 link: switching, attempt %d, off the bus for %d, pad %08x", attempt + 1, off, pad);
  } catch (const std::exception &e) {
    return std::string("failed: ") + e.what();
  }
  try {
    wsdr::Reg r(h, false);
    r.w32(kPadCtrl2, pad | kOffBus);  // it leaves the bus: this write may not complete
  } catch (...) {
  }
  return "requested";
}

}  // namespace

std::string usb3_link(int fd, int attempt) {
#ifdef __ANDROID__
  libusb_set_option(nullptr, LIBUSB_OPTION_NO_DEVICE_DISCOVERY);  // (process-wide: as wifi-sdr's Session::open)
#endif
  libusb_context *ctx = nullptr;
  if (libusb_init(&ctx) != 0) return "failed: libusb_init";
  const std::unique_ptr<libusb_context, void (*)(libusb_context *)> ctx_guard(ctx, libusb_exit);
  libusb_device_handle *h = nullptr;
  if (const int rc = libusb_wrap_sys_device(ctx, static_cast<intptr_t>(fd), &h); rc != 0)
    return std::string("failed: wrap: ") + libusb_error_name(rc);
  const std::unique_ptr<libusb_device_handle, void (*)(libusb_device_handle *)> h_guard(h, libusb_close);
  libusb_device_descriptor dd{};
  if (libusb_get_device_descriptor(libusb_get_device(h), &dd) != 0 || wsdr::realtek_pid(dd.idVendor, dd.idProduct) != wsdr::kPid8812bu)
    return "unsupported";
  return switch_over(h, attempt);
}

}  // namespace kp
