// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "Core/Contracts/IHardwareProbe.hpp"

#include <memory>

namespace protonbsd::platform {

/// The probe of the system this program was built for. Where none exists, the
/// returned probe answers Unavailable.
[[nodiscard]] std::unique_ptr<core::IHardwareProbe> createHardwareProbe();

} // namespace protonbsd::platform
