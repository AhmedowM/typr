#include <typr/error.hpp>

namespace typr {

std::string_view toString(ErrorCode code) noexcept {
    switch (code) {
        case ErrorCode::None:            return "no error";
        case ErrorCode::InvalidArgument: return "invalid argument";
        case ErrorCode::InvalidMode:     return "invalid mode";
        case ErrorCode::AlreadyRunning:  return "already running";
        case ErrorCode::NotRunning:      return "not running";
        case ErrorCode::InvalidState:    return "invalid state";
        case ErrorCode::EmptyContent:    return "empty content";
        case ErrorCode::ContentFailed:   return "content provider failed";
        case ErrorCode::StorageFailed:   return "storage operation failed";
        case ErrorCode::FileError:       return "file I/O error";
        case ErrorCode::NotFound:        return "not found";
        case ErrorCode::Unsupported:     return "feature not enabled";
        case ErrorCode::Unknown:         return "unknown error";
    }
    return "unknown error";
}

} // namespace typr
