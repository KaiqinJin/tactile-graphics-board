#pragma once
#include <stdint.h>
#include <string.h>
namespace tactile {
class Parser {
public:
  bool lineReady = false, frameReady = false;
  enum class Rejection : uint8_t { None, Timeout, Length, Crc, Text, Header };
  Rejection rejection = Rejection::None;
  char line[96] = {};
  uint8_t frame[75] = {};
  static uint8_t crc(const uint8_t *p, int n) {
    uint8_t c = 0;
    for (int i = 0; i < n; i++) {
      c ^= p[i];
      for (int b = 0; b < 8; b++)
        c = c & 128 ? uint8_t((c << 1) ^ 7) : uint8_t(c << 1);
    }
    return c;
  }
  bool ready() const {
    return lineReady || frameReady || rejection != Rejection::None;
  }
  void expire(uint32_t now) {
    if (state && uint32_t(now - last) > 500) {
      // Quarantine already reported its binary error. A full idle gap permits
      // a fresh packet or command; it must not generate endless timeout errors.
      if (state != 7)
        rejection = Rejection::Timeout;
      state = 0;
      index = 0;
    }
  }
  void feed(uint8_t b, uint32_t now) {
    if (ready()) {
      return;
    }
    expire(now);
    // If this byte itself reveals a previous partial-message timeout, preserve
    // it as the first byte of the new message. The caller reports/clears the
    // timeout before delivering the remaining bytes.
    last = now;
    switch (state) {
    case 0:
      if (b == 0xA5)
        state = 1;
      else if ((b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || b == '?') {
        line[0] = char(b);
        index = 1;
        state = 5;
      }
      break;
    case 1:
      if (b == 0x5A)
        state = 2;
      else
        quarantine(Rejection::Header);
      break;
    case 2:
      if (b == 75)
        state = 3;
      else
        quarantine(Rejection::Length);
      index = 0;
      break;
    case 3:
      frame[index++] = b;
      if (index == 75)
        state = 4;
      break;
    case 4:
      frameReady = b == crc(frame, 75);
      if (!frameReady)
        quarantine(Rejection::Crc);
      else
        state = 0;
      index = 0;
      break;
    case 5:
      if (b == '\n' || b == '\r') {
        line[index] = 0;
        lineReady = true;
        state = 0;
        index = 0;
      } else if (b >= 32 && b < 127) {
        if (index < 95)
          line[index++] = char(b);
        else {
          state = 6;
          index = 0;
        }
      } else
        state = 6; // Never turn A\0RM or corrupt high-bit bytes into ARM.
      break;
    case 6:
      if (b == '\r' || b == '\n') {
        state = 0;
        rejection = Rejection::Text;
      }
      break;
    case 7:
      // After a corrupt binary boundary the payload may contain ASCII such as
      // W\n, R\n or ARM\n. Consume it without interpreting any commands until
      // the sender has left the line quiet for more than 500 ms.
      break;
    }
  }

private:
  void quarantine(Rejection reason) {
    rejection = reason;
    state = 7;
    index = 0;
  }
  uint8_t state = 0, index = 0;
  uint32_t last = 0;
};
} // namespace tactile
