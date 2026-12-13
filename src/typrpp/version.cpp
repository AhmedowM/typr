#include <typr/version.h>

#include <typrpp/version.hpp>

namespace typrpp {

const uint32_t EngineVersion::Major = TYPR_VERSION_MAJOR;
const uint32_t EngineVersion::Minor = TYPR_VERSION_MINOR;
const uint32_t EngineVersion::Patch = TYPR_VERSION_PATCH;
std::string_view EngineVersion::operator()() noexcept { return TYPR_VERSION_STRING; }

} // namespace typrpp
