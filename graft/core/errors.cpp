#include "errors.h"
#include "helpers.h"

namespace graft {

std::string GraftError::make(ErrorCode code, const std::string& message) {
    return code_to_string(code) + ": " + message;
}

std::string GraftError::make_json(ErrorCode code, const std::string& message) {
    nlohmann::json j = {
        {"error", {
            {"code", code_to_int(code)},
            {"type", code_to_string(code)},
            {"message", message}
        }}
    };
    return j.dump();
}

int GraftError::code_to_int(ErrorCode code) {
    return static_cast<int>(code);
}

std::string GraftError::code_to_string(ErrorCode code) {
    switch (code) {
        // Runtime
        case ErrorCode::GE_RT_UNKNOWN:  return "GE_RT_UNKNOWN";
        case ErrorCode::GE_RT_INVARGS:  return "GE_RT_INVARGS";
        case ErrorCode::GE_RT_INVTOKN:  return "GE_RT_INVTOKN";
        case ErrorCode::GE_RT_NOPERM:   return "GE_RT_NOPERM";
        case ErrorCode::GE_RT_NOTFOUND: return "GE_RT_NOTFOUND";
        case ErrorCode::GE_RT_JSONERR:  return "GE_RT_JSONERR";
        case ErrorCode::GE_RT_TIMEOUT:  return "GE_RT_TIMEOUT";
        // Filesystem
        case ErrorCode::GE_FS_FILRDER:  return "GE_FS_FILRDER";
        case ErrorCode::GE_FS_FILWRER:  return "GE_FS_FILWRER";
        case ErrorCode::GE_FS_NOFILE:   return "GE_FS_NOFILE";
        case ErrorCode::GE_FS_NODIR:    return "GE_FS_NODIR";
        case ErrorCode::GE_FS_PATHER:   return "GE_FS_PATHER";
        case ErrorCode::GE_FS_EXISTS:   return "GE_FS_EXISTS";
        case ErrorCode::GE_FS_DELERR:   return "GE_FS_DELERR";
        // OS
        case ErrorCode::GE_OS_EXECER:   return "GE_OS_EXECER";
        case ErrorCode::GE_OS_ENVERR:   return "GE_OS_ENVERR";
        case ErrorCode::GE_OS_PROCER:   return "GE_OS_PROCER";
        // Window
        case ErrorCode::GE_WN_INITER:   return "GE_WN_INITER";
        case ErrorCode::GE_WN_WVFAIL:   return "GE_WN_WVFAIL";
        case ErrorCode::GE_WN_INVOP:    return "GE_WN_INVOP";
        // Auth
        case ErrorCode::GE_AU_INVTKN:   return "GE_AU_INVTKN";
        case ErrorCode::GE_AU_TOKEXP:   return "GE_AU_TOKEXP";
        case ErrorCode::GE_AU_NOPERM:   return "GE_AU_NOPERM";
        // Plugin
        case ErrorCode::GE_PL_LOADER:   return "GE_PL_LOADER";
        case ErrorCode::GE_PL_SYMRES:   return "GE_PL_SYMRES";
        case ErrorCode::GE_PL_INITER:   return "GE_PL_INITER";
        case ErrorCode::GE_PL_CALLER:   return "GE_PL_CALLER";
        case ErrorCode::GE_PL_UNLOAD:   return "GE_PL_UNLOAD";
        case ErrorCode::GE_PL_NOTFND:   return "GE_PL_NOTFND";
        // IPC
        case ErrorCode::GE_IPC_PIPER:   return "GE_IPC_PIPER";
        case ErrorCode::GE_IPC_CONER:   return "GE_IPC_CONER";
        case ErrorCode::GE_IPC_FRMER:   return "GE_IPC_FRMER";
        // Clipboard
        case ErrorCode::GE_CL_RDERR:    return "GE_CL_RDERR";
        case ErrorCode::GE_CL_WRERR:    return "GE_CL_WRERR";
        // Dialog
        case ErrorCode::GE_DL_OPENER:   return "GE_DL_OPENER";
        case ErrorCode::GE_DL_CANCEL:   return "GE_DL_CANCEL";
        // Resource
        case ErrorCode::GE_RS_NORES:    return "GE_RS_NORES";
        case ErrorCode::GE_RS_PACKER:   return "GE_RS_PACKER";
        case ErrorCode::GE_RS_EXTRER:   return "GE_RS_EXTRER";
        default: return "GE_UNKNOWN";
    }
}

} // namespace graft
