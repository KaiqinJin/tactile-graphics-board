#pragma once
#include <stdint.h>
namespace tactile {
inline void spaces(const char *&s) {
  while (*s == ' ')
    ++s;
}
// Bounded accumulation avoids sscanf/strtol narrowing overflow accepting a
// huge coil index or duration as a small, apparently valid command.
inline bool number(const char *&s, uint32_t &out, uint32_t max,
                   unsigned base = 10) {
  spaces(s);
  out = 0;
  bool any = false;
  while (*s) {
    unsigned digit = *s >= '0' && *s <= '9'   ? unsigned(*s - '0')
                     : *s >= 'A' && *s <= 'F' ? unsigned(*s - 'A' + 10)
                     : *s >= 'a' && *s <= 'f' ? unsigned(*s - 'a' + 10)
                                              : 255;
    if (digit >= base)
      break;
    if (digit > max || out > (max - digit) / base)
      return false;
    out = out * base + digit;
    ++s;
    any = true;
  }
  return any && (*s == 0 || *s == ' ');
}
} // namespace tactile
