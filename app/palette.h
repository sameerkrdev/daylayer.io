// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "palette_model.h"

#include <QElapsedTimer>
#include <QObject>
#include <QQmlApplicationEngine>

#include <chrono>

class QQuickWindow;

namespace daylayer::app {

// The resident palette window. It is built once at startup and only shown or hidden after.
class Palette : public QObject {
    Q_OBJECT

public:
    explicit Palette(core::PaletteStore& store, QObject* parent = nullptr);

    // Builds the hidden window. Returns false if QML failed to load.
    [[nodiscard]] bool load();

    // activationToken is an xdg-activation token from the caller, or empty.
    void show(const QString& activationToken);
    void hide();
    void toggle(const QString& activationToken);

    [[nodiscard]] bool isVisible() const;
    // Types `query` into the open palette.
    void search(const QString& query);

    // Types `query` and goes to what its first result asks for.
    void fillIn(const QString& query);

    // For PaletteAnswer.qml.
    void setAi(QObject* ai);
    // Shows the AI's answer in this chat as it arrives. `output` is an AiCommand's: what Enter
    // does with it, and whether it is copied by itself.
    void showAnswer(const QString& chat, const QString& output);

    // Shows a message under the results while the palette is visible.
    void setStatus(const QString& status);

    [[nodiscard]] QQuickWindow* window() const { return m_window; }
    [[nodiscard]] QQmlEngine& engine() { return m_engine; }
    [[nodiscard]] PaletteModel& model() { return m_model; }

signals:
    void aboutToShow();
    void hidden();
    // Time from show() to the first frame presented after it.
    void shown(std::chrono::nanoseconds latency);

private slots:
    // Clicks under the compact bar go to the window behind it.
    void letClicksThrough();

private: // NOLINT(readability-redundant-access-specifiers)
    PaletteModel m_model;
    QQmlApplicationEngine m_engine;
    QQuickWindow* m_window = nullptr;
    QElapsedTimer m_showTimer;
    bool m_waitingForFrame = false;
};

} // namespace daylayer::app
