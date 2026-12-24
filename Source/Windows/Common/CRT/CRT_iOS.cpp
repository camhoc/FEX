// SPDX-License-Identifier: MIT
// Minimal CRT lifecycle hooks for the iOS-host arm64ec build of libarm64ecfex.dll.
// The full CRT.cpp redefines _tls_index, DllMainCRTStartup, and the CRT section
// markers, which conflict with mingw's default startup chain that we use on
// iOS-host builds (llvm-mingw 22.1.4's arm64ec EC-mangling doesn't reconcile
// cleanly with -nostdlib + custom CRT). So we let mingw's default
// DllMainCRTStartup run the C++ constructors / TLS callbacks for us.
//
// BUT the FEX rpmalloc allocator still needs its explicit init. ENABLE_FEX_ALLOCATOR
// is TRUE on this MinGW EC build (CMake: MinGW => TRUE; the _WIN32 branch of
// AllocatorHooks.cpp is a hard #error "without jemalloc"), so every fextl/FEXAlloc
// allocation goes through rpmalloc. On the non-iOS path that init lives in
// CRT.cpp's InitCRTProcess (rpmalloc_initialize) and InitCRTThread
// (rpmalloc_thread_initialize). Making those no-ops here left rpmalloc's
// PER-THREAD heap uninitialized on FEX worker threads: such a thread would
// allocate from a garbage thread-local heap and hand back a corrupt/truncated
// pointer. Observed failure: the shared GuestToHostMap bucket array got a
// garbage base (0xcf069bfd), so LookupCache::FindBlock -> ankerl do_find scanned
// off the end into unmapped guest memory -> undispatchable fault -> terminate.
// Restore the rpmalloc init here (mirroring CRT.cpp) while still delegating
// ctors/TLS to mingw.
#include <rpmalloc/rpmalloc.h>

#include <cstdlib>

#ifdef FEX_IOS_HOST
// iOS-Madeira (upstream-fex-rpm-thread-lock; port of willfaust/FEX 1d6c4de, Will Faust, MIT):
// rpmalloc's per-thread heap set-up and tear-down run under rpmalloc's own iOS lock.
// Opt-in: env.MADEIRA_FEX_RPM_THREAD_LOCK = 1 in the game's own config. Off (the default),
// thread init and finalize run unlocked, as before. Read on the first thread init, which is
// after ProcessInit (where FEX already reads its other switches with getenv).
extern "C" void fex_ios_rpm_lock(void);
extern "C" void fex_ios_rpm_unlock(void);
static bool MadeiraRpmThreadLock() {
  static int Mode = -1; /* plain int: word-sized global, matching the iOS relocation guards */
  if (Mode < 0) {
    const char* Opt = getenv("MADEIRA_FEX_RPM_THREAD_LOCK");
    Mode = (Opt && Opt[0] == '1') ? 1 : 0;
  }
  return Mode == 1;
}
#endif

namespace FEX::Windows {
void InitCRTProcess() {
  // mingw's default startup already ran the C++ ctors. Ensure the rpmalloc
  // global heap is up (idempotent) before any per-thread init below.
  rpmalloc_initialize(nullptr);
}
void InitCRTThread() {
  // The critical piece that was missing on iOS: give this thread its own
  // rpmalloc heap. Without it, FEX worker-thread allocations are corrupt.
#ifdef FEX_IOS_HOST
  const bool Locked = MadeiraRpmThreadLock();
  if (Locked) {
    fex_ios_rpm_lock();
  }
#endif
  rpmalloc_thread_initialize();
#ifdef FEX_IOS_HOST
  if (Locked) {
    fex_ios_rpm_unlock();
  }
#endif
}
void DeinitCRTThread() {
#ifdef FEX_IOS_HOST
  const bool Locked = MadeiraRpmThreadLock();
  if (Locked) {
    fex_ios_rpm_lock();
  }
#endif
  rpmalloc_thread_finalize();
#ifdef FEX_IOS_HOST
  if (Locked) {
    fex_ios_rpm_unlock();
  }
#endif
}
} // namespace FEX::Windows
