#include "os_error.h"
#include <string>
#include <utility>

namespace nano_edr {

OsErrorKind OsErrorKindOf(os_status status) {
    switch (status) {
        case OS_NO_SUCH_PROCESS: return OsErrorKind::kNoSuchProcess;
        case OS_NO_SUCH_FILE:    return OsErrorKind::kNoSuchFile;
        case OS_PID_REUSED:      return OsErrorKind::kPidReused;
        case OS_ACCESS_DENIED:   return OsErrorKind::kAccessDenied;
        case OS_BUSY:            return OsErrorKind::kBusy;
        case OS_INVALID_ARG:     return OsErrorKind::kInvalidArg;
        case OS_CONFIG_ERROR:    return OsErrorKind::kConfigError;
        case OS_UNSUPPORTED:     return OsErrorKind::kUnsupported;
        
        case OS_NOT_STARTED:
        case OS_ALREADY_STARTED:
        case OS_STOPPED:         return OsErrorKind::kBadCall;
        
        case OS_IO_ERROR:
        case OS_BUFFER_TOO_SMALL: return OsErrorKind::kIoError;
        
        default:                 return OsErrorKind::kUnknown;
    }
}

OsError MakeOsError(os_status status, std::string context) {
    return OsError{
        OsErrorKindOf(status),
        os_status_str(status),
        std::move(context)
    };
}

std::string OsError::Message() const {
    if (context.empty()) {
        return text;
    }
    return context + ": " + text;
}

const char* OutcomeText(const std::expected<void, OsError>& result) {
    if (result) {
        return "OS_OK";
    }
    return result.error().text;
}

}