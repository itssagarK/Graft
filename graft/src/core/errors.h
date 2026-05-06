#ifndef GRAFT_ERRORS_H
#define GRAFT_ERRORS_H

#include <string>
#include <nlohmann/json.hpp>

namespace graft {

/**
 * Standard error codes for the Graft framework.
 * Format: GE_<MODULE>_<CODE>
 *   GE = Graft Error
 *   Module: RT (runtime), FS (filesystem), OS, WN (window), AU (auth),
 *           PL (plugin), IPC, CL (clipboard), DL (dialog), RS (resource)
 */
enum class ErrorCode {
    // Runtime errors
    GE_RT_UNKNOWN = 1000,
    GE_RT_INVARGS,        // Invalid arguments
    GE_RT_INVTOKN,        // Invalid token
    GE_RT_NOPERM,         // Permission denied
    GE_RT_NOTFOUND,       // Method not found
    GE_RT_JSONERR,        // JSON parse error
    GE_RT_TIMEOUT,        // Operation timed out

    // Filesystem errors
    GE_FS_FILRDER = 2000, // File read error
    GE_FS_FILWRER,        // File write error
    GE_FS_NOFILE,         // File not found
    GE_FS_NODIR,          // Directory not found
    GE_FS_PATHER,         // Path traversal rejected
    GE_FS_EXISTS,         // Already exists
    GE_FS_DELERR,         // Delete error

    // OS errors
    GE_OS_EXECER = 3000,  // Command execution error
    GE_OS_ENVERR,         // Environment variable error
    GE_OS_PROCER,         // Process error

    // Window errors
    GE_WN_INITER = 4000,  // Window init error
    GE_WN_WVFAIL,         // WebView failure
    GE_WN_INVOP,          // Invalid window operation

    // Auth errors
    GE_AU_INVTKN = 5000,  // Invalid token
    GE_AU_TOKEXP,         // Token expired
    GE_AU_NOPERM,         // No permission

    // Plugin errors
    GE_PL_LOADER = 6000,  // Plugin load error
    GE_PL_SYMRES,         // Symbol resolution error
    GE_PL_INITER,         // Plugin init error
    GE_PL_CALLER,         // Plugin call error
    GE_PL_UNLOAD,         // Plugin unload error
    GE_PL_NOTFND,         // Plugin not found

    // IPC errors
    GE_IPC_PIPER = 7000,  // Pipe error
    GE_IPC_CONER,         // Connection error
    GE_IPC_FRMER,         // Framing error

    // Clipboard errors
    GE_CL_RDERR = 8000,   // Clipboard read error
    GE_CL_WRERR,          // Clipboard write error

    // Dialog errors
    GE_DL_OPENER = 9000,  // Dialog open error
    GE_DL_CANCEL,         // Dialog cancelled

    // Resource errors
    GE_RS_NORES = 10000,  // Resource not found
    GE_RS_PACKER,         // Resource pack error
    GE_RS_EXTRER,         // Resource extract error
};

/**
 * Helper class for building consistent JSON error responses.
 */
class GraftError {
public:
    static std::string make(ErrorCode code, const std::string& message);
    static std::string make_json(ErrorCode code, const std::string& message);
    static std::string code_to_string(ErrorCode code);
    static int code_to_int(ErrorCode code);
};

} // namespace graft

#endif
