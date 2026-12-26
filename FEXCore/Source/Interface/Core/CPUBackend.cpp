// SPDX-License-Identifier: MIT
#include "FEXCore/Config/Config.h"
#include "Interface/Context/Context.h"
#include "Interface/Core/CPUBackend.h"
#include "Interface/Core/LookupCache.h"
#include "Interface/Core/Dispatcher/Dispatcher.h"

#include <FEXCore/IR/IR.h>
#include <FEXCore/Utils/AllocatorHooks.h>
#include <FEXCore/Utils/PrctlUtils.h>

#include <cstdint>

#if defined(__linux__)
#include <linux/prctl.h>
#include <sys/prctl.h>
#endif

namespace FEXCore {
namespace CPU {
  constexpr static uint64_t NamedVectorConstants[FEXCore::IR::NamedVectorConstant::NAMED_VECTOR_CONST_POOL_MAX][2] = {
    {0x0003'0002'0001'0000ULL, 0x0007'0006'0005'0004ULL}, // NAMED_VECTOR_INCREMENTAL_U16_INDEX
    {0x000B'000A'0009'0008ULL, 0x000F'000E'000D'000CULL}, // NAMED_VECTOR_INCREMENTAL_U16_INDEX_UPPER
    {0x0706'0504'0302'0100ULL, 0x0F0E'0D0C'0B0A'0908ULL}, // NAMED_VECTOR_INCREMENTAL_U8_INDEX
    {0x0000'0000'8000'0000ULL, 0x0000'0000'8000'0000ULL}, // NAMED_VECTOR_PADDSUBPS_INVERT
    {0x0000'0000'8000'0000ULL, 0x0000'0000'8000'0000ULL}, // NAMED_VECTOR_PADDSUBPS_INVERT_UPPER
    {0x8000'0000'0000'0000ULL, 0x0000'0000'0000'0000ULL}, // NAMED_VECTOR_PADDSUBPD_INVERT
    {0x8000'0000'0000'0000ULL, 0x0000'0000'0000'0000ULL}, // NAMED_VECTOR_PADDSUBPD_INVERT_UPPER
    {0x8000'0000'0000'0000ULL, 0x8000'0000'0000'0000ULL}, // NAMED_VECTOR_PSUBADDPS_INVERT
    {0x8000'0000'0000'0000ULL, 0x8000'0000'0000'0000ULL}, // NAMED_VECTOR_PSUBADDPS_INVERT_UPPER
    {0x0000'0000'0000'0000ULL, 0x8000'0000'0000'0000ULL}, // NAMED_VECTOR_PSUBADDPD_INVERT
    {0x0000'0000'0000'0000ULL, 0x8000'0000'0000'0000ULL}, // NAMED_VECTOR_PSUBADDPD_INVERT_UPPER
    {0x0000'0001'0000'0000ULL, 0x0000'0003'0000'0002ULL}, // NAMED_VECTOR_MOVMSKPS_SHIFT
    {0x040B'0E01'0B0E'0104ULL, 0x0C03'0609'0306'090CULL}, // NAMED_VECTOR_AESKEYGENASSIST_SWIZZLE
    {0x0706'0504'FFFF'FFFFULL, 0xFFFF'FFFF'0B0A'0908ULL}, // NAMED_VECTOR_BLENDPS_0110B
    {0x0706'0504'0302'0100ULL, 0xFFFF'FFFF'0B0A'0908ULL}, // NAMED_VECTOR_BLENDPS_0111B
    {0xFFFF'FFFF'0302'0100ULL, 0x0F0E'0D0C'FFFF'FFFFULL}, // NAMED_VECTOR_BLENDPS_1001B
    {0x0706'0504'0302'0100ULL, 0x0F0E'0D0C'FFFF'FFFFULL}, // NAMED_VECTOR_BLENDPS_1011B
    {0xFFFF'FFFF'0302'0100ULL, 0x0F0E'0D0C'0B0A'0908ULL}, // NAMED_VECTOR_BLENDPS_1101B
    {0x0706'0504'FFFF'FFFFULL, 0x0F0E'0D0C'0B0A'0908ULL}, // NAMED_VECTOR_BLENDPS_1110B
    {0x8040'2010'0804'0201ULL, 0x8040'2010'0804'0201ULL}, // NAMED_VECTOR_MOVMASKB
    {0x8040'2010'0804'0201ULL, 0x8040'2010'0804'0201ULL}, // NAMED_VECTOR_MOVMASKB_UPPER
    {0x0706'0504'0302'0100ULL, 0x1716'1514'1312'1110ULL}, // NAMED_VECTOR_256_MID_ELEMENT_SWAP
    {0x0F0E'0D0C'0B0A'0908ULL, 0x1F1E'1D1C'1B1A'1918ULL}, // NAMED_VECTOR_256_MID_ELEMENT_SWAP_UPPER
    {0x8000'0000'0000'0000ULL, 0x0000'0000'0000'3FFFULL}, // NAMED_VECTOR_X87_ONE
    {0xD49A'784B'CD1B'8AFEULL, 0x0000'0000'0000'4000ULL}, // NAMED_VECTOR_X87_LOG2_10
    {0xB8AA'3B29'5C17'F0BCULL, 0x0000'0000'0000'3FFFULL}, // NAMED_VECTOR_X87_LOG2_E
    {0xC90F'DAA2'2168'C235ULL, 0x0000'0000'0000'4000ULL}, // NAMED_VECTOR_X87_PI
    {0x9A20'9A84'FBCF'F799ULL, 0x0000'0000'0000'3FFDULL}, // NAMED_VECTOR_X87_LOG10_2
    {0xB172'17F7'D1CF'79ACULL, 0x0000'0000'0000'3FFEULL}, // NAMED_VECTOR_X87_LOG_2
    {0x4F00'0000'4F00'0000ULL, 0x4F00'0000'4F00'0000ULL}, // NAMED_VECTOR_CVTMAX_F32_I32
    {0x4F00'0000'4F00'0000ULL, 0x4F00'0000'4F00'0000ULL}, // NAMED_VECTOR_CVTMAX_F32_I32_UPPER
    {0x5F00'0000'5F00'0000ULL, 0x5F00'0000'5F00'0000ULL}, // NAMED_VECTOR_CVTMAX_F32_I64
    {0x41E0'0000'0000'0000ULL, 0x41E0'0000'0000'0000ULL}, // NAMED_VECTOR_CVTMAX_F64_I32
    {0x41E0'0000'0000'0000ULL, 0x41E0'0000'0000'0000ULL}, // NAMED_VECTOR_CVTMAX_F64_I32_UPPER
    {0x43E0'0000'0000'0000ULL, 0x43E0'0000'0000'0000ULL}, // NAMED_VECTOR_CVTMAX_F64_I64
    {0x8000'0000'8000'0000ULL, 0x8000'0000'8000'0000ULL}, // NAMED_VECTOR_CVTMAX_I32
    {0x8000'0000'0000'0000ULL, 0x8000'0000'0000'0000ULL}, // NAMED_VECTOR_CVTMAX_I64
    {0x0000'0000'0000'0000ULL, 0x0000'0000'0000'8000ULL}, // NAMED_VECTOR_F80_SIGN_MASK
    {0x5A82'7999'5A82'7999ULL, 0x5A82'7999'5A82'7999ULL}, // NAMED_VECTOR_SHA1RNDS_K0
    {0x6ED9'EBA1'6ED9'EBA1ULL, 0x6ED9'EBA1'6ED9'EBA1ULL}, // NAMED_VECTOR_SHA1RNDS_K1
    {0x8F1B'BCDC'8F1B'BCDCULL, 0x8F1B'BCDC'8F1B'BCDCULL}, // NAMED_VECTOR_SHA1RNDS_K2
    {0xCA62'C1D6'CA62'C1D6ULL, 0xCA62'C1D6'CA62'C1D6ULL}, // NAMED_VECTOR_SHA1RNDS_K3
  };

  constexpr static auto PSHUFLW_LUT {[]() consteval {
    struct LUTType {
      uint64_t Val[2];
    };
    // Expectation for this LUT is to simulate PSHUFLW with ARM's TBL (single register) instruction
    // PSHUFLW behaviour:
    // 16-bit words in [63:48], [47:32], [31:16], [15:0] are selected using the 8-bit Index.
    // For 128-bit PSHUFLW, bits [127:64] are identity copied.
    constexpr uint64_t IdentityCopyUpper = 0x0f'0e'0d'0c'0b'0a'09'08;
    std::array<LUTType, 256> TotalLUT {};
    uint64_t WordSelection[4] = {
      0x01'00,
      0x03'02,
      0x05'04,
      0x07'06,
    };
    for (size_t i = 0; i < 256; ++i) {
      auto& LUT = TotalLUT[i];
      const auto Word0 = (i >> 0) & 0b11;
      const auto Word1 = (i >> 2) & 0b11;
      const auto Word2 = (i >> 4) & 0b11;
      const auto Word3 = (i >> 6) & 0b11;

      LUT.Val[0] = (WordSelection[Word0] << 0) | (WordSelection[Word1] << 16) | (WordSelection[Word2] << 32) | (WordSelection[Word3] << 48);

      LUT.Val[1] = IdentityCopyUpper;
    }
    return TotalLUT;
  }()};

  constexpr static auto PSHUFHW_LUT {[]() consteval {
    struct LUTType {
      uint64_t Val[2];
    };
    // Expectation for this LUT is to simulate PSHUFHW with ARM's TBL (single register) instruction
    // PSHUFHW behaviour:
    // 16-bit words in [127:112], [111:96], [95:80], [79:64] are selected using the 8-bit Index.
    // Incoming words come from bits [127:64] of the source.
    // Bits [63:0] are identity copied.
    constexpr uint64_t IdentityCopyLower = 0x07'06'05'04'03'02'01'00;
    std::array<LUTType, 256> TotalLUT {};
    uint64_t WordSelection[4] = {
      0x09'08,
      0x0b'0a,
      0x0d'0c,
      0x0f'0e,
    };
    for (size_t i = 0; i < 256; ++i) {
      auto& LUT = TotalLUT[i];
      const auto Word0 = (i >> 0) & 0b11;
      const auto Word1 = (i >> 2) & 0b11;
      const auto Word2 = (i >> 4) & 0b11;
      const auto Word3 = (i >> 6) & 0b11;

      LUT.Val[0] = IdentityCopyLower;

      LUT.Val[1] = (WordSelection[Word0] << 0) | (WordSelection[Word1] << 16) | (WordSelection[Word2] << 32) | (WordSelection[Word3] << 48);
    }
    return TotalLUT;
  }()};

  constexpr static auto PSHUFD_LUT {[]() consteval {
    struct LUTType {
      uint64_t Val[2];
    };
    // Expectation for this LUT is to simulate PSHUFD with ARM's TBL (single register) instruction
    // PSHUFD behaviour:
    // 32-bit words in [127:96], [95:64], [63:32], [31:0] are selected using the 8-bit Index.
    std::array<LUTType, 256> TotalLUT {};
    uint64_t WordSelection[4] = {
      0x03'02'01'00,
      0x07'06'05'04,
      0x0b'0a'09'08,
      0x0f'0e'0d'0c,
    };
    for (size_t i = 0; i < 256; ++i) {
      auto& LUT = TotalLUT[i];
      const auto Word0 = (i >> 0) & 0b11;
      const auto Word1 = (i >> 2) & 0b11;
      const auto Word2 = (i >> 4) & 0b11;
      const auto Word3 = (i >> 6) & 0b11;

      LUT.Val[0] = (WordSelection[Word0] << 0) | (WordSelection[Word1] << 32);

      LUT.Val[1] = (WordSelection[Word2] << 0) | (WordSelection[Word3] << 32);
    }
    return TotalLUT;
  }()};

  constexpr static auto SHUFPS_LUT {[]() consteval {
    struct LUTType {
      uint64_t Val[2];
    };
    // 32-bit words in [127:96], [95:64], [63:32], [31:0] are selected using the 8-bit Index.
    // Expectation for this LUT is to simulate SHUFPS with ARM's TBL (two register) instruction.
    // SHUFPS behaviour:
    // Two 32-bits words from each source are selected from each source in the lower and upper halves of the 128-bit destination.
    // Dest[31:0]   = Src1[<Word0>]
    // Dest[63:32]  = Src1[<Word1>]
    // Dest[95:64]  = Src2[<Word2>]
    // Dest[127:96] = Src2[<Word3>]

    std::array<LUTType, 256> TotalLUT {};
    const uint64_t WordSelectionSrc1[4] = {
      0x03'02'01'00,
      0x07'06'05'04,
      0x0b'0a'09'08,
      0x0f'0e'0d'0c,
    };

    // Src2 needs to offset each byte index by 16-bytes to pull from the second source.
    const uint64_t WordSelectionSrc2[4] = {
      0x03'02'01'00 + (0x10101010),
      0x07'06'05'04 + (0x10101010),
      0x0b'0a'09'08 + (0x10101010),
      0x0f'0e'0d'0c + (0x10101010),
    };

    for (size_t i = 0; i < 256; ++i) {
      auto& LUT = TotalLUT[i];
      const auto Word0 = (i >> 0) & 0b11;
      const auto Word1 = (i >> 2) & 0b11;
      const auto Word2 = (i >> 4) & 0b11;
      const auto Word3 = (i >> 6) & 0b11;

      LUT.Val[0] = (WordSelectionSrc1[Word0] << 0) | (WordSelectionSrc1[Word1] << 32);

      LUT.Val[1] = (WordSelectionSrc2[Word2] << 0) | (WordSelectionSrc2[Word3] << 32);
    }
    return TotalLUT;
  }()};

  constexpr static auto DPPS_MASK {[]() consteval {
    struct LUTType {
      uint32_t Val[4];
    };

    std::array<LUTType, 16> TotalLUT {};
    for (size_t i = 0; i < TotalLUT.size(); ++i) {
      auto& LUT = TotalLUT[i];
      constexpr auto GetLUT = [](size_t i, size_t Index) {
        if (i & (1U << Index)) {
          return -1U;
        }
        return 0U;
      };

      LUT.Val[0] = GetLUT(i, 0);
      LUT.Val[1] = GetLUT(i, 1);
      LUT.Val[2] = GetLUT(i, 2);
      LUT.Val[3] = GetLUT(i, 3);
    }
    return TotalLUT;
  }()};

  constexpr static auto DPPD_MASK {[]() consteval {
    struct LUTType {
      uint64_t Val[2];
    };

    std::array<LUTType, 4> TotalLUT {};
    for (size_t i = 0; i < TotalLUT.size(); ++i) {
      auto& LUT = TotalLUT[i];
      constexpr auto GetLUT = [](size_t i, size_t Index) {
        if (i & (1U << Index)) {
          return -1ULL;
        }
        return 0ULL;
      };

      LUT.Val[0] = GetLUT(i, 0);
      LUT.Val[1] = GetLUT(i, 1);
    }
    return TotalLUT;
  }()};

  constexpr static auto PBLENDW_LUT {[]() consteval {
    struct LUTType {
      uint16_t Val[8];
    };
    // 16-bit words in [127:112], [111:96], [95:80], [79:64], [63:48], [47:32], [31:16], [15:0] are selected using 8-bit swizzle.
    // Expectation for this LUT is to simulate PBLENDW with ARM's TBX (one register) instruction.
    // PBLENDW behaviour:
    // 16-bit words from the source is moved in to the destination based on the bit in the swizzle.
    // Dest[15:0]    = Swizzle[0] ? Src[15:0] : Dest[15:0]
    // Dest[31:16]   = Swizzle[1] ? Src[31:16] : Dest[31:16]
    // Dest[47:32]   = Swizzle[2] ? Src[47:32] : Dest[47:32]
    // Dest[63:48]   = Swizzle[3] ? Src[63:48] : Dest[63:48]
    // Dest[79:64]   = Swizzle[4] ? Src[79:64] : Dest[79:64]
    // Dest[95:80]   = Swizzle[5] ? Src[95:80] : Dest[95:80]
    // Dest[111:96]  = Swizzle[6] ? Src[111:96] : Dest[111:96]
    // Dest[127:112] = Swizzle[7] ? Src[127:112] : Dest[127:112]

    std::array<LUTType, 256> TotalLUT {};
    const uint16_t WordSelectionSrc[8] = {
      0x01'00, 0x03'02, 0x05'04, 0x07'06, 0x09'08, 0x0B'0A, 0x0D'0C, 0x0F'0E,
    };

    constexpr uint16_t OriginalDest = 0xFF'FF;

    for (size_t i = 0; i < 256; ++i) {
      auto& LUT = TotalLUT[i];
      for (size_t j = 0; j < 8; ++j) {
        LUT.Val[j] = ((i >> j) & 1) ? WordSelectionSrc[j] : OriginalDest;
      }
    }
    return TotalLUT;
  }()};

  CPUBackend::CPUBackend(SharedCodeBufferManager& SharedCodeBuffers, FEXCore::Core::InternalThreadState* ThreadState)
    : ThreadState(ThreadState)
    , SharedCodeBuffers(SharedCodeBuffers) {

    auto& Ptrs = ThreadState->CurrentFrame->Pointers;

    // Initialize named vector constants.
    for (size_t i = 0; i < FEXCore::IR::NamedVectorConstant::NAMED_VECTOR_CONST_POOL_MAX; ++i) {
      Ptrs.NamedVectorConstantPointers[i] = reinterpret_cast<uint64_t>(NamedVectorConstants[i]);
    }

    // Copy named vector constants.
    memcpy(Ptrs.NamedVectorConstants, NamedVectorConstants, sizeof(NamedVectorConstants));

    // Initialize Indexed named vector constants.
    Ptrs.IndexedNamedVectorConstantPointers[FEXCore::IR::IndexNamedVectorConstant::INDEXED_NAMED_VECTOR_PSHUFLW] =
      reinterpret_cast<uint64_t>(PSHUFLW_LUT.data());
    Ptrs.IndexedNamedVectorConstantPointers[FEXCore::IR::IndexNamedVectorConstant::INDEXED_NAMED_VECTOR_PSHUFHW] =
      reinterpret_cast<uint64_t>(PSHUFHW_LUT.data());
    Ptrs.IndexedNamedVectorConstantPointers[FEXCore::IR::IndexNamedVectorConstant::INDEXED_NAMED_VECTOR_PSHUFD] =
      reinterpret_cast<uint64_t>(PSHUFD_LUT.data());
    Ptrs.IndexedNamedVectorConstantPointers[FEXCore::IR::IndexNamedVectorConstant::INDEXED_NAMED_VECTOR_SHUFPS] =
      reinterpret_cast<uint64_t>(SHUFPS_LUT.data());
    Ptrs.IndexedNamedVectorConstantPointers[FEXCore::IR::IndexNamedVectorConstant::INDEXED_NAMED_VECTOR_DPPS_MASK] =
      reinterpret_cast<uint64_t>(DPPS_MASK.data());
    Ptrs.IndexedNamedVectorConstantPointers[FEXCore::IR::IndexNamedVectorConstant::INDEXED_NAMED_VECTOR_DPPD_MASK] =
      reinterpret_cast<uint64_t>(DPPD_MASK.data());
    Ptrs.IndexedNamedVectorConstantPointers[FEXCore::IR::IndexNamedVectorConstant::INDEXED_NAMED_VECTOR_PBLENDW] =
      reinterpret_cast<uint64_t>(PBLENDW_LUT.data());

#ifndef FEX_DISABLE_TELEMETRY
    // Fill in telemetry values
    for (size_t i = 0; i < FEXCore::Telemetry::TYPE_LAST; ++i) {
      auto& Telem = FEXCore::Telemetry::GetTelemetryValue(static_cast<FEXCore::Telemetry::TelemetryType>(i));
      Ptrs.TelemetryValueAddresses[i] = reinterpret_cast<uint64_t>(&Telem);
    }
#endif
  }

  CPUBackend::~CPUBackend() = default;

#ifdef FEX_IOS_HOST
  /* iOS-Madeira ml460 (#75): every C++ toucher of CurrentCodeBuffer /
   * SignalHandlerCodeBuffers holds this while the sweeper may run (see the
   * header comment). Plain test-and-set spin — all critical sections are a
   * few pointer ops. NOT recursive: RegisterForSignalHandler is only called
   * from already-guarded scopes and must not re-acquire. */
  namespace {
    /* ml1035: OWNER-AWARE. This was a plain non-recursive test-and-set, on the
     * stated assumption that "all critical sections are a few pointer ops".
     * GetEmptyCodeBuffer breaks that assumption: it holds the lock across
     * StartLargerCodeBuffer() -- a pool allocation plus mprotect -- and across
     * shared_ptr releases that free old buffers. On iOS those touch pool pages
     * that FAULT as a matter of routine (W^X via Mach exceptions), and the
     * exception path calls IsAddressInCodeBuffer(), which takes this same lock.
     *
     * iPhone 18 Pro, RDR2 loading screen: tid 00c8 sat at 100% CPU on ONE pc,
     * CPUBackend::IsAddressInCodeBuffer+0x10 (the exchange loop below), same sp
     * in every sample, while owning the JIT write lock at depth 7002. Every
     * other thread queued behind it ([fexlock] STUCK x17), footprint went flat,
     * and iOS eventually killed the app. A thread waiting for itself.
     *
     * The low word of the lock now carries the owner's TEB (x18, which is the
     * TEB in ARM64EC PE code; 0 is never a valid owner because bit 0 is set on
     * every held value). Re-entry by the owner neither spins nor releases: the
     * interrupted critical section still owns the lock and will drop it. The
     * re-entrant reader may see CurrentCodeBuffer mid-swap, which is the same
     * best-effort answer an exception path got before ml460 added the lock --
     * strictly better than never returning. */
    struct IosMigrateLockGuard {
      std::atomic<uint64_t>& Lock;
      bool Reentered {false};
      static uint64_t Me() {
        uint64_t Teb = 0;
#if defined(ARCHITECTURE_arm64ec)
        __asm volatile("mov %0, x18" : "=r"(Teb));
#else
        /* The aarch64 WOW64 module on iOS: x18 is not the TEB here and reads as 0 on these
         * threads, which would make every owner look the same (1) and turn the re-entry check
         * off - a fault inside the critical section would then wait for itself. TPIDRRO_EL0 is
         * the host thread pointer: non-zero, unique per thread, preserved across switches. */
        __asm volatile("mrs %0, tpidrro_el0" : "=r"(Teb));
#endif
        return Teb | 1;   /* never 0, even for a thread with no TEB */
      }
      explicit IosMigrateLockGuard(std::atomic<uint64_t>& Lock)
        : Lock(Lock) {
        const uint64_t Self = Me();
        if (Self != 1 && Lock.load(std::memory_order_acquire) == Self) {
          Reentered = true;
          return;
        }
        uint64_t Expected = 0;
        while (!Lock.compare_exchange_weak(Expected, Self, std::memory_order_acquire, std::memory_order_relaxed)) {
          Expected = 0;
          __asm volatile("yield");
        }
      }
      ~IosMigrateLockGuard() {
        if (!Reentered) {
          Lock.store(0, std::memory_order_release);
        }
      }
    };
  } // namespace
#endif

#ifdef FEX_IOS_HOST
  /* madeira [codebuf-once] rev=codebuf-once-1, env MADEIRA_FEX_CODEBUF_ONCE = 1 (opt-in).
   *
   * Threads that find the shared code buffer full queue on its lookup lock in ClearCache(). The first one starts a new
   * buffer; every later one then started another, although the first one's was new and empty (upstream does the same).
   * Black Ops III (0.3.13, iPhone18,2), loading a map with a small JIT pool: thread 1B4 took the last 16 MB
   * ("[gen] alloc#23"), thread 134 asked again at once and got nothing down to 1 MB, "EXEC ALLOC FAILED even at 0x100000 -
   * JIT pool exhausted". With the switch, a thread whose full buffer is no longer the latest moves to the latest one.
   * The caller holds the full buffer's lookup lock, so only one thread can replace it. */
  static bool IosCodeBufferOnce() {
    static const bool On = [] {
      const char* E = getenv("MADEIRA_FEX_CODEBUF_ONCE");
      return E && E[0] == '1' && E[1] == '\0';
    }();
    return On;
  }
#endif

  auto CPUBackend::AcquireNewSharedCodeBuffer([[maybe_unused]] const CodeBuffer* Full) -> CodeBuffer* {
#ifdef FEX_IOS_HOST
    IosMigrateLockGuard g {IosMigrateLock};
    if (IosCodeBufferOnce()) {
      // Compared with the buffer that was full, not with CurrentCodeBuffer: the sweep may have moved this thread already.
      if (auto Latest = SharedCodeBuffers.GetLatest(); Latest.get() != Full) {
        static std::atomic<int> LogCount {0};
        if (LogCount.fetch_add(1, std::memory_order_relaxed) < 32) {
          LogMan::Msg::EFmt("[codebuf-once] rev=codebuf-once-1 another thread already replaced the full buffer: using its 0x{:x} one",
                            Latest->TotalAllocationSize());
        }
        if (CurrentCodeBuffer != Latest) {
          RegisterForSignalHandler(std::exchange(CurrentCodeBuffer, Latest));
        }
        return CurrentCodeBuffer.get();
      }
    }
#endif
    auto PrevCodeBuffer = CurrentCodeBuffer;

    // Resize the code buffer and reallocate our code size
    CurrentCodeBuffer = SharedCodeBuffers.StartLargerCodeBuffer();

    RegisterForSignalHandler(std::move(PrevCodeBuffer));
    return CurrentCodeBuffer.get();
  }

  void CPUBackend::RegisterForSignalHandler(fextl::shared_ptr<CodeBuffer> CodeBuffer) {
    if (ThreadState->CurrentFrame->SignalHandlerRefCounter != 0) {
      // We have signal handlers that have generated code
      // This means that we can not safely clear the code at this point in time
      // Keep a reference to the old code buffer to delay deallocation
#ifdef FEX_IOS_HOST
      /* iOS-Madeira ml459 (#75): old code buffers are the pool's TAIL, and the
       * ml458 run ended with 12 carves (5 of them 32MB) but only ONE freed —
       * 214MB of a 896MB pool pinned while the head needed 1MB more. A buffer
       * lives until every strong ref drops; this vector is the one ref that can
       * grow without bound, because it is only ever cleared by a LATER swap on
       * a thread whose counter happens to be 0 by then. A thread that leaks a
       * non-zero SignalHandlerRefCounter therefore pins EVERY generation it
       * ever saw, forever. Name the pinner: tid, the counter that caused it,
       * and how deep this thread's pin list now is. */
      {
        static std::atomic<int> PinLogCount {0};
        uint64_t Teb = 0;
#if defined(ARCHITECTURE_arm64ec)
        __asm volatile("mov %0, x18" : "=r"(Teb));
#endif
        // (WOW64 module: x18 is not a TEB, so the tid is reported as 0.)
        if (PinLogCount.fetch_add(1, std::memory_order_relaxed) < 40) {
          LogMan::Msg::EFmt("[pool-tail] PIN old CodeBuffer size=0x{:x} refcnt={} pinned_now={} tid={:#x} rev=ml459",
                            CodeBuffer ? CodeBuffer->TotalAllocationSize() : 0, ThreadState->CurrentFrame->SignalHandlerRefCounter,
                            SignalHandlerCodeBuffers.size() + 1, Teb ? *reinterpret_cast<uint32_t*>(Teb + 0x48) : 0);
        }
      }
#endif
      SignalHandlerCodeBuffers.push_back(std::move(CodeBuffer));
    } else {
      SignalHandlerCodeBuffers.clear();
    }
  }

  fextl::shared_ptr<CodeBuffer> CPUBackend::CheckCodeBufferUpdate() {
    auto NewCodeBuffer = SharedCodeBuffers.GetLatest();
#ifdef FEX_IOS_HOST
    IosMigrateLockGuard g {IosMigrateLock};
#endif
    if (CurrentCodeBuffer != NewCodeBuffer) {
      RegisterForSignalHandler(CurrentCodeBuffer);
      return std::exchange(CurrentCodeBuffer, NewCodeBuffer);
    }
    return nullptr;
  }

#ifdef FEX_IOS_HOST
  // madeira [fex-compile-guard]: see CPUBackend.h. Read on the first compile of the process.
  static bool IosCompileGuardOn() {
    static const bool On = [] {
      const char* E = getenv("MADEIRA_FEX_COMPILE_GUARD");
      return E && E[0] == '1';
    }();
    return On;
  }

  CPUBackend::IosCompileScope::IosCompileScope(CPUBackend& Backend)
    : Held {IosCompileGuardOn() ? &Backend : nullptr} {
    if (Held) {
      IosMigrateLockGuard g {Held->IosMigrateLock};
      Held->IosCompileDepth.fetch_add(1, std::memory_order_relaxed);
    }
  }

  CPUBackend::IosCompileScope::~IosCompileScope() {
    if (Held) {
      Held->IosCompileDepth.fetch_sub(1, std::memory_order_release);
    }
  }

  /* iOS-Madeira ml460 (#75): remote-migrate a PARKED thread off a stale
   * generation. Runs on the SWEEPER's thread; the caller has verified under
   * the Dekker gate that the owner is outside emitted code (InSimulation==0)
   * and cannot re-enter until the gate clears — so the owner cannot be inside
   * any of its own guarded sections, and the only contender for
   * IosMigrateLock is another C++ path on a third thread (exception-state
   * queries), which the spin lock serializes. Mirrors the self-migration in
   * JIT.cpp (CheckCodeBufferUpdate + ChangeGuestToHostMapping +
   * callret-entry wipe); KeepAlive must outlive the map write lock because
   * the lock lives INSIDE the CodeBuffer being dropped (the ClearCache
   * lesson: "Holding on to the reference here is required"). */
  int CPUBackend::IosRemoteMigrateStale(const fextl::shared_ptr<CodeBuffer>& LatestBuf) {
    for (int Attempt = 0; Attempt < 4; Attempt++) {
      fextl::shared_ptr<CodeBuffer> KeepAlive;
      {
        IosMigrateLockGuard g {IosMigrateLock};
        if (IosCompileDepth.load(std::memory_order_acquire)) {
          return -2; // [fex-compile-guard]: the owner is compiling; a later sweep retries
        }
        KeepAlive = CurrentCodeBuffer;
      }
      if (!KeepAlive || KeepAlive == LatestBuf) {
        return 0;
      }
      auto lk = KeepAlive->LookupCache->AcquireWriteLock();
      IosMigrateLockGuard g {IosMigrateLock};
      if (IosCompileDepth.load(std::memory_order_acquire)) {
        return -2; // [fex-compile-guard]: the owner is compiling; a later sweep retries
      }
      if (CurrentCodeBuffer != KeepAlive) {
        continue; // owner-side state moved between the peek and the locks; retry
      }
      if (ThreadState->CurrentFrame->SignalHandlerRefCounter != 0) {
        return -1; // interrupted JIT frames below this thread still reference old code
      }
      auto Prev = std::exchange(CurrentCodeBuffer, LatestBuf);
      ThreadState->LookupCache->ChangeGuestToHostMapping(*Prev, *LatestBuf->LookupCache, lk);
      // Stale callret predictions pair (guest RIP, host addr into Prev); wipe
      // the entries the same way the self-migration path does. SP itself
      // stays — zeroed entries just mispredict into the slow path.
      FEXCore::Core::ResetCallRetStack(ThreadState, "cpubackend");
      SignalHandlerCodeBuffers.clear();
      return 1;
      // Prev + KeepAlive drop after lk releases; the final ref frees the
      // buffer to the pool tail on this (the sweeper's) thread.
    }
    return -2;
  }

  /* madeira [dead-thread-codebuf] rev=dead-thread-codebuf-1: the owner's host thread is gone, so nothing reads its
   * L1/L2 caches, call-ret stack or frame again. Those are deliberately not touched: they may lie in memory that was
   * reclaimed with the thread. Only the two things other threads can still reach are moved on: the code buffer
   * reference, and LookupCache::Shared, which code invalidation follows (it holds CodeInvalidationMutex exclusively,
   * the sweeper holds it shared, so the two never overlap). */
  size_t CPUBackend::IosReleaseEndedThread(const fextl::shared_ptr<CodeBuffer>& LatestBuf) {
    fextl::shared_ptr<CodeBuffer> Prev;
    fextl::vector<fextl::shared_ptr<CodeBuffer>> PrevSignal;
    {
      uint64_t Expected = 0;
      if (!IosMigrateLock.compare_exchange_strong(Expected, IosMigrateLockGuard::Me(), std::memory_order_acquire, std::memory_order_relaxed)) {
        return 0; // in use, or the thread ended while it held the lock: waiting could last for ever
      }
      if (CurrentCodeBuffer != LatestBuf) {
        Prev = std::exchange(CurrentCodeBuffer, LatestBuf);
        ThreadState->LookupCache->Shared = LatestBuf->LookupCache.get();
      }
      PrevSignal.swap(SignalHandlerCodeBuffers);
      IosMigrateLock.store(0, std::memory_order_release);
    }
    return Prev ? Prev->TotalAllocationSize() : 0;
    // Prev and PrevSignal drop here, with no lock of ours held; the last reference gives the buffer back to the pool.
  }
#endif

#if defined(FEX_IOS_HOST) && defined(_WIN32)
  /* iOS-Madeira ml460 (#75): the pool-tail sweep. ml459 proved the 208MB tail
   * is 13 live generations where steady state needs ~2 — each pinned by the
   * CurrentCodeBuffer ref of threads parked in wine waits, which never run
   * the compile-path self-migration. This sweep remote-migrates them.
   *
   * Safety model:
   *  - IosCodeBufferSweepGate is the asm-side Dekker flag. The JIT entry
   *    funnels (Module.S enter_jit / BeginSimulation) store InSimulation=1,
   *    dmb ish, then spin while the gate is set. The sweeper stores the gate,
   *    fences, then reads InSimulation per target: the fenced store->load
   *    pairs guarantee at least one side observes the other, so the sweeper
   *    never migrates a thread that is (or is entering) emitted code.
   *  - C++ paths that touch CurrentCodeBuffer on a native-side thread
   *    (exception queries) are serialized by IosMigrateLock instead.
   *  - IosSweepBusy makes ThreadTerm's unregister block until an in-flight
   *    sweep drains, so a snapshotted ThreadState cannot be destroyed under
   *    the sweeper. The unregister wait runs with NO locks held (Module.cpp
   *    calls it outside the ThreadCreationMutex scope).
   *  - The sweeper runs from a synchronous CompileBlock tail (WPM-shared
   *    held). Lock order WPM -> map-write -> IosMigrateLock matches every
   *    other taker; gate-spinners hold nothing; map-write holders are in-JIT
   *    threads that always drain. VirtualDontNeed inside the migrate is
   *    notify-free (bzero semantics), proven by the identical call in the
   *    self-migration path under an even richer lock context. */
  extern "C" {
  __attribute__((used)) uint64_t IosCodeBufferSweepGate = 0;
  }

  namespace {
    struct IosSweepSlot {
      FEXCore::Core::InternalThreadState* Thread;
      volatile uint8_t* InSim;
#if !defined(ARCHITECTURE_arm64ec)
      // WOW64 syscall parking: optional; set to 1 when the sweeper migrates this thread. The WOW64
      // module parks threads inside a syscall whose return address points into the generation
      // being dropped, and must know to resume at the dispatcher instead.
      volatile uint8_t* Migrated;
#endif
    };
    constexpr size_t IosSweepSlotMax = 512;
    IosSweepSlot IosSweepSlots[IosSweepSlotMax];
    size_t IosSweepSlotHighWater = 0;
    std::atomic<uint32_t> IosSweepBusy {0};
    std::atomic<uint64_t> IosSweepLastGen {0};
    // Meyers singleton: arm64ec-mingw does not reliably run global C++ ctors
    // (the Module.cpp lesson), so no namespace-scope std::mutex object.
    std::mutex& IosSweepRegistryLock() {
      static std::mutex M;
      return M;
    }
  } // namespace

#if !defined(ARCHITECTURE_arm64ec)
  extern "C" void IosSweepRegisterThreadEx(FEXCore::Core::InternalThreadState* Thread, volatile uint8_t* InSimPtr,
                                           volatile uint8_t* MigratedPtr) {
    std::scoped_lock lk {IosSweepRegistryLock()};
    for (size_t i = 0; i < IosSweepSlotMax; i++) {
      if (!IosSweepSlots[i].Thread) {
        IosSweepSlots[i] = {Thread, InSimPtr, MigratedPtr};
        if (i + 1 > IosSweepSlotHighWater) {
          IosSweepSlotHighWater = i + 1;
        }
        return;
      }
    }
    LogMan::Msg::EFmt("[gen-sweep] registry FULL — thread unswept rev=ml460");
  }

  extern "C" void IosSweepRegisterThread(FEXCore::Core::InternalThreadState* Thread, volatile uint8_t* InSimPtr) {
    IosSweepRegisterThreadEx(Thread, InSimPtr, nullptr);
  }
#else
  extern "C" void IosSweepRegisterThread(FEXCore::Core::InternalThreadState* Thread, volatile uint8_t* InSimPtr) {
    std::scoped_lock lk {IosSweepRegistryLock()};
    for (size_t i = 0; i < IosSweepSlotMax; i++) {
      if (!IosSweepSlots[i].Thread) {
        IosSweepSlots[i] = {Thread, InSimPtr};
        if (i + 1 > IosSweepSlotHighWater) {
          IosSweepSlotHighWater = i + 1;
        }
        return;
      }
    }
    LogMan::Msg::EFmt("[gen-sweep] registry FULL — thread unswept rev=ml460");
  }
#endif

  extern "C" void IosSweepUnregisterThread(FEXCore::Core::InternalThreadState* Thread) {
    {
      std::scoped_lock lk {IosSweepRegistryLock()};
      for (size_t i = 0; i < IosSweepSlotMax; i++) {
        if (IosSweepSlots[i].Thread == Thread) {
#if !defined(ARCHITECTURE_arm64ec)
          IosSweepSlots[i] = {nullptr, nullptr, nullptr};
#else
          IosSweepSlots[i] = {nullptr, nullptr};
#endif
          break;
        }
      }
    }
    // An in-flight sweep may have snapshotted this ThreadState before the
    // erase; hold destruction until it drains. Caller holds no locks here.
    while (IosSweepBusy.load(std::memory_order_acquire) != 0) {
      __asm volatile("yield");
    }
  }

  /* ml1106: BOUNDED RETRY. The sweep ran ONCE per generation and marked it
   * swept even when it skipped threads that were in simulation or pinned by a
   * signal frame. A thread that then ran only cached code never migrated, so it
   * kept the outgoing generation's buffer alive -- ph-rdr59: the 128 MB
   * generation stayed pinned (prev_use_count=63) for ~90 s while every
   * successor was refused down to 16-32 MB and rotated (2.1 M recompiles,
   * 400-900 ms frames); the moment it was freed (log line 95018) the next
   * generation got 128 MB again and the frame rate recovered. Retry the sweep
   * for the same generation while the last pass skipped anyone: every 16th
   * trigger (a compile), at most 256 times per generation. Threads leave
   * simulation on every syscall, so a retry catches them native-side. */
  /* madeira [dead-thread-codebuf] rev=dead-thread-codebuf-1, env MADEIRA_FEX_DEAD_THREAD_FREE = 1 (opt-in, read by the
   * ARM64EC module, which is the only caller of IosSweepKeepEndedThread).
   *
   * ml-er6 keeps the FEX state of a thread that another thread terminates, because on iOS the victim may still be
   * running. That state holds one reference to the code buffer that was current at that moment, for ever: up to
   * 128 MB of the JIT pool per terminated thread. Slay the Spire 2 terminates two threads early in a run; both
   * 128 MB buffers were lost, FEX fell back to 32, 8 and 4 MB ones, and after 11 minutes no buffer could be had
   * at all ("EXEC ALLOC FAILED even at 0x100000 - JIT pool exhausted"), which froze the game.
   *
   * With the switch the module hands such a thread over here. The sweep asks whether its host thread has really
   * ended (set in pthread_exit_wrapper, not when the server marks it terminated) and only then moves its reference to
   * the current buffer, at every generation. The rest of the state stays allocated, as before. */
  namespace {
    struct IosEndedSlot {
      FEXCore::Core::InternalThreadState* Thread;
      uint32_t Tid;
      bool Ended;
    };
    constexpr size_t IosEndedSlotMax = 64;
    IosEndedSlot IosEndedSlots[IosEndedSlotMax]; // entries are only added; guarded by IosSweepRegistryLock
    size_t IosEndedSlotCount = 0;
    bool (*IosHostThreadEnded)(uint32_t Tid) = nullptr;
  } // namespace

  extern "C" void IosSweepKeepEndedThread(FEXCore::Core::InternalThreadState* Thread, uint32_t Tid, bool (*Ended)(uint32_t)) {
    std::scoped_lock lk {IosSweepRegistryLock()};
    for (size_t i = 0; i < IosEndedSlotCount; i++) {
      if (IosEndedSlots[i].Thread == Thread) {
        return;
      }
    }
    if (IosEndedSlotCount == IosEndedSlotMax) {
      LogMan::Msg::EFmt("[dead-thread-codebuf] table full: the code buffer of TID {:#x} stays pinned", Tid);
      return;
    }
    IosHostThreadEnded = Ended;
    IosEndedSlots[IosEndedSlotCount++] = {Thread, Tid, false};
  }

  // Runs inside the sweep (IosSweepBusy held), before the gate closes. Returns how many threads have not ended yet.
  static int IosSweepEndedThreads(const fextl::shared_ptr<CodeBuffer>& Latest) {
    IosEndedSlot Snap[IosEndedSlotMax];
    size_t Count = 0;
    bool (*EndedFn)(uint32_t) = nullptr;
    {
      std::scoped_lock lk {IosSweepRegistryLock()};
      Count = IosEndedSlotCount;
      EndedFn = IosHostThreadEnded;
      for (size_t i = 0; i < Count; i++) {
        Snap[i] = IosEndedSlots[i];
      }
    }
    int NotYet = 0;
    for (size_t i = 0; i < Count; i++) {
      if (!Snap[i].Ended) {
        if (!EndedFn(Snap[i].Tid)) {
          NotYet++;
          continue;
        }
        std::scoped_lock lk {IosSweepRegistryLock()};
        IosEndedSlots[i].Ended = true;
      }
      const size_t Freed = Snap[i].Thread->CPUBackend->IosReleaseEndedThread(Latest);
      static std::atomic<int> LogCount {0};
      if (Freed && LogCount.fetch_add(1, std::memory_order_relaxed) < 32) {
        LogMan::Msg::EFmt("[dead-thread-codebuf] rev=dead-thread-codebuf-1 TID {:#x} has ended: let go of its 0x{:x} code buffer",
                          Snap[i].Tid, Freed);
      }
    }
    return NotYet;
  }

  static std::atomic<uint32_t> IosSweepRetryLeft {0};
  static std::atomic<uint32_t> IosSweepThrottle {0};
  static std::atomic<int> IosSweepLastSkipped {0};
  extern "C" void IosMaybeSweepCodeBuffers(FEXCore::Core::InternalThreadState* CallerThread) {
    const uint64_t Gen = IosCodeBufferGeneration();
    bool Retry = false;
    if (Gen == IosSweepLastGen.load(std::memory_order_relaxed)) {
      if (IosSweepLastSkipped.load(std::memory_order_relaxed) == 0 || IosSweepRetryLeft.load(std::memory_order_relaxed) == 0) {
        return;
      }
      if ((IosSweepThrottle.fetch_add(1, std::memory_order_relaxed) & 15) != 15) {
        return;
      }
      Retry = true;
    } else {
      IosSweepRetryLeft.store(256, std::memory_order_relaxed);
    }
    if (IosSweepBusy.exchange(1, std::memory_order_acq_rel) != 0) {
      return; // another sweep in flight; it covers this generation or the next trigger will
    }
    if (Retry) {
      IosSweepRetryLeft.fetch_sub(1, std::memory_order_relaxed);
    }
    auto Latest = CallerThread->CPUBackend->GetCodeBufferManager().GetLatest();

    const int EndedNotYet = IosSweepEndedThreads(Latest);   /* [dead-thread-codebuf]: 0 when the switch is off */

    IosSweepSlot Snap[IosSweepSlotMax];
    size_t SnapCount = 0;
    {
      std::scoped_lock lk {IosSweepRegistryLock()};
      for (size_t i = 0; i < IosSweepSlotHighWater; i++) {
        if (IosSweepSlots[i].Thread && IosSweepSlots[i].Thread != CallerThread) {
          Snap[SnapCount++] = IosSweepSlots[i];
        }
      }
    }

    __atomic_store_n(&IosCodeBufferSweepGate, 1, __ATOMIC_SEQ_CST);
    std::atomic_thread_fence(std::memory_order_seq_cst);

    int Migrated = 0, InSimSkip = 0, SigPinSkip = 0, Raced = 0;
    for (size_t i = 0; i < SnapCount; i++) {
      if (*Snap[i].InSim != 0) {
        InSimSkip++;
        continue;
      }
      switch (Snap[i].Thread->CPUBackend->IosRemoteMigrateStale(Latest)) {
#if !defined(ARCHITECTURE_arm64ec)
      case 1:
        Migrated++;
        // Written while the gate is still set: the owner reads it only after its own gate spin,
        // so it observes the flag before it can return from the parked syscall.
        if (Snap[i].Migrated) {
          *Snap[i].Migrated = 1;
        }
        break;
#else
      case 1: Migrated++; break;
#endif
      case -1: SigPinSkip++; break;
      case -2: Raced++; break;
      default: break;
      }
    }

    std::atomic_thread_fence(std::memory_order_seq_cst);
    __atomic_store_n(&IosCodeBufferSweepGate, 0, __ATOMIC_SEQ_CST);
    IosSweepLastGen.store(Gen, std::memory_order_relaxed);
    IosSweepLastSkipped.store(InSimSkip + SigPinSkip + Raced + EndedNotYet, std::memory_order_relaxed);   /* ml1106 */
    IosSweepBusy.store(0, std::memory_order_release);

    static std::atomic<int> SweepLogCount {0};
    if ((Migrated || SigPinSkip || Raced) && SweepLogCount.fetch_add(1, std::memory_order_relaxed) < 128) {
      LogMan::Msg::EFmt("[gen-sweep] gen={} threads={} migrated={} in_sim={} sig_pin={} raced={} retry={} left={} rev=ml1106", Gen, SnapCount, Migrated,
                        InSimSkip, SigPinSkip, Raced, Retry ? 1 : 0, IosSweepRetryLeft.load(std::memory_order_relaxed));
    }
  }
#endif

  bool CPUBackend::IsAddressInCodeBuffer(uintptr_t Address) const {
#ifdef FEX_IOS_HOST
    /* ml460: exception paths call this on threads that are native-side
     * (InSimulation==0) — exactly the threads the sweeper may be migrating.
     * Serialize against the CurrentCodeBuffer exchange. */
    IosMigrateLockGuard g {IosMigrateLock};
#endif
    const auto CheckCodeBuffer = [](const CodeBuffer& Buffer, uintptr_t Address) {
      const auto BufferPtr = reinterpret_cast<uintptr_t>(Buffer.GetBufferBase());
      const uintptr_t LastPageAddr = BufferPtr + Buffer.UsableSize();
      return (Address >= BufferPtr && Address < LastPageAddr);
    };

    if (CheckCodeBuffer(*CurrentCodeBuffer, Address)) {
      return true;
    }
    for (const auto& Buffer : SignalHandlerCodeBuffers) {
      if (CheckCodeBuffer(*Buffer, Address)) {
        return true;
      }
    }
    return false;
  }

} // namespace CPU
} // namespace FEXCore
