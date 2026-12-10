// SPDX-License-Identifier: GPL-3.0-or-later
// daylayer-recorder: reads one ScreenCast PipeWire stream, crops it and writes H.264 into a
// fragmented MP4 (ADR 0007). The parent passes the portal's PipeWire connection as fd 3.
//
//   daylayer-recorder --node N --source-size WxH --crop X,Y,W,H --output FILE
//                     [--encoder auto|software] [--quality 10..40]
//
// --quality is the H.264 quantizer (lower is better and larger; default 23). --encoder software
// skips NVENC.
//
// --source-size and --crop are logical pixels of the shared monitor; frames may be larger
// (HiDPI). SIGTERM or SIGINT finishes the file. Exit code 0 means the file is complete.
// SIGUSR1 pauses and SIGUSR2 resumes: frames that arrive while paused are dropped and the paused
// time is left out of the file.

#include "core/capture/crop.h"

#include <pipewire/pipewire.h>
#include <spa/param/buffers.h>
#include <spa/param/video/format-utils.h>
#include <spa/pod/builder.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}

#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using daylayer::core::PixelRect;

constexpr int kRemoteFd = 3;
constexpr std::size_t kMaxQueuedFrames = 4;
constexpr int kBytesPerPixel = 4;
constexpr int kGopFrames = 120; // A keyframe, and so an MP4 fragment, about every 2 s.
constexpr int kNominalFps = 60;
constexpr int kDefaultQuality = 23;
constexpr int kMinQuality = 10;
constexpr int kMaxQuality = 40;
constexpr int kMaxFrameSide = 16384;
constexpr int kMaxFramerate = 360;
constexpr std::int64_t kMicrosecond = 1000;
constexpr std::int64_t kMicrosecondsPerSecond = 1000000;

// Set by SIGTERM/SIGINT and by the stream ending; a signal handler can only reach a global.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::atomic<bool> stopRequested{false};

// Pause state, set by SIGUSR1 and SIGUSR2. `resumes` counts resumptions so the encoder can close
// the gap even when a pause is shorter than its polling interval.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::atomic<bool> paused{false};
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::atomic<int> resumes{0};
static_assert(std::atomic<bool>::is_always_lock_free && std::atomic<int>::is_always_lock_free,
              "signal handlers may only touch lock-free atomics");

void onSignal(int signal) {
    if (signal == SIGUSR1) {
        paused = true;
    } else if (signal == SIGUSR2) {
        if (paused.exchange(false)) {
            ++resumes;
        }
    } else {
        stopRequested = true;
    }
}

// Parses `count` integers separated by `separator`, such as "1920x1080" or "0,0,640,360".
bool parseInts(std::string_view text, char separator, std::span<int> out) {
    for (std::size_t i = 0; i < out.size(); ++i) {
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out[i]);
        if (error != std::errc()) {
            return false;
        }
        text.remove_prefix(static_cast<std::size_t>(end - text.data()));
        const bool last = i + 1 == out.size();
        if (last != text.empty() || (!last && text.front() != separator)) {
            return false;
        }
        if (!last) {
            text.remove_prefix(1);
        }
    }
    return true;
}

struct Options {
    std::uint32_t node = 0;
    int sourceWidth = 0;
    int sourceHeight = 0;
    PixelRect crop;
    std::string output;
    bool softwareOnly = false;
    int quality = kDefaultQuality;
};

std::optional<Options> parseOptions(std::span<char*> args) {
    Options options;
    for (std::size_t i = 1; i + 1 < args.size(); i += 2) {
        const std::string_view key(args[i]);
        const std::string_view value(args[i + 1]);
        bool ok = true;
        if (key == "--node") {
            const auto [end, error] =
                std::from_chars(value.data(), value.data() + value.size(), options.node);
            ok = error == std::errc() && end == value.data() + value.size();
        } else if (key == "--source-size") {
            std::array<int, 2> size{};
            ok = parseInts(value, 'x', size);
            options.sourceWidth = size[0];
            options.sourceHeight = size[1];
        } else if (key == "--crop") {
            std::array<int, 4> crop{};
            ok = parseInts(value, ',', crop);
            options.crop = {.x = crop[0], .y = crop[1], .width = crop[2], .height = crop[3]};
        } else if (key == "--output") {
            options.output = value;
        } else if (key == "--encoder") {
            ok = value == "auto" || value == "software";
            options.softwareOnly = value == "software";
        } else if (key == "--quality") {
            const auto [end, error] =
                std::from_chars(value.data(), value.data() + value.size(), options.quality);
            ok = error == std::errc() && end == value.data() + value.size() &&
                 options.quality >= kMinQuality && options.quality <= kMaxQuality;
        } else {
            ok = false;
        }
        if (!ok) {
            return std::nullopt;
        }
    }
    if (options.node == 0 || options.sourceWidth <= 0 || options.sourceHeight <= 0 ||
        options.crop.isEmpty() || options.output.empty()) {
        return std::nullopt;
    }
    return options;
}

struct Frame {
    std::vector<std::uint8_t> pixels; // Cropped, tightly packed, 4 bytes per pixel.
    int width = 0;
    int height = 0;
    AVPixelFormat format = AV_PIX_FMT_NONE;
    std::int64_t timeUs = 0;
};

// Owns the PipeWire side. Callbacks run on the PipeWire thread and push frames to the queue.
struct Capture {
    Options options;
    pw_thread_loop* loop = nullptr;
    pw_context* context = nullptr;
    pw_core* core = nullptr;
    pw_stream* stream = nullptr;
    spa_hook listener{};
    spa_video_info_raw format{};

    std::mutex mutex;
    std::condition_variable ready;
    std::deque<Frame> queue;
    std::uint64_t dropped = 0;
};

AVPixelFormat avFormatOf(spa_video_format format) {
    switch (format) {
    case SPA_VIDEO_FORMAT_BGRx:
    case SPA_VIDEO_FORMAT_BGRA:
        return AV_PIX_FMT_BGR0;
    case SPA_VIDEO_FORMAT_RGBx:
    case SPA_VIDEO_FORMAT_RGBA:
        return AV_PIX_FMT_RGB0;
    default:
        return AV_PIX_FMT_NONE;
    }
}

std::int64_t monotonicUs() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

void onParamChanged(void* data, std::uint32_t id, const spa_pod* param) {
    auto* capture = static_cast<Capture*>(data);
    if (param == nullptr || id != SPA_PARAM_Format) {
        return;
    }
    if (spa_format_video_raw_parse(param, &capture->format) < 0) {
        return;
    }
    std::uint8_t buffer[256];
    spa_pod_builder builder = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));
    // shortcut: shared-memory buffers only, so frames cross the CPU once; import DMA-BUF
    // (zero-copy, as OBS does) when GPU-side cropping and encoding are added.
    const spa_pod* params[] = {
        static_cast<const spa_pod*>(spa_pod_builder_add_object(
            &builder, SPA_TYPE_OBJECT_ParamBuffers, SPA_PARAM_Buffers, SPA_PARAM_BUFFERS_dataType,
            SPA_POD_CHOICE_FLAGS_Int((1 << SPA_DATA_MemFd) | (1 << SPA_DATA_MemPtr)))),
        static_cast<const spa_pod*>(
            spa_pod_builder_add_object(&builder, SPA_TYPE_OBJECT_ParamMeta, SPA_PARAM_Meta,
                                       SPA_PARAM_META_type, SPA_POD_Id(SPA_META_Header),
                                       SPA_PARAM_META_size, SPA_POD_Int(sizeof(spa_meta_header)))),
    };
    pw_stream_update_params(capture->stream, params, 2);
}

void onStateChanged(void* /*data*/, pw_stream_state /*old*/, pw_stream_state state,
                    const char* error) {
    if (state == PW_STREAM_STATE_ERROR) {
        std::fprintf(stderr, "daylayer-recorder: stream error: %s\n",
                     error != nullptr ? error : "unknown");
        stopRequested = true;
    } else if (state == PW_STREAM_STATE_UNCONNECTED) {
        stopRequested = true; // The desktop ended the screen share.
    }
}

void onProcess(void* data) {
    auto* capture = static_cast<Capture*>(data);
    pw_buffer* buffer = pw_stream_dequeue_buffer(capture->stream);
    if (buffer == nullptr) {
        return;
    }
    if (paused) {
        pw_stream_queue_buffer(capture->stream, buffer);
        return;
    }
    const spa_buffer* spa = buffer->buffer;
    const spa_data& plane = spa->datas[0];
    const AVPixelFormat format = avFormatOf(capture->format.format);
    if (plane.data != nullptr && plane.chunk->size > 0 &&
        (static_cast<std::uint32_t>(plane.chunk->flags) & SPA_CHUNK_FLAG_CORRUPTED) == 0 &&
        format != AV_PIX_FMT_NONE) {
        const int frameWidth = static_cast<int>(capture->format.size.width);
        const int frameHeight = static_cast<int>(capture->format.size.height);
        const PixelRect crop = daylayer::core::toFramePixels(
            capture->options.crop, capture->options.sourceWidth, capture->options.sourceHeight,
            frameWidth, frameHeight, true);
        const auto* header = static_cast<const spa_meta_header*>(
            spa_buffer_find_meta_data(spa, SPA_META_Header, sizeof(spa_meta_header)));
        const std::int64_t stride = plane.chunk->stride;
        const auto* bytes = static_cast<const std::uint8_t*>(plane.data) + plane.chunk->offset;
        const std::int64_t needed = ((crop.y + crop.height - 1) * stride) +
                                    (std::int64_t{crop.x + crop.width} * kBytesPerPixel);
        if (!crop.isEmpty() && std::cmp_less_equal(needed, plane.chunk->size)) {
            Frame frame{.pixels = {},
                        .width = crop.width,
                        .height = crop.height,
                        .format = format,
                        .timeUs = header != nullptr && header->pts > 0 ? header->pts / kMicrosecond
                                                                       : monotonicUs()};
            const auto rowBytes = static_cast<std::size_t>(crop.width) * kBytesPerPixel;
            frame.pixels.resize(rowBytes * static_cast<std::size_t>(crop.height));
            for (int row = 0; row < crop.height; ++row) {
                std::memcpy(frame.pixels.data() + (static_cast<std::size_t>(row) * rowBytes),
                            bytes + ((crop.y + row) * stride) +
                                (std::int64_t{crop.x} * kBytesPerPixel),
                            rowBytes);
            }
            const std::scoped_lock lock(capture->mutex);
            if (capture->queue.size() >= kMaxQueuedFrames) {
                capture->queue.pop_front(); // The encoder fell behind: keep the newest frames.
                ++capture->dropped;
            }
            capture->queue.push_back(std::move(frame));
            capture->ready.notify_one();
        }
    }
    pw_stream_queue_buffer(capture->stream, buffer);
}

bool startCapture(Capture& capture) {
    capture.loop = pw_thread_loop_new("daylayer-recorder", nullptr);
    capture.context = pw_context_new(pw_thread_loop_get_loop(capture.loop), nullptr, 0);
    if (capture.loop == nullptr || capture.context == nullptr ||
        pw_thread_loop_start(capture.loop) < 0) {
        return false;
    }
    pw_thread_loop_lock(capture.loop);
    // Takes ownership of the portal's PipeWire connection.
    capture.core = pw_context_connect_fd(capture.context, kRemoteFd, nullptr, 0);
    if (capture.core == nullptr) {
        pw_thread_loop_unlock(capture.loop);
        return false;
    }
    // WirePlumber only links a screen stream to a consumer that declares these (M0 finding).
    capture.stream =
        pw_stream_new(capture.core, "daylayer-recorder",
                      pw_properties_new(PW_KEY_MEDIA_TYPE, "Video", PW_KEY_MEDIA_CATEGORY,
                                        "Capture", PW_KEY_MEDIA_ROLE, "Screen", nullptr));
    static const pw_stream_events events = [] {
        pw_stream_events e{};
        e.version = PW_VERSION_STREAM_EVENTS;
        e.state_changed = onStateChanged;
        e.param_changed = onParamChanged;
        e.process = onProcess;
        return e;
    }();
    pw_stream_add_listener(capture.stream, &capture.listener, &events, &capture);

    std::uint8_t buffer[1024];
    spa_pod_builder builder = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));
    const spa_rectangle defaultSize{.width = 1920, .height = 1080};
    const spa_rectangle minSize{.width = 1, .height = 1};
    const spa_rectangle maxSize{.width = kMaxFrameSide, .height = kMaxFrameSide};
    const spa_fraction defaultRate{.num = 0, .denom = 1};
    const spa_fraction minRate{.num = 0, .denom = 1};
    const spa_fraction maxRate{.num = kMaxFramerate, .denom = 1};
    const spa_pod* params[] = {static_cast<const spa_pod*>(spa_pod_builder_add_object(
        &builder, SPA_TYPE_OBJECT_Format, SPA_PARAM_EnumFormat, SPA_FORMAT_mediaType,
        SPA_POD_Id(SPA_MEDIA_TYPE_video), SPA_FORMAT_mediaSubtype,
        SPA_POD_Id(SPA_MEDIA_SUBTYPE_raw), SPA_FORMAT_VIDEO_format,
        SPA_POD_CHOICE_ENUM_Id(5, SPA_VIDEO_FORMAT_BGRx, SPA_VIDEO_FORMAT_BGRx,
                               SPA_VIDEO_FORMAT_BGRA, SPA_VIDEO_FORMAT_RGBx, SPA_VIDEO_FORMAT_RGBA),
        SPA_FORMAT_VIDEO_size, SPA_POD_CHOICE_RANGE_Rectangle(&defaultSize, &minSize, &maxSize),
        SPA_FORMAT_VIDEO_framerate,
        SPA_POD_CHOICE_RANGE_Fraction(&defaultRate, &minRate, &maxRate)))};
    // PipeWire's stream flags are a bit mask, so a combination is not a named enumerator.
    // NOLINTBEGIN(clang-analyzer-optin.core.EnumCastOutOfRange)
    const auto flags =
        static_cast<pw_stream_flags>(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS);
    // NOLINTEND(clang-analyzer-optin.core.EnumCastOutOfRange)
    const int result = pw_stream_connect(capture.stream, PW_DIRECTION_INPUT, capture.options.node,
                                         flags, params, 1);
    pw_thread_loop_unlock(capture.loop);
    return result >= 0;
}

void stopCapture(Capture& capture) {
    if (capture.loop == nullptr) {
        return;
    }
    pw_thread_loop_stop(capture.loop);
    if (capture.stream != nullptr) {
        pw_stream_destroy(capture.stream);
    }
    if (capture.core != nullptr) {
        pw_core_disconnect(capture.core);
    }
    if (capture.context != nullptr) {
        pw_context_destroy(capture.context);
    }
    pw_thread_loop_destroy(capture.loop);
}

// Owns the FFmpeg side: encoder, scaler (software fallback only) and MP4 muxer.
class Encoder {
public:
    Encoder(bool softwareOnly, int quality) : m_softwareOnly(softwareOnly), m_quality(quality) {}
    Encoder(const Encoder&) = delete;
    Encoder& operator=(const Encoder&) = delete;
    Encoder(Encoder&&) = delete;
    Encoder& operator=(Encoder&&) = delete;

    ~Encoder() {
        sws_freeContext(m_scaler);
        av_frame_free(&m_converted);
        avcodec_free_context(&m_codec);
        if (m_muxer != nullptr && (m_muxer->oformat->flags & AVFMT_NOFILE) == 0) {
            avio_closep(&m_muxer->pb);
        }
        avformat_free_context(m_muxer);
    }

    bool open(const Frame& first, const std::string& path) {
        m_width = first.width;
        m_height = first.height;
        m_inputFormat = first.format;
        if ((m_softwareOnly || !openCodec("h264_nvenc", first.format)) &&
            !openCodec("libx264", AV_PIX_FMT_YUV420P)) {
            std::fprintf(stderr, "daylayer-recorder: no H.264 encoder could be opened\n");
            return false;
        }
        if (avformat_alloc_output_context2(&m_muxer, nullptr, "mp4", path.c_str()) < 0) {
            return false;
        }
        AVStream* stream = avformat_new_stream(m_muxer, nullptr);
        if (stream == nullptr || avcodec_parameters_from_context(stream->codecpar, m_codec) < 0) {
            return false;
        }
        stream->time_base = m_codec->time_base;
        if (avio_open(&m_muxer->pb, path.c_str(), AVIO_FLAG_WRITE) < 0) {
            std::fprintf(stderr, "daylayer-recorder: cannot write %s\n", path.c_str());
            return false;
        }
        // Fragmented MP4: a crash or kill still leaves a playable file up to the last fragment.
        AVDictionary* options = nullptr; // NOLINT(misc-const-correctness): FFmpeg fills it.
        av_dict_set(&options, "movflags", "frag_keyframe+empty_moov+default_base_moof", 0);
        const int result = avformat_write_header(m_muxer, &options);
        av_dict_free(&options);
        if (result < 0) {
            return false;
        }
        m_headerWritten = true;
        std::printf("recording %s %dx%d\n", m_codec->codec->name, m_width, m_height);
        std::fflush(stdout);
        return true;
    }

    bool encode(Frame& frame) {
        if (frame.width != m_width || frame.height != m_height || frame.format != m_inputFormat) {
            return true; // shortcut: a mid-recording resize is dropped; restart to pick it up.
        }
        if (m_firstUs < 0) {
            m_firstUs = frame.timeUs;
        }
        if (const int seen = resumes; seen != m_resumes) {
            // First frame after a pause: shift later frames so it follows the last one directly.
            m_resumes = seen;
            m_firstUs = frame.timeUs - (m_lastPts + (kMicrosecondsPerSecond / kNominalFps));
        }
        std::int64_t pts = frame.timeUs - m_firstUs;
        if (pts <= m_lastPts) {
            pts = m_lastPts + 1; // Timestamps must increase strictly.
        }
        m_lastPts = pts;

        AVFrame* input = av_frame_alloc();
        input->format = frame.format;
        input->width = frame.width;
        input->height = frame.height;
        input->data[0] = frame.pixels.data();
        input->linesize[0] = frame.width * kBytesPerPixel;
        AVFrame* send = input;
        if (m_scaler != nullptr) {
            if (av_frame_make_writable(m_converted) < 0) {
                av_frame_free(&input);
                return false;
            }
            sws_scale(m_scaler, input->data, input->linesize, 0, frame.height, m_converted->data,
                      m_converted->linesize);
            send = m_converted;
        }
        send->pts = pts;
        const int result = avcodec_send_frame(m_codec, send);
        av_frame_free(&input);
        return result >= 0 && drain();
    }

    bool finish() {
        if (!m_headerWritten) {
            return false;
        }
        avcodec_send_frame(m_codec, nullptr);
        const bool drained = drain();
        return av_write_trailer(m_muxer) >= 0 && drained;
    }

private:
    bool openCodec(const char* name, AVPixelFormat pixelFormat) {
        const AVCodec* codec = avcodec_find_encoder_by_name(name);
        if (codec == nullptr) {
            return false;
        }
        AVCodecContext* context = avcodec_alloc_context3(codec);
        context->width = m_width;
        context->height = m_height;
        context->pix_fmt = pixelFormat;
        context->time_base = {.num = 1, .den = 1000000}; // Microseconds: frames arrive irregularly.
        context->framerate = {.num = kNominalFps, .den = 1};
        context->gop_size = kGopFrames;
        context->max_b_frames = 0;
        context->flags |= AV_CODEC_FLAG_GLOBAL_HEADER; // MP4 keeps SPS/PPS in the header.
        if (std::string_view(name) == "h264_nvenc") {
            av_opt_set(context->priv_data, "preset", "p4", 0);
            av_opt_set(context->priv_data, "rc", "constqp", 0);
            av_opt_set_int(context->priv_data, "qp", m_quality, 0);
        } else {
            // zerolatency drops the lookahead that made software x264 use over 1 GiB (M0).
            av_opt_set(context->priv_data, "preset", "veryfast", 0);
            av_opt_set(context->priv_data, "tune", "zerolatency", 0);
            av_opt_set_int(context->priv_data, "crf", m_quality, 0);
        }
        if (avcodec_open2(context, codec, nullptr) < 0) {
            avcodec_free_context(&context);
            return false;
        }
        m_codec = context;
        if (pixelFormat != m_inputFormat) {
            m_scaler = sws_getContext(m_width, m_height, m_inputFormat, m_width, m_height,
                                      pixelFormat, SWS_BILINEAR, nullptr, nullptr, nullptr);
            m_converted = av_frame_alloc();
            m_converted->format = pixelFormat;
            m_converted->width = m_width;
            m_converted->height = m_height;
            if (m_scaler == nullptr || av_frame_get_buffer(m_converted, 0) < 0) {
                return false;
            }
        }
        return true;
    }

    bool drain() {
        AVPacket* packet = av_packet_alloc();
        bool ok = true;
        while (true) {
            const int result = avcodec_receive_packet(m_codec, packet);
            if (result == AVERROR(EAGAIN) || result == AVERROR_EOF) {
                break;
            }
            if (result < 0) {
                ok = false;
                break;
            }
            av_packet_rescale_ts(packet, m_codec->time_base, m_muxer->streams[0]->time_base);
            packet->stream_index = 0;
            if (av_interleaved_write_frame(m_muxer, packet) < 0) {
                ok = false;
                break;
            }
        }
        av_packet_free(&packet);
        return ok;
    }

    bool m_softwareOnly;
    int m_quality;
    AVCodecContext* m_codec = nullptr;
    AVFormatContext* m_muxer = nullptr;
    SwsContext* m_scaler = nullptr;
    AVFrame* m_converted = nullptr;
    AVPixelFormat m_inputFormat = AV_PIX_FMT_NONE;
    int m_width = 0;
    int m_height = 0;
    std::int64_t m_firstUs = -1;
    std::int64_t m_lastPts = -1;
    int m_resumes = 0; // Value of `resumes` when the last frame was encoded.
    bool m_headerWritten = false;
};

} // namespace

int main(int argc, char* argv[]) {
    const auto options = parseOptions(std::span(argv, static_cast<std::size_t>(argc)));
    if (!options) {
        std::fprintf(stderr, "usage: daylayer-recorder --node N --source-size WxH "
                             "--crop X,Y,W,H --output FILE [--encoder auto|software] "
                             "[--quality 10..40]  (PipeWire connection on fd 3)\n");
        return 2;
    }
    struct sigaction action{};
    action.sa_handler = onSignal;
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGINT, &action, nullptr);
    sigaction(SIGUSR1, &action, nullptr);
    sigaction(SIGUSR2, &action, nullptr);

    av_log_set_level(AV_LOG_ERROR); // FFmpeg reports encoder details at info level.
    pw_init(&argc, &argv);
    Capture capture;
    capture.options = *options;
    int status = 0;
    if (!startCapture(capture)) {
        std::fprintf(stderr, "daylayer-recorder: cannot connect to the screen stream\n");
        status = 1;
    }

    {
        Encoder encoder(options->softwareOnly, options->quality);
        bool opened = false;
        bool capturing = status == 0;
        while (status == 0) {
            if (stopRequested && capturing) {
                stopCapture(capture); // No new frames from here; the loop drains the queue.
                capturing = false;
            }
            std::optional<Frame> frame;
            {
                std::unique_lock lock(capture.mutex);
                capture.ready.wait_for(lock, std::chrono::milliseconds(100),
                                       [&] { return !capture.queue.empty(); });
                if (!capture.queue.empty()) {
                    frame = std::move(capture.queue.front());
                    capture.queue.pop_front();
                }
            }
            if (frame) {
                if (!opened) {
                    opened = encoder.open(*frame, options->output);
                }
                if (!opened) {
                    status = 1;
                } else if (!encoder.encode(*frame)) {
                    std::fprintf(stderr, "daylayer-recorder: encoding failed\n");
                    status = 1;
                }
            } else if (!capturing) {
                break;
            }
        }
        if (capturing) {
            stopCapture(capture);
        }
        if (opened && !encoder.finish()) {
            status = 1;
        }
        if (!opened && status == 0) {
            std::fprintf(stderr, "daylayer-recorder: no frames arrived\n");
            status = 1;
        }
    }
    if (capture.dropped > 0) {
        std::fprintf(stderr, "daylayer-recorder: dropped %llu frames\n",
                     static_cast<unsigned long long>(capture.dropped));
    }
    pw_deinit();
    return status;
}
