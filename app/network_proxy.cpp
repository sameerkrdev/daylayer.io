// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_proxy.h"

#include "core/desktop/proxy.h"
#include "preferences.h"

#include <QHostAddress>
#include <QNetworkProxy>
#include <QNetworkProxyFactory>

#include <memory>
#include <optional>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

bool isThisComputer(const QString& host) {
    return host.compare(u"localhost", Qt::CaseInsensitive) == 0 || QHostAddress(host).isLoopback();
}

class ProxyFactory : public QNetworkProxyFactory {
public:
    explicit ProxyFactory(const QString& setting)
        : m_system(setting == u"system"), m_typed(core::proxyAddress(setting)) {}

    QList<QNetworkProxy> queryProxy(const QNetworkProxyQuery& query) override {
        const QNetworkProxy direct(QNetworkProxy::NoProxy);
        if (isThisComputer(query.peerHostName())) {
            return {direct};
        }
        if (m_system) {
            return systemProxyForQuery(query);
        }
        if (!m_typed) {
            return {direct};
        }
        return {
            QNetworkProxy(m_typed->socks ? QNetworkProxy::Socks5Proxy : QNetworkProxy::HttpProxy,
                          m_typed->host, m_typed->port)};
    }

private:
    bool m_system;
    std::optional<core::ProxyAddress> m_typed;
};

} // namespace

void useProxySetting() {
    // Qt owns the factory from here on.
    QNetworkProxyFactory::setApplicationProxyFactory(
        std::make_unique<ProxyFactory>(preferences::networkProxy()).release());
} // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): Qt deletes it.

} // namespace daylayer::app
