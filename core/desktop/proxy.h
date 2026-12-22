// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <cstdint>
#include <optional>

namespace daylayer::core {

// A proxy the user typed (CMD-141).
struct ProxyAddress {
    bool socks = false; // SOCKS5; otherwise HTTP.
    QString host;
    std::uint16_t port = 0;

    bool operator==(const ProxyAddress&) const = default;
};
// "http://proxy.example:8080", "socks5://127.0.0.1:1080" or "proxy.example:8080", which is HTTP.
// Nothing for anything else, and for one with a login: the settings file would show it.
[[nodiscard]] std::optional<ProxyAddress> proxyAddress(const QString& typed);

} // namespace daylayer::core
