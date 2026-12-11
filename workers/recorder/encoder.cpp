// SPDX-License-Identifier: GPL-3.0-or-later
#include "encoder.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <array>
#include <cstdio>

namespace daylayer::recorder {

namespace {

constexpr int kBytesPerPixel = 4;
constexpr int kKeyframeSeconds = 2;
constexpr int kSoundBitRate = 192000;
constexpr int kH264Scale = 51; // The highest quantizer of H.264 and HEVC.
constexpr int kAv1NvencScale = 255;
constexpr int kSvtAv1Scale = 63;

// The encoders of a codec: the graphics card's, and the processor's.
std::pair<const char*, const char*> encodersOf(const std::string& codec) {
    if (codec == "hevc") {
        return {"hevc_nvenc", "libx265"};
    }
    if (codec == "av1") {
        return {"av1_nvenc", "libsvtav1"};
    }
    return {"h264_nvenc", "libx264"};
}

void setQuality(AVCodecContext* context, const std::string& name, int quality) {
    void* codec = context->priv_data;
    if (name.ends_with("_nvenc")) {
        av_opt_set(codec, "preset", "p4", 0);
        av_opt_set(codec, "rc", "constqp", 0);
        av_opt_set_int(codec, "qp",
                       name == "av1_nvenc" ? quality * kAv1NvencScale / kH264Scale : quality, 0);
    } else if (name == "libsvtav1") {
        av_opt_set(codec, "preset", "12", 0);
        av_opt_set_int(codec, "crf", quality * kSvtAv1Scale / kH264Scale, 0);
    } else {
        // zerolatency drops the lookahead that made software x264 use over 1 GiB (M0).
        av_opt_set(codec, "preset", name == "libx265" ? "ultrafast" : "veryfast", 0);
        av_opt_set(codec, "tune", "zerolatency", 0);
        av_opt_set(codec, "x265-params", "log-level=error", 0);
        av_opt_set_int(codec, "crf", quality, 0);
    }
}

} // namespace

Encoder::~Encoder() {
    sws_freeContext(m_scaler);
    av_frame_free(&m_scaled);
    avcodec_free_context(&m_pictures);
    for (SoundTrack& track : m_sound) {
        av_frame_free(&track.frame);
        avcodec_free_context(&track.codec);
    }
    if (m_file != nullptr) {
        avio_closep(&m_file->pb);
    }
    avformat_free_context(m_file);
}

bool Encoder::open(const Picture* first) {
    const char* path = m_options.output.c_str();
    if (avformat_alloc_output_context2(&m_file, nullptr, "mp4", path) < 0) {
        return false;
    }
    if (first != nullptr) {
        m_width = first->width;
        m_height = first->height;
        m_format = first->format;
        if (!openPictures()) {
            return false;
        }
    }
    // Players play the first one; video editors see all.
    constexpr std::array kTracks{"All sound", "Microphone", "Computer sound"};
    for (std::size_t i = 0; m_options.hasSound() && i < m_options.soundTracks(); ++i) {
        if (!openSound(kTracks.at(i))) {
            std::fprintf(stderr, "daylayer-recorder: no sound encoder could be opened\n");
            return false;
        }
    }
    if (avio_open(&m_file->pb, path, AVIO_FLAG_WRITE) < 0) {
        std::fprintf(stderr, "daylayer-recorder: cannot write %s\n", path);
        return false;
    }
    m_file->flush_packets = 1; // To the disk, not only to this process's buffer.
    // Fragmented MP4: a crash or kill still leaves a playable file up to the last fragment.
    AVDictionary* options = nullptr; // NOLINT(misc-const-correctness): FFmpeg fills it.
    av_dict_set(&options, "movflags", "frag_keyframe+empty_moov+default_base_moof", 0);
    // Sound has no keyframes, and neither has a picture that hardly changes.
    av_dict_set_int(&options, "frag_duration", std::int64_t{kKeyframeSeconds} * AV_TIME_BASE, 0);
    const int result = avformat_write_header(m_file, &options);
    av_dict_free(&options);
    m_headerWritten = result >= 0;
    return m_headerWritten;
}

bool Encoder::openPictures() {
    const auto [card, processor] = encodersOf(m_options.codec);
    if ((m_options.softwareOnly || !openPictureCodec(card, m_format)) &&
        !openPictureCodec(processor, AV_PIX_FMT_YUV420P)) {
        std::fprintf(stderr, "daylayer-recorder: no %s encoder could be opened\n",
                     m_options.codec.c_str());
        return false;
    }
    m_pictureStream = avformat_new_stream(m_file, nullptr);
    if (m_pictureStream == nullptr ||
        avcodec_parameters_from_context(m_pictureStream->codecpar, m_pictures) < 0) {
        return false;
    }
    m_pictureStream->time_base = m_pictures->time_base;
    if (m_options.codec == "hevc") {
        m_pictureStream->codecpar->codec_tag = MKTAG('h', 'v', 'c', '1'); // Apple wants it.
    }
    return true;
}

bool Encoder::openPictureCodec(const std::string& name, AVPixelFormat format) {
    const AVCodec* codec = avcodec_find_encoder_by_name(name.c_str());
    if (codec == nullptr) {
        return false;
    }
    int width = m_width;
    int height = m_height;
    if (m_options.maxHeight > 0 && height > m_options.maxHeight) {
        width = static_cast<int>(std::int64_t{width} * m_options.maxHeight / height);
        height = m_options.maxHeight;
    }
    width = std::max(2, width - (width % 2)); // 4:2:0 needs even sizes.
    height = std::max(2, height - (height % 2));
    AVCodecContext* context = avcodec_alloc_context3(codec);
    context->width = width;
    context->height = height;
    context->pix_fmt = format;
    context->time_base = {.num = 1, .den = AV_TIME_BASE}; // Pictures arrive irregularly.
    context->framerate = {.num = m_options.fps, .den = 1};
    context->gop_size = m_options.fps * kKeyframeSeconds;
    context->max_b_frames = 0;
    context->flags |= AV_CODEC_FLAG_GLOBAL_HEADER; // MP4 keeps parameter sets in its header.
    setQuality(context, name, m_options.quality);
    if (avcodec_open2(context, codec, nullptr) < 0) {
        avcodec_free_context(&context);
        return false;
    }
    m_pictures = context;
    if (format != m_format || width != m_width || height != m_height) {
        m_scaler = sws_getContext(m_width, m_height, m_format, width, height, format, SWS_BILINEAR,
                                  nullptr, nullptr, nullptr);
        m_scaled = av_frame_alloc();
        m_scaled->format = format;
        m_scaled->width = width;
        m_scaled->height = height;
        return m_scaler != nullptr && av_frame_get_buffer(m_scaled, 0) >= 0;
    }
    return true;
}

bool Encoder::openSound(const char* name) {
    const AVCodec* codec = avcodec_find_encoder(AV_CODEC_ID_AAC);
    if (codec == nullptr) {
        return false;
    }
    SoundTrack& track = m_sound.emplace_back();
    track.codec = avcodec_alloc_context3(codec);
    track.codec->sample_fmt = AV_SAMPLE_FMT_FLTP;
    track.codec->sample_rate = core::AudioMixer::kRate;
    track.codec->bit_rate = kSoundBitRate;
    track.codec->time_base = {.num = 1, .den = core::AudioMixer::kRate};
    av_channel_layout_default(&track.codec->ch_layout, core::AudioMixer::kChannels);
    track.codec->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    if (avcodec_open2(track.codec, codec, nullptr) < 0) {
        return false;
    }
    track.stream = avformat_new_stream(m_file, nullptr);
    if (track.stream == nullptr ||
        avcodec_parameters_from_context(track.stream->codecpar, track.codec) < 0) {
        return false;
    }
    track.stream->time_base = track.codec->time_base;
    track.stream->disposition = m_sound.size() == 1 ? AV_DISPOSITION_DEFAULT : 0;
    av_dict_set(&track.stream->metadata, "handler_name", name, 0);
    track.frame = av_frame_alloc();
    track.frame->format = track.codec->sample_fmt;
    track.frame->sample_rate = track.codec->sample_rate;
    track.frame->nb_samples = kSoundBlock;
    av_channel_layout_copy(&track.frame->ch_layout, &track.codec->ch_layout);
    return av_frame_get_buffer(track.frame, 0) >= 0;
}

bool Encoder::addPicture(const Picture& picture, std::int64_t place) {
    AVFrame* input = av_frame_alloc();
    input->format = picture.format;
    input->width = picture.width;
    input->height = picture.height;
    // FFmpeg only reads it: it copies frames that it does not own.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
    input->data[0] = const_cast<std::uint8_t*>(picture.bytes.data());
    input->linesize[0] = picture.width * kBytesPerPixel;
    AVFrame* send = input;
    bool ok = true;
    if (m_scaler != nullptr) {
        ok = av_frame_make_writable(m_scaled) >= 0;
        if (ok) {
            sws_scale(m_scaler, input->data, input->linesize, 0, picture.height, m_scaled->data,
                      m_scaled->linesize);
            send = m_scaled;
        }
    }
    send->pts = place;
    ok = ok && avcodec_send_frame(m_pictures, send) >= 0;
    av_frame_free(&input);
    return ok && drain(m_pictures, m_pictureStream);
}

bool Encoder::addSound(std::size_t track, std::span<const float> samples) {
    SoundTrack& to = m_sound.at(track);
    if (av_frame_make_writable(to.frame) < 0) {
        return false;
    }
    constexpr std::size_t kChannels = core::AudioMixer::kChannels;
    for (std::size_t channel = 0; channel < kChannels; ++channel) {
        auto* out = reinterpret_cast<float*>(std::span(to.frame->data)[channel]);
        for (std::size_t i = 0; i < kSoundBlock; ++i) {
            out[i] = samples[(i * kChannels) + channel];
        }
    }
    to.frame->pts = to.place;
    to.place += to.frame->nb_samples;
    return avcodec_send_frame(to.codec, to.frame) >= 0 && drain(to.codec, to.stream);
}

bool Encoder::finish() {
    if (!m_headerWritten) {
        return false;
    }
    bool ok = true;
    if (m_pictures != nullptr) {
        avcodec_send_frame(m_pictures, nullptr);
        ok = drain(m_pictures, m_pictureStream);
    }
    for (const SoundTrack& track : m_sound) {
        avcodec_send_frame(track.codec, nullptr);
        ok = drain(track.codec, track.stream) && ok;
    }
    return av_write_trailer(m_file) >= 0 && ok;
}

bool Encoder::drain(AVCodecContext* codec, const AVStream* stream) {
    AVPacket* packet = av_packet_alloc();
    bool ok = true;
    while (ok) {
        const int result = avcodec_receive_packet(codec, packet);
        if (result == AVERROR(EAGAIN) || result == AVERROR_EOF) {
            break;
        }
        if (result >= 0) {
            av_packet_rescale_ts(packet, codec->time_base, stream->time_base);
            packet->stream_index = stream->index;
        }
        ok = result >= 0 && av_interleaved_write_frame(m_file, packet) >= 0;
    }
    av_packet_free(&packet);
    return ok;
}

Converter::~Converter() {
    avcodec_free_context(&m_jpeg);
    av_frame_free(&m_frame);
    sws_freeContext(m_scaler);
}

bool Converter::decode(const Picture& in) {
    if (m_jpeg == nullptr) {
        const AVCodec* codec = avcodec_find_decoder(AV_CODEC_ID_MJPEG);
        m_jpeg = codec != nullptr ? avcodec_alloc_context3(codec) : nullptr;
        if (m_jpeg == nullptr || avcodec_open2(m_jpeg, codec, nullptr) < 0) {
            return false;
        }
    }
    AVPacket* packet = av_packet_alloc();
    bool ok = av_new_packet(packet, static_cast<int>(in.bytes.size())) >= 0;
    if (ok) {
        std::ranges::copy(in.bytes, packet->data);
        ok =
            avcodec_send_packet(m_jpeg, packet) >= 0 && avcodec_receive_frame(m_jpeg, m_frame) >= 0;
    }
    av_packet_free(&packet);
    return ok;
}

std::pair<int, int> Encoder::pictureSize() const {
    return m_pictures != nullptr ? std::pair{m_pictures->width, m_pictures->height}
                                 : std::pair{0, 0};
}

bool Converter::convert(const Picture& in, Picture& out) {
    if (m_frame == nullptr) {
        m_frame = av_frame_alloc();
    }
    av_frame_unref(m_frame);
    if (in.jpeg) {
        if (!decode(in)) {
            return false;
        }
    } else {
        m_frame->format = in.format;
        m_frame->width = in.width;
        m_frame->height = in.height;
        av_image_fill_arrays(m_frame->data, m_frame->linesize, in.bytes.data(), in.format, in.width,
                             in.height, 1);
    }
    if (out.width <= 0 || out.height <= 0) {
        out.width = m_frame->width - (m_frame->width % 2);
        out.height = m_frame->height - (m_frame->height % 2);
    }
    // Cut the longer side.
    const std::int64_t across = std::int64_t{m_frame->width} * out.height;
    const std::int64_t down = std::int64_t{m_frame->height} * out.width;
    if (across > down) {
        const auto extra = static_cast<std::size_t>((across - down) / out.height);
        m_frame->crop_left = extra / 2;
        m_frame->crop_right = extra - m_frame->crop_left;
    } else {
        const auto extra = static_cast<std::size_t>((down - across) / out.width);
        m_frame->crop_top = extra / 2;
        m_frame->crop_bottom = extra - m_frame->crop_top;
    }
    if (av_frame_apply_cropping(m_frame, AV_FRAME_CROP_UNALIGNED) < 0) {
        return false;
    }
    m_scaler = sws_getCachedContext(
        m_scaler, m_frame->width, m_frame->height, static_cast<AVPixelFormat>(m_frame->format),
        out.width, out.height, out.format, SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (m_scaler == nullptr) {
        return false;
    }
    out.bytes.resize(static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height) *
                     kBytesPerPixel);
    std::uint8_t* const rows[] = {out.bytes.data()};
    const int strides[] = {out.width * kBytesPerPixel};
    return sws_scale(m_scaler, m_frame->data, m_frame->linesize, 0, m_frame->height, rows,
                     strides) > 0;
}

} // namespace daylayer::recorder
