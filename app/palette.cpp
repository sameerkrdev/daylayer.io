// SPDX-License-Identifier: GPL-3.0-or-later
#include "palette.h"

#include "launcher/icon_provider.h"

#include <QQuickWindow>

namespace daylayer::app {

Palette::Palette(core::PaletteStore& store, QObject* parent) : QObject(parent), m_model(store) {
    m_engine.addImageProvider(QStringLiteral("app-icon"), new IconProvider);
}

bool Palette::load() {
    m_engine.setInitialProperties(
        {{QStringLiteral("paletteModel"), QVariant::fromValue(&m_model)}});
    m_engine.loadFromModule("Daylayer", "Palette");
    const QList<QObject*> roots = m_engine.rootObjects();
    m_window = roots.isEmpty() ? nullptr : qobject_cast<QQuickWindow*>(roots.constFirst());
    if (m_window == nullptr) {
        return false;
    }
    connect(m_window, &QWindow::visibleChanged, this, [this](bool visible) {
        if (!visible) {
            emit hidden();
        }
    });
    connect(m_window, SIGNAL(unusedChanged()), this, SLOT(letClicksThrough()));
    letClicksThrough();
    // Emitted on the render thread; the queued connection reports it on this thread.
    connect(m_window, &QQuickWindow::frameSwapped, this, [this] {
        if (m_waitingForFrame) {
            m_waitingForFrame = false;
            emit shown(std::chrono::nanoseconds(m_showTimer.nsecsElapsed()));
        }
    });
    return true;
}

void Palette::letClicksThrough() {
    const int unused = m_window->property("unused").toInt();
    // An empty mask is the whole window.
    m_window->setMask(unused > 0 ? QRegion(0, 0, m_window->width(), m_window->height() - unused)
                                 : QRegion());
}

void Palette::show(const QString& activationToken) {
    emit aboutToShow();
    m_showTimer.start();
    m_waitingForFrame = true;
    if (!activationToken.isEmpty()) {
        // Qt's Wayland plugin consumes and clears this variable in requestActivate().
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toLatin1());
    }
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
}

void Palette::search(const QString& query) {
    QMetaObject::invokeMethod(m_window, "search", query);
}

void Palette::fillIn(const QString& query) {
    QMetaObject::invokeMethod(m_window, "fillIn", query);
}

void Palette::setAi(QObject* ai) {
    m_window->setProperty("ai", QVariant::fromValue(ai));
}

void Palette::showAnswer(const QString& chat, const QString& output) {
    QMetaObject::invokeMethod(m_window, "showAnswer", chat, output);
}

void Palette::setStatus(const QString& status) {
    m_window->setProperty("statusText", status);
}

bool Palette::isVisible() const {
    return m_window != nullptr && m_window->isVisible();
}

void Palette::hide() {
    m_window->hide();
}

void Palette::toggle(const QString& activationToken) {
    if (m_window->isVisible()) {
        hide();
    } else {
        m_window->setProperty("resumes", true); // Where it was, if it closed a moment ago.
        show(activationToken);
    }
}

} // namespace daylayer::app
