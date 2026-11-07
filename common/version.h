#pragma once

#include <string>

namespace pipeeq {

// Application version - matches the CMake project version
inline constexpr const char* kVersionString = "1.0.0";

// Returns the full version string with optional build info
std::string getVersionString();

} // namespace pipeeq
