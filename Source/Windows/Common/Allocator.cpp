// SPDX-License-Identifier: MIT
#include <FEXCore/Utils/AllocatorHooks.h>
#include <FEXCore/Utils/TypeDefines.h>
#include "Windows/Common/FEXUnixLib.h"

#include <array>
#include <chrono>
#include <cstdlib>
#include <libloaderapi.h>
#include <sysinfoapi.h>
#include <synchapi.h>
#include <windef.h>
#include <winternl.h>
#include <winnt.h>
#include <wine/debug.h>

// madeira [fex-heap-owner]: defined in External/rpmalloc/rpmalloc/rpmalloc.c
extern "C" int ios_rpm_release_clears_owner;

namespace FEX::Windows::Allocator {
void SetupHooks(HMODULE ntdll) {
  FEXCore::Allocator::HookPtrs Ptrs {};

  Ptrs = {
    .VirtualName = UnixLib::VirtualName,
    .VirtualTHPControl = UnixLib::VirtualTHPControl,
  };

  SYSTEM_INFO system_info {};
  GetSystemInfo(&system_info);
  FEXCore::Allocator::SetupHooks(system_info.dwPageSize, Ptrs);

  // madeira [fex-heap-owner]: 1 clears a released heap's owner (see heap_release in rpmalloc.c); unset/0: as before
  const char* HeapOwner = std::getenv("MADEIRA_FEX_HEAP_OWNER");
  ios_rpm_release_clears_owner = HeapOwner && HeapOwner[0] == '1';
}
} // namespace FEX::Windows::Allocator
