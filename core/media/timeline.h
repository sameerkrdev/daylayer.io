// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QSize>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// The video editor's project (REC-012 to REC-018, REC-027). Times are in seconds. Nothing in it
// changes the user's files: FFmpeg makes the preview and the finished video from the same graph.
struct VideoClip {
    QString file;
    bool image = false;
    bool sound = false; // The file has some.
    double from = 0;    // In the file.
    double to = 0;
    double whole = 0; // How long the file is; 0 if it has no end, as a picture.
    double speed = 1;
    double volume = 1;
    double brightness = 0; // -1 to 1.
    double contrast = 1;   // 0 to 2.
    double saturation = 1; // 0 to 3.
    bool fill = false;     // Cut to fill the picture, instead of bars at the sides.
    QString transition;    // To the next clip, as FFmpeg's xfade calls it; empty for a cut.
    double transitionLength = 0;

    [[nodiscard]] double length() const { return (to - from) / speed; }
};
struct VideoText {
    QString text;
    double from = 0;
    double to = 0;
    double x = 0.5; // Its middle, as a part of the picture.
    double y = 0.85;
    double size = 0.07; // Of the picture's height.
    QString color = QStringLiteral("#ffffff");
    bool box = false; // A dark box behind it.
    int track = 0;    // Higher ones are over the others.
};
// A picture or a video over the video. Of a clip it has all but the transition.
struct VideoPicture : VideoClip {
    double at = 0; // In the video.
    double x = 0.5;
    double y = 0.5;
    double width = 0.3; // Of the picture's width.
    int track = 0;
};
struct VideoMusic {
    QString file;
    double at = 0;   // In the video.
    double from = 0; // In the file.
    double to = 0;
    double whole = 0;
    double volume = 0.5;
    double fade = 0; // At both ends.
    int track = 0;
};
struct VideoProject {
    QSize size{1920, 1080};
    int fps = 30;
    QString background = QStringLiteral("#000000"); // Beside clips of another shape.
    QList<VideoClip> clips;
    QList<VideoText> texts;
    QList<VideoPicture> pictures;
    QList<VideoMusic> music;
    // How many tracks there are, also empty ones. The clips have only one.
    int textTracks = 1;
    int pictureTracks = 1;
    int musicTracks = 1;

    // How long the transition after clip `index` really is: no longer than half of either clip.
    [[nodiscard]] double transitionAfter(qsizetype index) const;
    [[nodiscard]] double start(qsizetype index) const; // Of a clip in the video.
    [[nodiscard]] double length() const;
    // Before which clip something dropped at `at` belongs.
    [[nodiscard]] qsizetype clipPlace(double at) const;
};

// Reads a project of the window or of a file; what is not possible is put right or left out.
[[nodiscard]] VideoProject videoProject(const QJsonObject& json);
[[nodiscard]] QJsonObject projectJson(const VideoProject& project);

// Cuts the clip that is shown at `at` in two; false if nothing is there or a part were too short.
bool splitClip(VideoProject& project, double at);
// The same for one text, picture or sound; `kind` is as in the JSON: "texts", "pictures", "music".
bool splitItem(VideoProject& project, const QString& kind, qsizetype index, double at);
// Moves an item up to the first track where it covers no other, and adds that track if needed.
void settle(VideoProject& project, const QString& kind, qsizetype index);
// Takes a track away with all that is on it. The last one stays, but empty.
void removeTrack(VideoProject& project, const QString& kind, int track);
// Takes a clip out of the row and puts it over the video, and the other way round.
void liftClip(VideoProject& project, qsizetype index, double at, int track);
void lowerPicture(VideoProject& project, qsizetype index, qsizetype place);
// The loudest of each `each` samples of 16 bits, from 0 to 255: the waves on the timeline.
[[nodiscard]] QByteArray soundPeaks(const QByteArray& samples, qsizetype each);
// The lines of an SRT or WebVTT file.
[[nodiscard]] QList<VideoText> subtitleTexts(const QString& file);

// The rest of the project from `at` on, so that a preview need not work through what is before.
[[nodiscard]] VideoProject startingAt(const VideoProject& project, double at);
// Only what is in the picture at `at`, without sound, so that one picture is quick to draw.
[[nodiscard]] VideoProject onePictureAt(const VideoProject& project, double at);

// The inputs and the filter graph, with the outputs [v] and [a]. `textFiles` has a file with the
// text of each of project.texts: so no text has to be escaped.
[[nodiscard]] QStringList videoGraph(const VideoProject& project, const QStringList& textFiles);

} // namespace daylayer::core
