/* License: Simplified BSD (see COPYING.BSD) */

#pragma once

#include <cstdint>

class SiporaArchiveBudget {
  public:
    static constexpr uint32_t MaxEntries = 100'000;
    static constexpr uint64_t MaxMemberBytes = 256ull * 1024 * 1024;
    static constexpr uint64_t MaxEagerBytes = 256ull * 1024 * 1024;
    static constexpr uint64_t MaxIndexedBytes = 4ull * 1024 * 1024 * 1024;

    explicit SiporaArchiveBudget(bool eager) : remaining_(eager ? MaxEagerBytes : MaxIndexedBytes) {}

    bool Add(uint64_t memberBytes) {
        if (entries_ >= MaxEntries || memberBytes > MaxMemberBytes || memberBytes > remaining_) {
            return false;
        }
        entries_++;
        remaining_ -= memberBytes;
        return true;
    }

  private:
    uint32_t entries_ = 0;
    uint64_t remaining_;
};
