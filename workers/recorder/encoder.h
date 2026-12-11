// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "options.h"
#include "streams.h"

#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

struct AVCodecContext;
struct AVFormatContext;
struct AVFrame;
struct AVStream;
struct SwsContext;

namespace daylayer::recorder {

// Owns the FFmpeg side: encoders, the scaler and the MP4 file.
class Encoder {
public:
    explicit Encoder(const Options& options) : m_options(options) {}
    ~Encoder();
    Encoder(const Encoder&) = delete;
    Encoder& operator=(const Encoder&) = delete;
    Encoder(Encoder&&) = delete;
    Encoder& operator=(Encoder&&) = delete;

    // `first` has the size and format of all pictures; null for a recording of sound only.
    bool open(const Picture* first);
    // `place` is in microseconds from the start, and increases from call to call.
    bool addPicture(const Picture& picture, std::int64_t place);
    // kSoundBlock stereo samples, for one of Options::soundTracks().
    bool addSound(std::size_t track, std::span<const float> samples);
    bool finish();
    // The size of the video's pictures, after open().
    [[nodiscard]] std::pair<int, int> pictureSize() const;

    static constexpr std::size_t kSoundBlock = 1024; // Samples in one AAC packet.

private:
    bool openPictures();
    bool openPictureCodec(const std::string& name, AVPixelFormat format);
    bool openSound(const char* name);
    bool drain(AVCodecContext* codec, const AVStream* stream);

    const Options& m_options;
    AVFormatContext* m_file = nullptr;
    bool m_headerWritten = false;

    AVCodecContext* m_pictures = nullptr;
    AVStream* m_pictureStream = nullptr;
    SwsContext* m_scaler = nullptr;
    AVFrame* m_scaled = nullptr;
    int m_width = 0; // Of the pictures that come in.
    int m_height = 0;
    AVPixelFormat m_format = AV_PIX_FMT_NONE;

    struct SoundTrack {
        AVCodecContext* codec = nullptr;
        AVStream* stream = nullptr;
        AVFrame* frame = nullptr;
        std::int64_t place = 0;
    };
    std::vector<SoundTrack> m_sound;
};

// Turns pictures of any kind into ones of a given size and format.
class Converter {
public:
    Converter() = default;
    ~Converter();
    Converter(const Converter&) = delete;
    Converter& operator=(const Converter&) = delete;
    Converter(Converter&&) = delete;
    Converter& operator=(Converter&&) = delete;

    // Cuts off what does not have the target's shape. A target with no size gets the size of
    // `in`, made even.
    bool convert(const Picture& in, Picture& out);

private:
    bool decode(const Picture& in);

    AVCodecContext* m_jpeg = nullptr;
    AVFrame* m_frame = nullptr;
    SwsContext* m_scaler = nullptr;
};

} // namespace daylayer::recorder
