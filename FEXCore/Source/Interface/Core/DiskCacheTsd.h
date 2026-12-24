// SPDX-License-Identifier: MIT
// madeira [aot-diskcache] rev=aot-diskcache-4: the TEB thread-slot offset inside saved blocks.
//
// On iOS a block reads the TEB with exactly these three instructions (Arm64Emitter.cpp SpillStaticRegs, JIT/MiscOps.cpp):
//     mrs xT, TPIDRRO_EL0 ; and xT, xT, #~7 ; ldr xT, [xT, #IosTebTsdOffset]
// The offset is a pthread key that changes from one app launch to the next, and it is an immediate in the third
// instruction. These helpers find that sequence so a loaded block can be given this launch's offset.
// No FEX types here, so tests/host can compile this file alone.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace FEXCore::DiskCache::TebTsd {

// ldr Xt, [Xn, #imm]: imm is a multiple of 8, up to 4095 * 8.
constexpr bool Encodable(uint32_t Offset) {
  return Offset != 0 && (Offset & 7) == 0 && (Offset >> 3) <= 0xFFF;
}

struct ScanResult {
  uint32_t Slots;   // complete three-instruction reads found
  uint32_t Unknown; // "mrs; and #~7" pairs whose third instruction is not that ldr
};

// Calls Fn(byte offset of the ldr, its encoding) for every complete read.
template<typename F>
ScanResult Scan(const uint8_t* Code, size_t Size, F&& Fn) {
  ScanResult Result {};
  const size_t Words = Size / 4;
  auto Word = [Code](size_t i) {
    uint32_t V;
    memcpy(&V, Code + i * 4, sizeof(V));
    return V;
  };
  for (size_t i = 0; i + 2 < Words; i++) {
    const uint32_t Mrs = Word(i);
    if ((Mrs & ~0x1FU) != 0xD53BD060U) {
      continue;
    }
    const uint32_t T = Mrs & 0x1F;
    if (Word(i + 1) != (0x927DF000U | (T << 5) | T)) {
      continue;
    }
    const uint32_t Ldr = Word(i + 2);
    if ((Ldr & ~(0xFFFU << 10)) != (0xF9400000U | (T << 5) | T)) {
      Result.Unknown++;
      continue;
    }
    Result.Slots++;
    Fn((i + 2) * 4, Ldr);
    i += 2;
  }
  return Result;
}

// Give every read in the block this offset. False: the block has a read this does not understand; do not run it.
inline bool Rebase(uint8_t* Code, size_t Size, uint32_t Offset) {
  if (!Encodable(Offset)) {
    return false;
  }
  const auto Result = Scan(Code, Size, [&](size_t At, uint32_t Ldr) {
    const uint32_t New = (Ldr & ~(0xFFFU << 10)) | ((Offset >> 3) << 10);
    memcpy(Code + At, &New, sizeof(New));
  });
  return Result.Unknown == 0;
}

// True when every read in a freshly compiled block has this offset in the known form, so Rebase can handle it later.
inline bool AllReadsUse(const uint8_t* Code, size_t Size, uint32_t Offset) {
  bool Match = true;
  const auto Result = Scan(Code, Size, [&](size_t, uint32_t Ldr) { Match &= ((Ldr >> 10) & 0xFFF) == (Offset >> 3); });
  return Match && Result.Unknown == 0;
}

} // namespace FEXCore::DiskCache::TebTsd
