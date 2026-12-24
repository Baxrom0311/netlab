#pragma once
// The test certificate and private key every QUIC endpoint uses (see cert.cpp).
#include <cstdint>

namespace netlab::quic::detail {
extern const std::uint8_t kCertDer[381];
extern const std::uint8_t kKeyRaw[32];
}  // namespace netlab::quic::detail
