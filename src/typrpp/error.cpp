#include <stddef.h>

#include <typr/error.h>

#include <typrpp/error.hpp>

#include <ostream>

namespace typrpp {

Error::Error(ErrorCode code)
    : std::runtime_error([code] {
        char buf[256] = {};
        ::engineErrorToString(static_cast<::EngineError>(code), buf, sizeof(buf));
        buf[sizeof(buf) - 1] = '\0';
        return std::string(buf);
    }()), m_code(code) {}

std::ostream& operator<<(std::ostream& os, ErrorCode code) {
    switch (code) {
        case ErrorCode::None:           return os << "none";
        case ErrorCode::InvalidMode:    return os << "invalid_mode";
        case ErrorCode::InvalidTimeout: return os << "invalid_timeout";
        case ErrorCode::AlreadyRunning: return os << "already_running";
        case ErrorCode::NotRunning:     return os << "not_running";
        case ErrorCode::Config:         return os << "config";
        case ErrorCode::Content:        return os << "content";
        case ErrorCode::State:          return os << "state";
        case ErrorCode::Provider:       return os << "provider";
        case ErrorCode::File:           return os << "file";
        case ErrorCode::Unknown:        return os << "unknown";
    }
    return os << "unknown";
}

std::ostream& operator<<(std::ostream& os, const Error& err) {
    return os << "Error(" << err.code() << "): " << err.what();
}

}
