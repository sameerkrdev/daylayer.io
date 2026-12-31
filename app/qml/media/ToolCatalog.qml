// SPDX-License-Identifier: GPL-3.0-or-later
// The media tools as people see them: groups, names, a few words for the list and a sentence about each, and its options. The ids and the
// options' values are those of core/media/tools.h.
import QtQuick

QtObject {
    id: catalog

    readonly property var groups: [
        {
            name: qsTr("Video"),
            ids: ["compress", "to-video", "to-gif", "trim", "merge", "crop", "resize", "rotate", "speed", "thumbnail", "get-subtitles"]
        },
        {
            name: qsTr("Sound"),
            ids: ["to-sound", "clean-sound", "mute"]
        },
        {
            name: qsTr("Pictures"),
            ids: ["image", "image-pdf"]
        },
        {
            name: qsTr("PDF"),
            ids: ["pdf-merge", "pdf-split", "pdf-compress", "pdf-images", "pdf-text"]
        }
    ]
    readonly property var all: ({
            "compress": tool("layers", "#30B158", qsTr("Make smaller"), qsTr("By quality, or under a size"), qsTr("A smaller MP4, by quality or by a size to stay under."), qsTr("Make smaller"), [pick("quality", qsTr("Quality"), "middle", [["small", qsTr("Smallest")], ["middle", qsTr("Medium")], ["good", qsTr("Good")]]), pick("height", qsTr("At most"), "0", [["0", qsTr("As it is")], ["1080", "1080p"], ["720", "720p"], ["480", "480p"]]), pick("megabytes", qsTr("Stay under"), "0", [["0", qsTr("Any size")], ["8", "8 MB"], ["10", "10 MB"], ["25", "25 MB"], ["50", "50 MB"], ["100", "100 MB"]])]),
            "to-video": tool("film", "#5E5CE6", qsTr("Convert video"), qsTr("MP4, WebM or MKV"), qsTr("To MP4, WebM or MKV."), qsTr("Convert"), [pick("format", qsTr("Format"), "mp4", [["mp4", "MP4"], ["webm", "WebM"], ["mkv", "MKV"]])]),
            "to-gif": tool("image", "#FF9F0A", qsTr("Video to GIF"), qsTr("For a few seconds"), qsTr("Best for a few seconds; trim it first."), qsTr("Make a GIF"), [pick("width", qsTr("Width"), "640", [["320", "320"], ["480", "480"], ["640", "640"], ["960", "960"]]), pick("fps", qsTr("Pictures a second"), "12", [["8", "8"], ["12", "12"], ["20", "20"], ["30", "30"]])]),
            "trim": tool("scissors", "#0A84FF", qsTr("Trim"), qsTr("Keep one part"), qsTr("Keep one part of a video or a sound."), qsTr("Trim"), [
                {
                    key: "start",
                    label: qsTr("From, such as 0:05"),
                    start: "0:00"
                },
                {
                    key: "end",
                    label: qsTr("To; empty for the end"),
                    start: ""
                }
            ]),
            "merge": tool("plus", "#AF52DE", qsTr("Join videos"), qsTr("One after the other"), qsTr("One after the other, in the order of the list. All get the size of the first."), qsTr("Join"), []),
            "crop": tool("select", "#32ADE6", qsTr("Crop"), qsTr("9:16, 1:1, 4:5 and more"), qsTr("Cut a video to another shape."), qsTr("Crop"), [pick("shape", qsTr("Shape"), "9:16", [["9:16", "9:16"], ["1:1", "1:1"], ["4:5", "4:5"], ["4:3", "4:3"], ["16:9", "16:9"], ["21:9", "21:9"]]), pick("part", qsTr("Keep"), "middle", [["start", qsTr("Left or top")], ["middle", qsTr("Middle")], ["end", qsTr("Right or bottom")]])]),
            "resize": tool("fullscreen", "#30B158", qsTr("Resize"), qsTr("2160p down to 360p"), qsTr("Another height; the width follows."), qsTr("Resize"), [pick("height", qsTr("Height"), "720", [["2160", "2160"], ["1440", "1440"], ["1080", "1080"], ["720", "720"], ["480", "480"], ["360", "360"]])]),
            "rotate": tool("redo", "#FF9F0A", qsTr("Rotate and mirror"), qsTr("Turn it the right way"), qsTr("Turn a video that lies on its side."), qsTr("Rotate"), [pick("turn", qsTr("Turn"), "right", [["right", qsTr("Right")], ["left", qsTr("Left")], ["around", qsTr("Around")], ["mirror", qsTr("Mirror")]])]),
            "speed": tool("timer", "#FF453A", qsTr("Change speed"), qsTr("0.25× to 4×"), qsTr("Faster or slower; voices keep their pitch."), qsTr("Change speed"), [pick("speed", qsTr("Speed"), "2", [["0.25", "0.25×"], ["0.5", "0.5×"], ["0.75", "0.75×"], ["1.25", "1.25×"], ["1.5", "1.5×"], ["2", "2×"], ["4", "4×"]])]),
            "thumbnail": tool("camera", "#A2845E", qsTr("Save a picture"), qsTr("One frame, as PNG"), qsTr("One picture out of a video, as PNG."), qsTr("Save the picture"), [
                {
                    key: "at",
                    label: qsTr("When, such as 1:30"),
                    start: "0:00"
                }
            ]),
            "get-subtitles": tool("text", "#8E8E93", qsTr("Take out subtitles"), qsTr("As an SRT file"), qsTr("The first subtitles inside a video, as an SRT file."), qsTr("Take them out"), []),
            "to-sound": tool("sound", "#FF375F", qsTr("Convert sound"), qsTr("MP3, M4A, Opus, FLAC"), qsTr("A sound file, or the sound of a video."), qsTr("Convert"), [pick("format", qsTr("Format"), "mp3", [["mp3", "MP3"], ["m4a", "M4A"], ["opus", "Opus"], ["flac", "FLAC"], ["wav", "WAV"]])]),
            "clean-sound": tool("microphone", "#30B158", qsTr("Clean up sound"), qsTr("Less hiss, even loudness"), qsTr("Less hiss and rumble, and an even loudness."), qsTr("Clean up"), []),
            "mute": tool("soundOff", "#8E8E93", qsTr("Remove the sound"), qsTr("The same video, silent"), qsTr("The same video, silent. Nothing else changes."), qsTr("Remove the sound"), []),
            "image": tool("image", "#0A84FF", qsTr("Convert and resize"), qsTr("PNG, JPEG, WebP, AVIF"), qsTr("To another format, size or direction, many at once. HEIC, AVIF, JPEG XL and SVG can be read too. The new picture has no camera or place data."), qsTr("Convert"), [pick("format", qsTr("Format"), "png", [["png", "PNG"], ["jpg", "JPEG"], ["webp", "WebP"], ["avif", "AVIF"], ["jxl", "JPEG XL"], ["tiff", "TIFF"], ["bmp", "BMP"], ["gif", "GIF"], ["ico", "ICO"]]), pick("longest", qsTr("Longest side"), "0", [["0", qsTr("As it is")], ["3840", "3840"], ["1920", "1920"], ["1280", "1280"], ["800", "800"], ["256", "256"]]), pick("quality", qsTr("Quality (JPEG, WebP, AVIF, JPEG XL)"), "85", [["60", qsTr("Small")], ["85", qsTr("Middle")], ["95", qsTr("Good")]]),
                {
                    key: "kilobytes",
                    label: qsTr("At most, in KB; empty for any size"),
                    start: ""
                },
                pick("behind", qsTr("Behind see-through parts"), "keep", [["keep", qsTr("Keep")], ["white", qsTr("White")], ["black", qsTr("Black")]]), pick("turn", qsTr("Turn"), "0", [["0", qsTr("No")], ["90", qsTr("Right")], ["270", qsTr("Left")], ["180", qsTr("Around")]]),
                {
                    key: "mirror",
                    label: qsTr("Mirror"),
                    start: false
                },
                {
                    key: "grey",
                    label: qsTr("Black and white"),
                    start: false
                }
            ]),
            "image-pdf": tool("note", "#FF453A", qsTr("Pictures to PDF"), qsTr("A page for each"), qsTr("One page for each picture, in the order of the list."), qsTr("Make a PDF"), []),
            "pdf-merge": tool("plus", "#FF453A", qsTr("Join PDFs"), qsTr("In your order"), qsTr("One after the other, in the order of the list."), qsTr("Join"), []),
            "pdf-split": tool("grid", "#FF9F0A", qsTr("Split a PDF"), qsTr("A file for each page"), qsTr("Each page as a file of its own, in a new folder."), qsTr("Split"), []),
            "pdf-compress": tool("layers", "#30B158", qsTr("Make a PDF smaller"), qsTr("Smaller pictures inside"), qsTr("By making its pictures smaller. A PDF of text may not shrink."), qsTr("Make smaller"), [pick("quality", qsTr("Quality"), "middle", [["small", qsTr("Smallest")], ["middle", qsTr("Medium")], ["good", qsTr("Good")]])]),
            "pdf-images": tool("image", "#5E5CE6", qsTr("PDF to pictures"), qsTr("PNG or JPEG pages"), qsTr("Each page as a picture, in a new folder."), qsTr("Convert"), [pick("format", qsTr("Format"), "png", [["png", "PNG"], ["jpg", "JPEG"]])]),
            "pdf-text": tool("text", "#8E8E93", qsTr("PDF to text"), qsTr("The text in it"), qsTr("The text in it. Scanned pages have none."), qsTr("Convert"), [])
        })

    function tool(icon: string, tint: string, name: string, brief: string, about: string, action: string, options: var): var {
        return {
            icon: icon,
            tint: tint,
            name: name,
            brief: brief,
            about: about,
            action: action,
            options: options
        };
    }
    function pick(key: string, label: string, start: string, choices: var): var {
        return {
            key: key,
            label: label,
            start: start,
            choices: choices.map(choice => ({
                        value: choice[0],
                        label: choice[1]
                    }))
        };
    }
}
