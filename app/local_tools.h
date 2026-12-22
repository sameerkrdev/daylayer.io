// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQmlIntegration>

class QJSEngine;
class QQmlEngine;

namespace daylayer::app {

// What the settings pages of "Text from pictures" and "Dictation" need from the launcher and about
// the optional programs. The launcher owns the only one.
class LocalTools : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // The languages Tesseract has: [{value: "deu", label: "German"}]; see refresh().
    Q_PROPERTY(QVariantList textLanguages READ textLanguages NOTIFY changed)
    // The languages to dictate in, the same way with Whisper's codes.
    Q_PROPERTY(QVariantList speechLanguages READ speechLanguages CONSTANT)
    // Pictures whose text is known, and dictations in the history.
    Q_PROPERTY(int picturesRead READ picturesRead NOTIFY changed)
    Q_PROPERTY(int dictations READ dictations NOTIFY changed)
    Q_PROPERTY(QString dictationStatistics READ dictationStatistics NOTIFY changed)

public:
    explicit LocalTools(QObject* parent);
    static LocalTools* create(QQmlEngine* engine, QJSEngine* scripts);

    [[nodiscard]] QVariantList textLanguages() const { return m_textLanguages; }
    [[nodiscard]] static QVariantList speechLanguages();
    [[nodiscard]] int picturesRead() const { return m_picturesRead; }
    [[nodiscard]] int dictations() const { return m_dictations; }
    [[nodiscard]] QString dictationStatistics() const { return m_dictationStatistics; }
    void setCounts(int picturesRead, int dictations, const QString& dictationStatistics);

    // Whether the program is installed.
    [[nodiscard]] Q_INVOKABLE static bool has(const QString& program);
    // The command that installs it, to show and copy; empty when that is not known here.
    [[nodiscard]] Q_INVOKABLE static QString installCommand(const QString& program);
    Q_INVOKABLE static void copy(const QString& text);
    // Looks for Tesseract's languages.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void forgetPictures() { emit forgetPicturesWanted(); }
    Q_INVOKABLE void forgetDictations() { emit forgetDictationsWanted(); }
    // Reads the pictures now, after the user turned the index on.
    Q_INVOKABLE void readPictures() { emit readPicturesWanted(); }

    // Starts dictating for the practice field, or finishes it; practised() follows.
    Q_INVOKABLE void practise() { emit practiceWanted(); }

signals:
    void changed();
    void practiceWanted();
    void practised(const QString& text);
    void forgetPicturesWanted();
    void forgetDictationsWanted();
    void readPicturesWanted();

private:
    QVariantList m_textLanguages;
    int m_picturesRead = 0;
    int m_dictations = 0;
    QString m_dictationStatistics;
};

} // namespace daylayer::app
