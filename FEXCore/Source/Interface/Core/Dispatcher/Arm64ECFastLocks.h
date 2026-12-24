// SPDX-License-Identifier: MIT
#pragma once
/* madeira [fex-fast-locks] rev=fex-fast-locks-1
 *
 * An x64 program that takes or gives back a critical section nobody else holds normally leaves the JIT for Wine's
 * RtlEnterCriticalSection / RtlLeaveCriticalSection and comes back. These stubs do that uncontended case in the
 * dispatcher, without leaving. Everything else (held, recursive, waited for, odd pointer, fault) goes to Wine's own
 * function with nothing changed yet.
 *
 * Ported from FastLeaf_EnterCS / FastLeaf_LeaveCS in MetalSharp's FEX, MetalSharp-Wine commit e95950b27a, by
 * AxxzyWasTaken (MIT, Arm64ECFastLeaves.h). Changed for Madeira: the TEB comes from the TSD slot (iOS clobbers x18),
 * the way back is the dispatcher's own L1 probe (no call-ret stack on iOS), the return goes through the caller's
 * suspend check instead of a second one here, and unaligned sections go to Wine.
 * OFF unless env.MADEIRA_FEX_FAST_LOCKS = 1. */

#include <CodeEmitter/Emitter.h>
#include <FEXCore/Core/SignalDelegator.h>

#include <cstddef>
#include <cstdint>

namespace FEXCore::CPU {

struct Arm64ECFastLockOffsets {
  uint32_t TebTsdOffset {};     // TEB pointer, from TPIDRRO_EL0 & ~7
  size_t StateRIP {};           // CpuStateFrame::State.rip
  size_t ExitFunctionEC {};     // CpuStateFrame::Pointers.ExitFunctionEC
};

/* Register use, on entry from a block exit (ExitFunction in BranchOps.cpp):
 *   x0 = guest RCX (the section), x9 = Wine's native function, x23 = guest RSP ([x23] = guest return address),
 *   x28 = STATE, sp = emulator stack.
 * x8 = guest RAX (0 = STATUS_SUCCESS on success). x10-x13 are the emitter's scratch registers. NZCV is dead at a call. */
inline Arm64ECFastLockAddresses
EmitArm64ECFastLocks(ARMEmitter::Emitter& Emit, const Arm64ECFastLockOffsets& Offsets, ARMEmitter::BackwardLabel* ReturnToGuest) {
  using namespace ARMEmitter;

  // RTL_CRITICAL_SECTION. LockCount is -1 when free and 0 when held with nobody waiting (Wine's encoding).
  constexpr uint32_t LockCount = 0x08;
  constexpr uint32_t RecursionCount = 0x0c;
  constexpr uint32_t OwningThread = 0x10;
  constexpr uint32_t TEB_UNIQUE_THREAD = 0x48; // ClientId.UniqueThread

  constexpr auto State = XReg::x28;
  constexpr auto GuestRSP = XReg::x23;
  constexpr auto Section = XReg::x0;

  Arm64ECFastLockAddresses Addrs {};
  BackwardLabel Fallback;
  ForwardLabel LostRace;

  // Wine's own function, exactly as a block exit without the fast path calls it.
  (void)Emit.Bind(&Fallback);
  Addrs.Fallback = Emit.GetCursorAddress<uint64_t>();
  Emit.add(Size::i64Bit, Reg::rsp, GuestRSP.R(), 0);
  Emit.ldr(XReg::x11, State, Offsets.ExitFunctionEC);
  Emit.br(XReg::x11);

  // Every field used sits in one 4 KB page, so only the first access and the first store can fault, both before
  // anything was changed. LockCount has to be aligned for the atomic.
  const auto CheckPointer = [&]() {
    Emit.tst(Size::i64Bit, Section.R(), 7);
    (void)Emit.b(Condition::CC_NE, &Fallback);
    Emit.and_(Size::i64Bit, Reg::r10, Section.R(), 0xfff);
    Emit.cmp(Size::i64Bit, Reg::r10, 0x1000 - (OwningThread + 8));
    (void)Emit.b(Condition::CC_HI, &Fallback);
  };

  const auto Return = [&]() {
    Emit.movz(Size::i64Bit, Reg::r8, 0); // STATUS_SUCCESS
    Emit.ldr<IndexType::POST>(XReg::x9, GuestRSP, 8);
    Emit.str(XReg::x9, State, Offsets.StateRIP);
    (void)Emit.b(ReturnToGuest);
  };

  Addrs.EnterCS = Emit.GetCursorAddress<uint64_t>();
  CheckPointer();
  Emit.add(Size::i64Bit, Reg::r10, Section.R(), LockCount);
  Emit.movn(Size::i32Bit, Reg::r11, 0); // expected: free
  Addrs.EnterCSFaultPC = Emit.GetCursorAddress<uint64_t>();
  Emit.casal(WReg::w11, WReg::zr, Reg::r10);
  Emit.cmn(Size::i32Bit, Reg::r11, 1);
  (void)Emit.b(Condition::CC_NE, &Fallback);
  Emit.mrs(XReg::x12, SystemRegister::TPIDRRO_EL0);
  Emit.and_(Size::i64Bit, Reg::r12, Reg::r12, ~7ULL);
  Emit.ldr(XReg::x12, XReg::x12, Offsets.TebTsdOffset);
  Emit.ldr(WReg::w12, XReg::x12, TEB_UNIQUE_THREAD); // ULongToHandle(GetCurrentThreadId())
  Emit.str(XReg::x12, Section, OwningThread);
  Emit.movz(Size::i32Bit, Reg::r11, 1);
  Emit.str(WReg::w11, Section, RecursionCount);
  Return();

  Addrs.LeaveCS = Emit.GetCursorAddress<uint64_t>();
  CheckPointer();
  Addrs.LeaveCSFaultPC = Emit.GetCursorAddress<uint64_t>();
  Emit.ldr(WReg::w11, Section, RecursionCount);
  Emit.cmp(Size::i32Bit, Reg::r11, 1);
  (void)Emit.b(Condition::CC_NE, &Fallback);
  Emit.ldr(WReg::w12, Section, LockCount);
  (void)Emit.cbnz(Size::i32Bit, Reg::r12, &Fallback);
  Emit.ldr(XReg::x13, Section, OwningThread);
  Addrs.LeaveCSStoreFaultPC = Emit.GetCursorAddress<uint64_t>();
  Emit.str(WReg::zr, Section, RecursionCount);
  Emit.str(XReg::zr, Section, OwningThread);
  Emit.add(Size::i64Bit, Reg::r10, Section.R(), LockCount);
  Emit.movn(Size::i32Bit, Reg::r11, 0);
  Emit.casal(WReg::w12, WReg::w11, Reg::r10); // w12 is 0: held, nobody waiting
  (void)Emit.cbnz(Size::i32Bit, Reg::r12, &LostRace);
  Return();

  // Somebody started waiting in between. The section is still ours: put it back as it was, and Wine's function
  // releases it and wakes the waiter.
  (void)Emit.Bind(&LostRace);
  Emit.str(XReg::x13, Section, OwningThread);
  Emit.movz(Size::i32Bit, Reg::r11, 1);
  Emit.str(WReg::w11, Section, RecursionCount);
  (void)Emit.b(&Fallback);

  return Addrs;
}

} // namespace FEXCore::CPU
