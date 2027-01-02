// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Domain/Hardware.hpp"
#include "Core/Domain/Result.hpp"

namespace protonbsd::core {

class IHardwareProbe {
public:
    virtual ~IHardwareProbe() = default;

    /// Partial information is a success with warnings. An error means that
    /// detection as a whole is not possible on this system.
    virtual Result<HardwareProfile> probe() = 0;
};

} // namespace protonbsd::core
