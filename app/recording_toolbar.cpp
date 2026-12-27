// SPDX-License-Identifier: GPL-3.0-or-later
#include "recording_toolbar.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibrary>
#include <QProcess>
#include <QProcessEnvironment>
#include <QQmlComponent>
#include <QQuickWindow>
#include <QRegion>
#include <QScreen>
#include <QTextStream>
#include <QTimer>

#include <unistd.h>

#include <array>
#include <cstdio>
#include <cstring>
#include <optional>
#include <utility>
#include <vector>

namespace daylayer::app {

namespace {

constexpr int kExitTimeoutMs = 1000;
constexpr int kFocusDelayMs = 500;
constexpr int kFocusBarMargin = 12;
constexpr int kCardMargin = 24;
constexpr int kWorkspaceMs = 50; // Between looks at which workspace shows.
constexpr std::size_t kReadSize = 4096;

QByteArray toLine(const ToolbarState& state) {
    const QRectF& area = state.area;
    const QJsonObject message{
        {QStringLiteral("recording"), state.recording},
        {QStringLiteral("paused"), state.paused},
        {QStringLiteral("starting"), state.starting},
        {QStringLiteral("countdown"), state.countdown},
        {QStringLiteral("problem"), state.problem},
        {QStringLiteral("screen"), state.screen},
        {QStringLiteral("area"), QJsonArray{area.x(), area.y(), area.width(), area.height()}},
        {QStringLiteral("options"), QJsonObject::fromVariantMap(state.options)},
        {QStringLiteral("videoSize"),
         QJsonArray{state.videoSize.width(), state.videoSize.height()}}};
    return QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n';
}

void sendCommand(const QString& command) {
    QTextStream(stdout) << command << Qt::endl;
}

// Sets where an X11 window takes pointer input; false when this is not X11. QWindow::setMask()
// cannot do it: on X11 that also cuts off what the window shows. Qt's X11 plugin links this
// library, so it is already loaded and asking for it by name adds no dependency.
bool setX11InputAreas(const QWindow& window, const QList<QRect>& areas) {
    auto* x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (x11 == nullptr || x11->connection() == nullptr) {
        return false;
    }
    struct Rectangle { // xcb_rectangle_t
        qint16 x, y;
        quint16 width, height;
    };
    using ShapeRectangles =
        unsigned (*)(xcb_connection_t*, quint8 operation, quint8 kind, quint8 ordering,
                     quint32 window, qint16 x, qint16 y, quint32 count, const Rectangle*);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): how a symbol is looked up.
    static const auto shapeRectangles = reinterpret_cast<ShapeRectangles>(
        QLibrary::resolve(QStringLiteral("xcb-shape"), 0, "xcb_shape_rectangles"));
    if (shapeRectangles == nullptr) {
        return false;
    }
    constexpr quint8 kSet = 0;       // XCB_SHAPE_SO_SET
    constexpr quint8 kInput = 2;     // XCB_SHAPE_SK_INPUT
    constexpr quint8 kUnordered = 0; // XCB_CLIP_ORDERING_UNSORTED
    const qreal scale = window.devicePixelRatio();
    std::vector<Rectangle> rectangles;
    for (const QRect& area : areas) {
        const QRect pixels =
            QRectF(area.topLeft() * scale, QSizeF(area.size()) * scale).toAlignedRect();
        rectangles.push_back({.x = static_cast<qint16>(pixels.x()),
                              .y = static_cast<qint16>(pixels.y()),
                              .width = static_cast<quint16>(pixels.width()),
                              .height = static_cast<quint16>(pixels.height())});
    }
    shapeRectangles(x11->connection(), kSet, kInput, kUnordered,
                    static_cast<quint32>(window.winId()), 0, 0,
                    static_cast<quint32>(rectangles.size()), rectangles.data());
    return true;
}

// Whether `window` is an X11 window on another workspace than the one that shows, or not an X11
// window, so that nobody can tell. Desktops tell X11 programs both numbers (_NET_CURRENT_DESKTOP
// and _NET_WM_DESKTOP of the EWMH standard). As above, Qt has loaded the library.
bool isOnOtherWorkspace(const QWindow& window) {
    auto* x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (x11 == nullptr || x11->display() == nullptr) {
        return true;
    }
    using Id = unsigned long; // Atom and Window
    using InternAtom = Id (*)(Display*, const char* name, int onlyIfExists);
    using RootWindow = Id (*)(Display*);
    using GetProperty = int (*)(Display*, Id window, Id property, long offset, long length,
                                int remove, Id wantedType, Id* type, int* format,
                                unsigned long* count, unsigned long* left, unsigned char** value);
    using Free = int (*)(void*);
    const auto resolve = [](const char* name) {
        return QLibrary::resolve(QStringLiteral("X11"), 6, name);
    };
    // NOLINTBEGIN(cppcoreguidelines-pro-type-reinterpret-cast): how a symbol is looked up.
    static const auto internAtom = reinterpret_cast<InternAtom>(resolve("XInternAtom"));
    static const auto rootWindow = reinterpret_cast<RootWindow>(resolve("XDefaultRootWindow"));
    static const auto getProperty = reinterpret_cast<GetProperty>(resolve("XGetWindowProperty"));
    static const auto release = reinterpret_cast<Free>(resolve("XFree"));
    // NOLINTEND(cppcoreguidelines-pro-type-reinterpret-cast)
    if (internAtom == nullptr || rootWindow == nullptr || getProperty == nullptr ||
        release == nullptr) {
        return true;
    }
    Display* display = x11->display();
    const auto number = [display](Id of, const char* property) -> std::optional<unsigned long> {
        constexpr Id kCardinal = 6;   // XA_CARDINAL
        constexpr int kLongBits = 32; // Xlib gives 32-bit values as longs.
        Id type = 0;
        int format = 0;
        unsigned long count = 0;
        unsigned long left = 0;
        unsigned char* value = nullptr;
        std::optional<unsigned long> result;
        if (getProperty(display, of, internAtom(display, property, 0), 0, 1, 0, kCardinal, &type,
                        &format, &count, &left, &value) == 0 &&
            format == kLongBits && count == 1) {
            std::memcpy(&result.emplace(), value, sizeof(unsigned long));
        }
        if (value != nullptr) {
            release(value);
        }
        return result;
    };
    constexpr unsigned long kEveryWorkspace = 0xFFFFFFFF;
    const auto shown = number(rootWindow(display), "_NET_CURRENT_DESKTOP");
    const auto own = number(window.winId(), "_NET_WM_DESKTOP");
    // GNOME sets the first one at the first change only. The window may not be there yet.
    return shown && own && (*own & kEveryWorkspace) != kEveryWorkspace && *own != *shown;
}

} // namespace

RecordingToolbar::RecordingToolbar(QObject* parent)
    : QObject(parent), m_useX11(QGuiApplication::platformName() == u"wayland" &&
                                qEnvironmentVariableIsSet("DISPLAY")) {}

RecordingToolbar::~RecordingToolbar() {
    if (m_process != nullptr) {
        m_process->disconnect(this);
        m_process->closeWriteChannel();
        m_process->waitForFinished(kExitTimeoutMs);
    }
}

void RecordingToolbar::show(const ToolbarState& state) {
    m_state = state;
    if (m_process == nullptr) {
        start();
    } else {
        send();
    }
}

void RecordingToolbar::update(const ToolbarState& state) {
    m_state = state;
    if (m_process != nullptr) {
        send();
    }
}

void RecordingToolbar::hide() {
    m_hidden = false;
    if (QProcess* process = std::exchange(m_process, nullptr)) {
        process->closeWriteChannel();
    }
}

void RecordingToolbar::send() {
    m_process->write(toLine(m_state));
}

void RecordingToolbar::start() {
    auto* process = new QProcess(this);
    m_process = process;
    m_hidden = false;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.remove(QStringLiteral("XDG_ACTIVATION_TOKEN"));
    if (m_useX11) {
        environment.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("xcb"));
    }
    process->setProcessEnvironment(environment);
    process->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process] {
        while (process->canReadLine()) {
            const QByteArray command = process->readLine().trimmed();
            if (command == "stop") {
                emit stopRequested();
            } else if (command == "cancel") {
                emit cancelRequested();
            } else if (command == "pause" || command == "resume") {
                emit pauseRequested(command == "pause");
            } else if (command == "hidden" || command == "shown") {
                m_hidden = command == "hidden";
            } else if (command.startsWith("mute ") || command.startsWith("webcam ") ||
                       command.startsWith("hide ") || command.startsWith("focus ") ||
                       command.startsWith("shot ")) {
                emit recorderCommand(command);
            }
        }
    });
    connect(process, &QProcess::finished, this,
            [this, process](int exitCode, QProcess::ExitStatus status) {
                process->deleteLater();
                if (m_process != process) {
                    return; // Hidden.
                }
                m_process = nullptr;
                const bool failed = status != QProcess::NormalExit || exitCode != 0;
                if (failed && std::exchange(m_useX11, false)) {
                    qWarning("The recording toolbar failed on X11; starting it on Wayland.");
                    start();
                }
            });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && m_process == process) {
            qWarning("The recording toolbar did not start: %s", qPrintable(process->errorString()));
            m_process = nullptr;
            process->deleteLater();
        }
    });
    process->start(QCoreApplication::applicationFilePath(), {QStringLiteral("recording-toolbar")});
    if (m_process == process) {
        send();
    }
}

RecordingBackend::RecordingBackend(QObject* parent)
    : QObject(parent), m_notifier(STDIN_FILENO, QSocketNotifier::Read) {
    connect(&m_notifier, &QSocketNotifier::activated, this, &RecordingBackend::readInput);
    m_workspaceTimer.setInterval(kWorkspaceMs);
    connect(&m_workspaceTimer, &QTimer::timeout, this, &RecordingBackend::checkWorkspace);
}

RecordingBackend::~RecordingBackend() = default;

bool RecordingBackend::placed() {
    return QGuiApplication::platformName() == u"xcb";
}

void RecordingBackend::stopRecording() {
    sendCommand(QStringLiteral("stop"));
}

void RecordingBackend::setPaused(bool paused) {
    sendCommand(paused ? QStringLiteral("pause") : QStringLiteral("resume"));
}

void RecordingBackend::setHidden(bool hidden) {
    sendCommand(hidden ? QStringLiteral("hidden") : QStringLiteral("shown"));
}

void RecordingBackend::tellRecorder(const QString& command) {
    sendCommand(command);
}

bool RecordingBackend::copyPicture(const QString& path) {
    const QImage picture(path);
    if (picture.isNull()) {
        return false;
    }
    QGuiApplication::clipboard()->setImage(picture);
    return true;
}

void RecordingBackend::setInputAreas(const QList<QRectF>& areas) {
    if (m_window == nullptr) {
        return;
    }
    QRegion region;
    QList<QRect> rects;
    for (const QRectF& area : areas) {
        rects.append(area.toAlignedRect());
        region += rects.last();
    }
    if (rects.isEmpty()) {
        rects.append(QRect({}, m_window->size()));
    }
    if (!setX11InputAreas(*m_window, rects)) {
        m_window->setMask(region);
    }
}

void RecordingBackend::checkWorkspace() {
    const bool away = m_window != nullptr && isOnOtherWorkspace(*m_window);
    if (away != m_away) {
        m_away = away;
        emit awayChanged();
    }
}

void RecordingBackend::readInput() {
    std::array<char, kReadSize> chunk{};
    const ssize_t size = ::read(STDIN_FILENO, chunk.data(), chunk.size());
    if (size <= 0) {
        QCoreApplication::quit(); // The resident process closed the pipe, or ended.
        return;
    }
    m_input.append(chunk.data(), size);
    for (qsizetype end = m_input.indexOf('\n'); end >= 0; end = m_input.indexOf('\n')) {
        apply(QJsonDocument::fromJson(m_input.first(end)).object());
        m_input.remove(0, end + 1);
    }
}

void RecordingBackend::apply(const QJsonObject& message) {
    const QJsonArray area = message.value(QStringLiteral("area")).toArray();
    m_state = {.recording = message.value(QStringLiteral("recording")).toBool(),
               .paused = message.value(QStringLiteral("paused")).toBool(),
               .starting = message.value(QStringLiteral("starting")).toBool(),
               .countdown = message.value(QStringLiteral("countdown")).toInt(),
               .problem = message.value(QStringLiteral("problem")).toString(),
               .screen = message.value(QStringLiteral("screen")).toString(),
               .area = QRectF(area.at(0).toDouble(), area.at(1).toDouble(), area.at(2).toDouble(),
                              area.at(3).toDouble()),
               .options = message.value(QStringLiteral("options")).toObject().toVariantMap(),
               .videoSize =
                   QSize(message.value(QStringLiteral("videoSize")).toArray().at(0).toInt(),
                         message.value(QStringLiteral("videoSize")).toArray().at(1).toInt())};
    const bool watch = m_state.options.value(QStringLiteral("source")).toString() == u"workspace";
    if (watch && !m_workspaceTimer.isActive()) {
        m_workspaceTimer.start();
    }
    if (m_window == nullptr) {
        showWindow();
    }
    emit changed();
}

void RecordingBackend::showWindow() {
    QScreen* screen = QGuiApplication::primaryScreen();
    for (QScreen* candidate : QGuiApplication::screens()) {
        if (candidate->name() == m_state.screen) {
            screen = candidate;
        }
    }
    const QSize size = screen->size();
    m_recordArea =
        QRectF(m_state.area.x() * size.width(), m_state.area.y() * size.height(),
               m_state.area.width() * size.width(), m_state.area.height() * size.height());

    const QString source = m_state.options.value(QStringLiteral("source")).toString();
    const bool focus = source == u"focus";
    const bool dictates = source == u"dictate";
    const bool shot = source == u"shot";
    const char* bar = "RecordingBar";
    if (source == u"scroll") {
        bar = "ScrollingBar";
    } else if (focus) {
        bar = "FocusBar";
    } else if (shot) {
        bar = "ScreenshotCard";
    } else if (dictates) {
        bar = "DictationPill";
    }
    QQmlComponent component(&m_engine, "Daylayer", bar);
    m_window.reset(qobject_cast<QQuickWindow*>(component.createWithInitialProperties(
        {{QStringLiteral("backend"), QVariant::fromValue(this)}})));
    if (m_window == nullptr) {
        qWarning("Recording toolbar failed: %s", qPrintable(component.errorString()));
        QCoreApplication::exit(1);
        return;
    }
    m_window->setScreen(screen);
    if (focus) {
        // At the top in the middle; the user drags it elsewhere. Without X11 the desktop places it.
        const QRect area = screen->availableGeometry();
        m_window->setPosition(area.center().x() - (m_window->width() / 2),
                              area.top() + kFocusBarMargin);
        showWithoutFocus();
        return;
    }
    if (shot) {
        const QRect area = screen->availableGeometry();
        m_window->setPosition(area.right() - m_window->width() - kCardMargin,
                              area.bottom() - m_window->height() - kCardMargin);
        showWithoutFocus();
        return;
    }
    // A transparent window over the screen's work area, with the toolbar inside it.
    if (!placed()) {
        // GNOME ignores where a Wayland window asks to be. Maximized, not full screen: GNOME 50
        // paints black behind full-screen windows, which hides the desktop.
        m_window->showMaximized();
        return;
    }
    QRect area = screen->availableGeometry();
    if (area == screen->geometry()) {
        area.adjust(0, 0, 0, -1); // A window exactly as large as the screen counts as full screen.
    }
    m_window->setGeometry(area);
    // Fixed, so that GNOME does not maximize it: a maximized window is not kept on top.
    m_window->setMinimumSize(area.size());
    m_window->setMaximumSize(area.size());
    showWithoutFocus();
}

// Appearing must not take the keyboard from the user's app; a later click on it may.
void RecordingBackend::showWithoutFocus() {
    m_window->setFlag(Qt::WindowDoesNotAcceptFocus);
    m_window->show();
    if (m_state.options.value(QStringLiteral("source")).toString() == u"dictate") {
        return; // The keyboard stays with the app that gets the text, also after a click.
    }
    QTimer::singleShot(kFocusDelayMs, m_window.get(),
                       [this] { m_window->setFlag(Qt::WindowDoesNotAcceptFocus, false); });
}

} // namespace daylayer::app
