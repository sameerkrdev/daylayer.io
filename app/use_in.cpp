// SPDX-License-Identifier: GPL-3.0-or-later
#include "use_in.h"

#include <QVariantMap>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

UseIn& UseIn::instance() {
    static UseIn only;
    return only;
}

UseIn* UseIn::create(QQmlEngine* /*engine*/, QJSEngine* /*scripts*/) {
    QJSEngine::setObjectOwnership(&instance(), QJSEngine::CppOwnership);
    return &instance();
}

QVariantList UseIn::places(const QString& kind, const QString& without) const {
    QVariantList result;
    for (const Place& place : m_places) {
        if (place.id != without && place.kinds.contains(kind) && place.on()) {
            result << QVariantMap{{u"id"_s, place.id},
                                  {u"icon"_s, place.icon},
                                  {u"tint"_s, place.tint},
                                  {u"name"_s, place.name},
                                  {u"detail"_s, place.detail}};
        }
    }
    return result;
}

void UseIn::send(const QString& id, const QString& path) const {
    const auto found = std::ranges::find(m_places, id, &Place::id);
    if (found != m_places.end() && !path.isEmpty()) {
        found->run(path);
    }
}

} // namespace daylayer::app
