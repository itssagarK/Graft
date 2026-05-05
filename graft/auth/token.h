#ifndef GRAFT_TOKEN_H
#define GRAFT_TOKEN_H

#include <string>
#include <cstdint>

namespace graft {
namespace auth {

class TokenGenerator {
public:
    TokenGenerator();
    explicit TokenGenerator(const std::string& secret);

    std::string generate();
    bool validate(const std::string& token) const;
    void set_secret(const std::string& secret);

private:
    std::string secret_;
    std::string compute_hmac(const std::string& data) const;
    std::string bytes_to_hex(const uint8_t* bytes, size_t len) const;
};

class TokenValidator {
public:
    TokenValidator(const std::string& secret);

    bool validate(const std::string& token) const;
    std::string get_error() const;

private:
    std::string secret_;
    mutable std::string last_error_;
};

} // namespace auth
} // namespace graft

#endif // GRAFT_TOKEN_H
