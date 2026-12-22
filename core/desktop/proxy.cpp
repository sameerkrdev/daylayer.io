// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/desktop/proxy.h"

#include <QUrl>

namespace daylayer::core {

using namespace Qt::StringLiterals;

std::optional<ProxyAddress> proxyAddress(const QString& typed) {
    const QString text = typed.trimmed();
    const QUrl url(text.contains(u"://") ? text : u"http://"_s + text, QUrl::StrictMode);
    const bool socks = url.scheme() == u"socks5";
    if (!url.isValid() || (!socks && url.scheme() != u"http") || url.host().isEmpty() ||
        url.port() <= 0 || !url.userInfo().isEmpty()) {
        return std::nullopt;
    }
    return ProxyAddress{
        .socks = socks, .host = url.host(), .port = static_cast<std::uint16_t>(url.port())};
}

} // namespace daylayer::core
