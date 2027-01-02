// SPDX-License-Identifier: Apache-2.0
#include "Platform/Hardware/HardwareProbe.hpp"

namespace protonbsd::platform {
namespace {

class UnsupportedHardwareProbe final : public core::IHardwareProbe {
public:
    core::Result<core::HardwareProfile> probe() override {
        return core::Error{core::ErrorCode::Unavailable,
                           "hardware detection is only implemented for FreeBSD"};
    }
};

} // namespace

std::unique_ptr<core::IHardwareProbe> createHardwareProbe() {
    return std::make_unique<UnsupportedHardwareProbe>();
}

} // namespace protonbsd::platform
