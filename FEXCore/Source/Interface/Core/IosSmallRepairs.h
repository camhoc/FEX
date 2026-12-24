// SPDX-License-Identifier: MIT
#pragma once

#include <cstdlib>

namespace FEXCore {
// MADEIRA fex-small-repairs: one off switch for a few small repairs, each marked with this name where it is.
// Off: MADEIRA_FEX_SMALL_REPAIRS=0. Read once per process.
inline bool MadeiraSmallRepairs() {
  static const bool Enabled = [] {
    const char* Env = getenv("MADEIRA_FEX_SMALL_REPAIRS");
    return !(Env && Env[0] == '0' && Env[1] == '\0');
  }();
  return Enabled;
}
} // namespace FEXCore
