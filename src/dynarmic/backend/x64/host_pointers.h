/* This file is part of the dynarmic project.
 * SPDX-License-Identifier: 0BSD
 */

#pragma once

#include <mcl/stdint.hpp>

#include "dynarmic/backend/x64/exclusive_monitor_friend.h"
#include "dynarmic/interface/exclusive_monitor.h"

namespace Dynarmic::Backend::X64 {

/// Host addresses that emitted code needs. Emitted code reads them from the JIT state instead of
/// embedding them, so that the same code bytes work for every core and in every process.
struct HostPointers {
    const void* conf = nullptr;
    void* callbacks = nullptr;
    void* lookup_block_arg = nullptr;
    void* page_table = nullptr;
    void* fastmem_pointer = nullptr;
    void* fast_dispatch_table = nullptr;
    const void* tpidrro_el0 = nullptr;
    void* tpidr_el0 = nullptr;
    void* exclusive_lock = nullptr;
    void* exclusive_addresses = nullptr;
    void* exclusive_address = nullptr;
    void* exclusive_value = nullptr;

    template<typename UserConfig>
    void SetFromConfig(const UserConfig& config) {
        conf = &config;
        callbacks = config.callbacks;
        fastmem_pointer = config.fastmem_pointer;
        if (config.global_monitor) {
            exclusive_lock = const_cast<int*>(GetExclusiveMonitorLockPointer(config.global_monitor));
            exclusive_addresses = GetExclusiveMonitorAddressPointer(config.global_monitor, 0);
            exclusive_address = GetExclusiveMonitorAddressPointer(config.global_monitor, config.processor_id);
            exclusive_value = GetExclusiveMonitorValuePointer(config.global_monitor, config.processor_id);
        }
    }
};

}  // namespace Dynarmic::Backend::X64
