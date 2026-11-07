#include "version.h"

#include <string>

namespace pipeeq {

std::string getVersionString() {
    return std::string("PipeEQ ") + kVersionString;
}

} // namespace pipeeq
