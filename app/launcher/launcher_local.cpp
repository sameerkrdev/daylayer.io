// SPDX-License-Identifier: GPL-3.0-or-later
// Reading text and codes in pictures, and dictation: the palette's side of both. The work itself
// is in app/vision and app/dictation.
#include "app_identity.h"
#include "core/dictation/dictation.h"
#include "launch.h"
#include "launcher.h"
#include "palette.h"
#include "palette_model.h"
#include "preferences.h"
#include "preview.h"
#include "sources.h"

#include <QFileInfo>
#include <QLocale>

#include <algorithm>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using sources::item;
using After = PaletteAction::After;

constexpr auto kIndexDelay = 3s;  // Not while the palette is opening.
constexpr auto kProblemTime = 4s; // For the pill to show what went wrong.

QString wordsText(const QString& text) {
    const int words = core::wordCount(text);
    return words == 1 ? sources::tr("1 word") : sources::tr("%1 words").arg(words);
}

} // namespace

void Launcher::setUpLocalTools() {
    m_indexTimer.setSingleShot(true);
    m_indexTimer.setInterval(kIndexDelay);
    connect(&m_indexTimer, &QTimer::timeout, this, &Launcher::indexPictures);
    connect(&m_palette, &Palette::aboutToShow, &m_indexTimer, qOverload<>(&QTimer::start));
    connect(&m_picker, &Picker::clipsChanged, &m_indexTimer, qOverload<>(&QTimer::start));
    connect(&m_textIndex, &TextIndex::changed, this, &Launcher::countLocal);
    m_picker.setTextOf([this](const QString& path) { return m_textIndex.textOf(path); });
    connect(&m_picker, &Picker::pictureRead, this, [this](const Reading& reading) {
        if (m_palette.isVisible() && reading.onlyText()) {
            launch::copy(reading.text);
            m_palette.setStatus(tr("Copied the text."));
            return;
        }
        m_palette.show({});
        showReading(tr("Text in the copied picture"), reading);
    });
    connect(&m_localTools, &LocalTools::readPicturesWanted, &m_indexTimer,
            qOverload<>(&QTimer::start));
    connect(&m_localTools, &LocalTools::forgetPicturesWanted, &m_textIndex, &TextIndex::clear);
    connect(&m_localTools, &LocalTools::forgetDictationsWanted, this, [this] {
        m_dictations.clear();
        countLocal();
    });

    connect(&m_localTools, &LocalTools::practiceWanted, this, [this] {
        dictate({}, [this](const QString& text) { emit m_localTools.practised(text); });
    });

    m_dictation.setRewriter(
        [this](const QString& text, const auto& done) { rewriteDictation(text, done); });
    connect(&m_dictation, &Dictation::changed, this, &Launcher::showPill);
    connect(&m_dictation, &Dictation::failed, this, [this](const QString& problem) {
        stopListening();
        m_companion.dictated({});
        ToolbarState state;
        state.problem = problem;
        state.options = {{u"source"_s, u"dictate"_s}};
        m_pill.show(state);
        m_pillEnd.start(kProblemTime);
    });
    m_pillEnd.setSingleShot(true);
    connect(&m_pillEnd, &QTimer::timeout, &m_pill, &RecordingToolbar::hide);
    connect(&m_pill, &RecordingToolbar::stopRequested, &m_dictation, &Dictation::finish);
    connect(&m_pill, &RecordingToolbar::cancelRequested, this, &Launcher::cancelDictation);
    connect(&m_companion, &Companion::keyPressed, this,
            [this](const QString& id, const QString& token) {
                if (id == u"dictate-finish" && m_dictation.state() == Dictation::State::Recording) {
                    m_dictationToken = token;
                    m_dictation.finish();
                } else if (id == u"dictate-cancel" &&
                           m_dictation.state() == Dictation::State::Recording) {
                    cancelDictation();
                }
            });
    countLocal();
}

void Launcher::cancelDictation() {
    m_dictation.cancel();
    m_companion.dictated({});
    m_pill.hide();
}

void Launcher::countLocal() {
    m_localTools.setCounts(m_textIndex.size(), static_cast<int>(m_dictations.entries().size()),
                           DictationHistory::statistics());
}

void Launcher::indexPictures() {
    QStringList paths = capturedPictures();
    for (const Clip& clip : m_history.clips()) {
        if (!clip.image.isEmpty()) {
            paths.append(clip.image);
        }
    }
    m_textIndex.setPictures(paths);
}

QList<PaletteItem> Launcher::missingProgramRows(const QStringList& programs) {
    QList<PaletteItem> result;
    for (const QString& program : programs) {
        const QString command = LocalTools::installCommand(program);
        PaletteItem missing =
            item({}, tr("%1 is not installed").arg(program), u"icon:info"_s,
                 {sources::copyAction(command.isEmpty() ? tr("Copy its name")
                                                        : tr("Copy the command that installs it"),
                                      command.isEmpty() ? program : command)});
        missing.subtitle = command.isEmpty() ? tr("Install it with your package manager") : command;
        result.append(missing);
    }
    return result;
}

void Launcher::showReading(const QString& title, const Reading& reading) {
    QList<PaletteItem> rows;
    if (!reading.text.isEmpty()) {
        PaletteItem text =
            item({}, tr("Copy the text"), u"icon:text"_s,
                 {sources::copyAction(tr("Copy the text"), reading.text),
                  {.title = tr("Show all of it"),
                   .icon = u"fullscreen"_s,
                   .run =
                       [this, title, text = reading.text] {
                           showText(title, text, tr("Enter copies, Esc closes."));
                           return QString();
                       },
                   .after = After::Stay},
                  sources::copyAction(tr("Copy it as one line"), reading.text.simplified())});
        sources::addUseIn(text.actions, u"text"_s, reading.text);
        text.subtitle = reading.text.simplified();
        text.kind = wordsText(reading.text);
        text.text = reading.text;
        rows.append(text);
    }
    for (const core::PictureCode& code : reading.codes) {
        // The link is shown, and opened only when the user chooses that.
        PaletteItem row = item({}, code.text.simplified(), u"icon:grid"_s,
                               {sources::copyAction(tr("Copy"), code.text)});
        row.kind = code.kind;
        row.text = code.text;
        if (const QUrl link = core::codeLink(code.text); link.isValid()) {
            row.icon = u"icon:link"_s;
            row.actions.append({.title = tr("Open the link"), .icon = u"play"_s, .run = [link] {
                                    return launch::open(link);
                                }});
        }
        rows.append(row);
    }
    if (!reading.problem.isEmpty()) {
        rows.append(item({}, reading.problem, u"icon:info"_s, {}));
    } else if (reading.isEmpty() && reading.missing.size() < 2) {
        rows.append(item({}, tr("Nothing to read was found in the picture."), u"icon:info"_s, {}));
    }
    rows.append(missingProgramRows(reading.missing));
    m_model.pushPage({.title = title,
                      .placeholder = tr("Search what was found"),
                      .items = [rows](const QString&) { return rows; }});
}

QString Launcher::readInPalette(const QString& path) {
    const int asked = ++m_asked;
    readPictureFile(path, this, [this, asked, path](const Reading& reading) {
        if (asked != m_asked || !m_palette.isVisible()) {
            return; // Something else was asked, or nobody looks any more.
        }
        if (reading.onlyText()) {
            launch::copy(reading.text);
            m_palette.setStatus(tr("Copied the text: %1.").arg(wordsText(reading.text)));
            return;
        }
        showReading(tr("Text in %1").arg(QFileInfo(path).fileName()), reading);
    });
    return tr("Reading the picture...");
}

PaletteAction Launcher::readAction(const QString& path) {
    return {.title = tr("Copy the text in it"),
            .icon = u"text"_s,
            .run = [this, path] { return readInPalette(path); },
            .after = After::Stay};
}

// Which style the settings have for the app that is in front.
void Launcher::findDictationStyle() {
    m_dictationStyle.clear();
    const QString styles = preferences::dictationStyles();
    if (preferences::dictationRewrite() == u"none" || styles.trimmed().isEmpty()) {
        return;
    }
    m_companion.survey(
        [this, styles](const QList<Companion::Window>& windows, const QList<Companion::Screen>&) {
            const auto front = std::ranges::find_if(
                windows, [](const Companion::Window& one) { return !isOwnApp(one.appId); });
            if (front != windows.end()) {
                m_dictationStyle = core::dictationStyle(styles, front->app, front->appId);
                findWebsiteStyle(front->appId);
            }
        });
}

// Off until the user chooses Light or Strong in the settings, which say where the text goes. What
// was said is used as it is when the model fails or takes too long (AI-150).
void Launcher::rewriteDictation(const QString& text,
                                const std::function<void(const QString&)>& done) {
    const QString level = preferences::dictationRewrite();
    if (level != u"light" && level != u"strong") {
        done(text);
        return;
    }
    const auto failed = [text, done](const QString& problem) {
        launch::notify(tr("The dictation was not rewritten"), problem);
        done(text);
    };
    const QString question =
        core::rewritingPrompt({.strong = level == u"strong",
                               .instructions = preferences::dictationInstructions().trimmed(),
                               .style = m_dictationStyle,
                               .words = core::vocabulary(preferences::dictationVocabulary())},
                              text);
    QObject* asked =
        m_ai.askOnce(question, preferences::dictationRewriteModel(),
                     [text, done, failed](const QString& answer, const QString& problem) {
                         if (problem.isEmpty()) {
                             done(core::rewritten(answer, text));
                         } else {
                             failed(problem);
                         }
                     });
    if (asked == nullptr) {
        failed(tr("AI answers are off, or its model is gone. See Dictation in the settings."));
        return;
    }
    m_rewriting = asked;
    constexpr auto kLongest = 45s;
    QTimer::singleShot(kLongest, asked, [asked, failed] {
        asked->deleteLater();
        asked->disconnect();
        failed(tr("The model took too long."));
    });
}

void Launcher::stopListening() {
    if (std::exchange(m_keysTaken, false)) {
        Companion::listening({});
    }
    if (!std::exchange(m_listens, false)) {
        return;
    }
    m_mediaPause.resume();
    m_mediaQuiet.restore();
    if (preferences::dictationSounds()) {
        playDictationSound(false);
    }
}

void Launcher::showWordsInApp() {
    // A Wayland message, and so what the app gets, holds 4000 bytes: the last words are enough.
    constexpr qsizetype kMost = 1000;
    QString text = m_dictation.liveText();
    if (!m_dictatesIntoApp || text.isEmpty() || text == m_dictatedText) {
        return;
    }
    m_dictatedText = text;
    if (text.size() > kMost) {
        text = u'…' + text.last(kMost - 1);
    }
    m_companion.dictated(text, [this](bool shows) {
        if (std::exchange(m_dictatedShows, shows) != shows) {
            showPill();
        }
    });
}

void Launcher::showPill() {
    if (m_dictation.state() != Dictation::State::Recording) {
        stopListening();
    }
    if (m_dictation.state() == Dictation::State::Idle) {
        if (!m_rewriting.isNull()) {
            m_rewriting->disconnect(); // Answered, or cancelled.
            m_rewriting->deleteLater();
            m_rewriting.clear();
        }
        return; // Whoever ended it hides the pill or shows a problem.
    }
    m_pillEnd.stop();
    const bool listens = m_dictation.state() == Dictation::State::Recording;
    if (listens && !m_keysTaken && preferences::dictationKeys() != u"none" &&
        Companion::isRunning()) {
        m_keysTaken = true;
        Companion::listening(preferences::dictationKeys());
    }
    showWordsInApp();
    ToolbarState state;
    state.recording = listens;
    state.starting = !listens;
    state.options = {{u"source"_s, u"dictate"_s},
                     {u"level"_s, m_dictation.level()},
                     {u"seconds"_s, m_dictation.seconds()},
                     {u"text"_s, m_dictatedShows ? QString() : m_dictation.liveText()},
                     // Whether Enter and Esc work; otherwise the pill always shows its buttons.
                     {u"keys"_s, m_keysTaken ? preferences::dictationKeys() : QString()}};
    m_pill.show(state);
}

void Launcher::dictate(const QString& activationToken, const Dictation::Use& use) {
    if (m_dictation.state() != Dictation::State::Idle) {
        m_dictationToken = activationToken;
        m_dictation.finish();
        return;
    }
    if (!preferences::extensionOn(u"dictation"_s)) {
        return;
    }
    if (const QString missing = Dictation::missing(); !missing.isEmpty()) {
        m_palette.show(activationToken);
        QList<PaletteItem> rows;
        if (missing != u"model") {
            rows = missingProgramRows({missing});
        }
        PaletteItem settings = item({}, tr("Open the settings of Dictation"), u"icon:sliders"_s,
                                    {{.title = tr("Open"), .icon = u"play"_s, .run = [this] {
                                          emit settingsWanted(u"dictation"_s);
                                          return QString();
                                      }}});
        settings.subtitle = missing == u"model" ? tr("To download a speech model first")
                                                : tr("What it needs, and the speech model");
        rows.append(settings);
        m_model.pushPage({.title = tr("Dictation is not ready yet"),
                          .placeholder = tr("Search"),
                          .items = [rows](const QString&) { return rows; }});
        return;
    }
    m_dictationToken = activationToken;
    findDictationStyle();
    m_listens = true;
    m_dictatesIntoApp = !use && preferences::dictationOutput() == u"type" && Companion::isRunning();
    m_dictatedText.clear();
    m_dictatedShows = false;
    if (preferences::dictationSounds()) {
        playDictationSound(true);
    }
    if (preferences::dictationLowerMedia()) {
        m_mediaQuiet.lower();
    } else if (preferences::dictationPauseMedia()) {
        m_mediaPause.pause();
    }
    m_dictation.start([this, use](const QString& text) {
        m_pill.hide();
        m_dictations.add(text, m_dictation.spokenSeconds());
        countLocal();
        if (use) {
            use(text);
        } else if (preferences::dictationOutput() == u"type" && Companion::isRunning()) {
            // Into the app that had the keyboard when the shortcut was pressed (ADR 0022).
            m_companion.type(text, [this, text] { showDictated(text); });
        } else {
            showDictated(text);
        }
    });
}

// GNOME takes nothing for the clipboard from a program without the keyboard, so the text comes up
// in the palette, where Enter copies it.
void Launcher::showDictated(const QString& text) {
    m_palette.show(std::exchange(m_dictationToken, {}));
    showText(tr("Dictated text"), text, tr("Enter copies, Esc closes."));
}

QList<PaletteItem> Launcher::dictationRows() {
    QList<PaletteItem> result;
    const QDateTime now = QDateTime::currentDateTime();
    const auto factOf = [](const QString& label, const QString& value) {
        return QVariantMap{{u"label"_s, label}, {u"value"_s, value}};
    };
    for (const DictationHistory::Entry& entry : m_dictations.entries()) {
        PaletteItem row =
            item({}, entry.text.simplified(), u"icon:microphone"_s,
                 {{.title = tr("Paste into the app you came from"),
                   .icon = u"text"_s,
                   .run =
                       [this, text = entry.text] {
                           typeAnswer(text);
                           return QString();
                       }},
                  sources::copyAction(tr("Copy"), entry.text),
                  {.title = tr("Show all of it"),
                   .icon = u"fullscreen"_s,
                   .run =
                       [this, text = entry.text] {
                           showText(tr("Dictated text"), text, tr("Enter copies, Esc closes."));
                           return QString();
                       },
                   .after = After::Stay},
                  {.title = tr("Delete"),
                   .icon = u"trash"_s,
                   .run =
                       [this, entry] {
                           m_dictations.remove(entry);
                           countLocal();
                           m_model.refresh();
                           return QString();
                       },
                   .after = After::Stay}});
        sources::addUseIn(row.actions, u"text"_s, entry.text);
        row.kind = agoText(entry.when, now);
        row.section = dayGroup(entry.when, now);
        row.text = entry.text;
        row.facts = {factOf(tr("Created"), QLocale().toString(entry.when, QLocale::ShortFormat))};
        if (entry.seconds > 0) {
            row.facts.append(factOf(tr("Duration"), tr("%1 s").arg(entry.seconds)));
        }
        row.facts.append(factOf(tr("Length"), wordsText(entry.text)));
        result.append(row);
    }
    if (result.isEmpty()) {
        result.append(item({}, tr("Nothing was dictated yet."), u"icon:info"_s, {}));
    } else if (preferences::dictationHistory()) {
        result.append(item({}, tr("Delete all dictations"), u"icon:trash"_s,
                           {{.title = tr("Delete"),
                             .icon = u"trash"_s,
                             .run =
                                 [this] {
                                     m_dictations.clear();
                                     countLocal();
                                     return QString();
                                 },
                             .after = After::Confirm}}));
    }
    return result;
}

QList<PaletteItem> Launcher::dictationCommands() {
    const auto command = [](const QString& id, const QString& title, const QString& icon,
                            const QString& keywords, const std::function<QString()>& run) {
        PaletteItem result = item(id, title, u"icon:"_s + icon,
                                  {{.title = tr("Run"), .icon = u"play"_s, .run = run}});
        result.keywords = {keywords};
        return result;
    };
    QList<PaletteItem> result;
    result << command(u"palette.dictate"_s, tr("Dictate, or finish dictating"), u"microphone"_s,
                      u"speech to text voice typing whisper microphone transcribe start stop"_s,
                      [this] {
                          dictate({});
                          return QString();
                      });
    result << command(u"palette.dictate-note"_s, tr("Dictate a note"), u"pen"_s,
                      u"speech voice memo write down"_s, [this] {
                          dictate({}, [this](const QString& text) {
                              const QString problem = writeNote(text);
                              launch::notify(problem.isEmpty() ? tr("Added to your notes")
                                                               : tr("Not written down"),
                                             problem);
                          });
                          return QString();
                      });
    if (m_ai.available()) {
        result << command(u"palette.dictate-ai"_s,
                          tr("Dictate a question to %1").arg(m_ai.nameOf({})), u"microphone"_s,
                          u"speech voice ask ai chat"_s, [this] {
                              dictate({}, [this](const QString& text) {
                                  m_palette.show(std::exchange(m_dictationToken, {}));
                                  m_palette.showAnswer(m_ai.ask({}, text, {}, false), u"show"_s);
                              });
                              return QString();
                          });
        result.last().subtitle = m_ai.whereOf(QString());
    }
    const auto addWord = [this](const QString& typed) {
        const QString word = typed.simplified();
        const QStringList words = core::vocabulary(preferences::dictationVocabulary());
        if (word.isEmpty() || words.contains(word)) {
            return word.isEmpty() ? tr("Type a word or a name.") : tr("It is there already.");
        }
        setPreference(u"dictationVocabulary"_s, (words + QStringList{word}).join(u'\n'));
        return tr("Dictation knows “%1” now.").arg(word);
    };
    if (!m_dictations.entries().isEmpty()) {
        result << command(u"palette.dictate-copy"_s, tr("Copy the last dictation"), u"duplicate"_s,
                          u"speech voice again"_s, [this] {
                              if (!m_dictations.entries().isEmpty()) {
                                  launch::copy(m_dictations.entries().constFirst().text);
                              }
                              return QString();
                          });
    }
    PaletteItem word =
        command(u"palette.dictate-word"_s, tr("Add a word to dictation"), u"plus"_s,
                u"vocabulary dictionary name spelling speech"_s, [this, addWord] {
                    ask(tr("Add a word to dictation"), tr("Spelled as you want it"), addWord);
                    return QString();
                });
    word.actions.first().after = After::Stay;
    word.fields = {{.name = tr("Word")}};
    word.runFields = [addWord](const QStringList& values) { return addWord(values.value(0)); };
    result << word;
    if (m_dictation.state() != Dictation::State::Idle) {
        result << command(u"palette.dictate-cancel"_s, tr("Cancel dictating"), u"close"_s,
                          u"speech voice stop discard"_s, [this] {
                              cancelDictation();
                              return QString();
                          });
    }
    result << pageCommand(u"dictations"_s, u"microphone"_s,
                          {u"speech voice transcription last history"_s},
                          {.title = tr("Past dictations"),
                           .placeholder = tr("Search what you dictated"),
                           .items = [this](const QString&) { return dictationRows(); },
                           .preview = true});
    return result;
}

} // namespace daylayer::app
