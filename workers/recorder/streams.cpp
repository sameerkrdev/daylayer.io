// SPDX-License-Identifier: GPL-3.0-or-later
#include "streams.h"

#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#include <spa/param/buffers.h>
#include <spa/param/video/format-utils.h>
#include <spa/pod/builder.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <utility>

namespace daylayer::recorder {

namespace {

using core::PixelRect;

constexpr int kRemoteFd = 3;
constexpr std::size_t kMaxQueuedScreens = 4;
constexpr int kMaxFrameSide = 16384;
constexpr int kMaxFramerate = 360;
constexpr std::int64_t kNsPerUs = 1000;
constexpr std::int64_t kUsPerSecond = 1000000;

struct PackedFormat {
    spa_video_format spa;
    AVPixelFormat av;
    int bytes; // Per pixel.
};

// shortcut: packed formats only; a webcam that offers nothing but planar ones (NV12, I420)
// fails to start. Add them when one turns up.
constexpr std::array kFormats{
    PackedFormat{.spa = SPA_VIDEO_FORMAT_BGRx, .av = AV_PIX_FMT_BGR0, .bytes = 4},
    PackedFormat{.spa = SPA_VIDEO_FORMAT_BGRA, .av = AV_PIX_FMT_BGR0, .bytes = 4},
    PackedFormat{.spa = SPA_VIDEO_FORMAT_RGBx, .av = AV_PIX_FMT_RGB0, .bytes = 4},
    PackedFormat{.spa = SPA_VIDEO_FORMAT_RGBA, .av = AV_PIX_FMT_RGB0, .bytes = 4},
    PackedFormat{.spa = SPA_VIDEO_FORMAT_YUY2, .av = AV_PIX_FMT_YUYV422, .bytes = 2},
    PackedFormat{.spa = SPA_VIDEO_FORMAT_UYVY, .av = AV_PIX_FMT_UYVY422, .bytes = 2},
    PackedFormat{.spa = SPA_VIDEO_FORMAT_RGB, .av = AV_PIX_FMT_RGB24, .bytes = 3},
    PackedFormat{.spa = SPA_VIDEO_FORMAT_BGR, .av = AV_PIX_FMT_BGR24, .bytes = 3},
};

PackedFormat packedFormat(spa_video_format format) {
    for (const PackedFormat& known : kFormats) {
        if (known.spa == format) {
            return known;
        }
    }
    return {.spa = format, .av = AV_PIX_FMT_NONE, .bytes = 0};
}

// One PipeWire stream and where it delivers.
struct Stream {
    Inbox* inbox = nullptr;
    Source source = Source::Screen;
    std::size_t index = 0; // Of Options::screens.
    PixelRect area;        // The screen's, in logical pixels; may be empty.
    PixelRect crop;        // In the same coordinates; may be empty.
    bool alone = true;     // The only screen, so its size is the recording's: keep it even.
    pw_stream* stream = nullptr;
    spa_hook listener{};
    spa_rectangle size{};
    PackedFormat format{};
    bool jpeg = false;
    bool gone = false;

    [[nodiscard]] bool isWindow() const { return source == Source::Screen && area.isEmpty(); }
};

void onVideoFormat(void* data, std::uint32_t id, const spa_pod* param) {
    auto* self = static_cast<Stream*>(data);
    std::uint32_t type = 0;
    std::uint32_t subtype = 0;
    if (param == nullptr || id != SPA_PARAM_Format ||
        spa_format_parse(param, &type, &subtype) < 0) {
        return;
    }
    self->jpeg = subtype == SPA_MEDIA_SUBTYPE_mjpg;
    if (self->jpeg) {
        spa_video_info_mjpg info{};
        if (spa_format_video_mjpg_parse(param, &info) < 0) {
            return;
        }
        self->size = info.size;
    } else {
        spa_video_info_raw info{};
        if (spa_format_video_raw_parse(param, &info) < 0) {
            return;
        }
        self->size = info.size;
        self->format = packedFormat(info.format);
    }
    std::uint8_t buffer[512];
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
        static_cast<const spa_pod*>(
            spa_pod_builder_add_object(&builder, SPA_TYPE_OBJECT_ParamMeta, SPA_PARAM_Meta,
                                       SPA_PARAM_META_type, SPA_POD_Id(SPA_META_VideoCrop),
                                       SPA_PARAM_META_size, SPA_POD_Int(sizeof(spa_meta_region)))),
    };
    pw_stream_update_params(self->stream, params, 3);
}

void onState(void* data, pw_stream_state /*old*/, pw_stream_state state, const char* error) {
    auto* self = static_cast<Stream*>(data);
    if (state == PW_STREAM_STATE_ERROR) {
        std::fprintf(stderr, "daylayer-recorder: stream error: %s\n",
                     error != nullptr ? error : "unknown");
    }
    if (state == PW_STREAM_STATE_ERROR || state == PW_STREAM_STATE_UNCONNECTED) {
        const std::scoped_lock lock(self->inbox->mutex);
        if (std::exchange(self->gone, true)) {
            return;
        }
        // One of several windows may be closed while the others are recorded.
        if (self->source != Source::Screen || --self->inbox->screensLeft == 0) {
            self->inbox->hasFailed(self->source) = true;
        }
    }
}

// The part of the frame to keep, in its pixels.
PixelRect wantedPart(const Stream& self, const spa_buffer* buffer) {
    const int width = static_cast<int>(self.size.width);
    const int height = static_cast<int>(self.size.height);
    if (!self.crop.isEmpty()) {
        return core::toFramePixels({.x = self.crop.x - self.area.x,
                                    .y = self.crop.y - self.area.y,
                                    .width = self.crop.width,
                                    .height = self.crop.height},
                                   self.area.width, self.area.height, width, height, self.alone);
    }
    // A window fills only a part of its frames.
    const auto* visible = static_cast<const spa_meta_region*>(
        spa_buffer_find_meta_data(buffer, SPA_META_VideoCrop, sizeof(spa_meta_region)));
    if (visible != nullptr && spa_meta_region_is_valid(visible)) {
        const spa_region& region = visible->region;
        const PixelRect part = core::toFramePixels({.x = region.position.x,
                                                    .y = region.position.y,
                                                    .width = static_cast<int>(region.size.width),
                                                    .height = static_cast<int>(region.size.height)},
                                                   width, height, width, height, self.alone);
        if (!part.isEmpty()) {
            return part;
        }
    }
    return {.x = 0, .y = 0, .width = width, .height = height};
}

// When the frame was made, if the stream says so in a time that makes sense here.
std::int64_t frameTime(const spa_buffer* buffer) {
    const std::int64_t now = monotonicUs();
    const auto* header = static_cast<const spa_meta_header*>(
        spa_buffer_find_meta_data(buffer, SPA_META_Header, sizeof(spa_meta_header)));
    const std::int64_t stamp = header != nullptr ? header->pts / kNsPerUs : 0;
    return stamp <= now && now - stamp < kUsPerSecond ? stamp : now;
}

bool copyPicture(const Stream& self, const spa_buffer* buffer, Picture& picture) {
    const spa_data& plane = buffer->datas[0];
    if (plane.data == nullptr || plane.chunk->size == 0 ||
        (static_cast<std::uint32_t>(plane.chunk->flags) & SPA_CHUNK_FLAG_CORRUPTED) != 0 ||
        plane.chunk->offset > plane.maxsize ||
        plane.chunk->size > plane.maxsize - plane.chunk->offset) {
        return false;
    }
    const auto* bytes = static_cast<const std::uint8_t*>(plane.data) + plane.chunk->offset;
    picture.timeUs = frameTime(buffer);
    picture.screen = self.index;
    if (self.jpeg) {
        picture.jpeg = true;
        picture.width = static_cast<int>(self.size.width);
        picture.height = static_cast<int>(self.size.height);
        picture.bytes.assign(bytes, bytes + plane.chunk->size);
        return true;
    }
    PixelRect part = wantedPart(self, buffer);
    if (part.isEmpty() || self.format.av == AV_PIX_FMT_NONE) {
        return false;
    }
    const std::int64_t pixel = self.format.bytes;
    const std::int64_t stride =
        plane.chunk->stride > 0 ? plane.chunk->stride : pixel * self.size.width;
    const std::int64_t needed =
        ((part.y + part.height - 1) * stride) + ((part.x + part.width) * pixel);
    if (std::cmp_greater(needed, plane.chunk->size)) {
        return false;
    }
    const bool transparent =
        self.format.spa == SPA_VIDEO_FORMAT_BGRA || self.format.spa == SPA_VIDEO_FORMAT_RGBA;
    if (self.isWindow() && transparent) {
        part = core::opaquePart(std::span(bytes, plane.chunk->size),
                                static_cast<std::size_t>(stride), part, self.alone);
    }
    const std::int64_t rowBytes = part.width * pixel;
    picture.width = part.width;
    picture.height = part.height;
    picture.format = self.format.av;
    picture.bytes.resize(static_cast<std::size_t>(rowBytes) *
                         static_cast<std::size_t>(part.height));
    for (int row = 0; row < part.height; ++row) {
        std::memcpy(picture.bytes.data() + (row * rowBytes),
                    bytes + ((part.y + row) * stride) + (part.x * pixel),
                    static_cast<std::size_t>(rowBytes));
    }
    return true;
}

void onVideo(void* data) {
    auto* self = static_cast<Stream*>(data);
    pw_buffer* buffer = pw_stream_dequeue_buffer(self->stream);
    if (buffer == nullptr) {
        return;
    }
    Picture picture;
    if (copyPicture(*self, buffer->buffer, picture)) {
        Inbox& inbox = *self->inbox;
        const std::scoped_lock lock(inbox.mutex);
        const bool screen = self->source == Source::Screen;
        std::deque<Picture>& queue = screen ? inbox.screens : inbox.webcam;
        if (queue.size() >= (screen ? kMaxQueuedScreens : 1)) {
            queue.pop_front(); // The encoder fell behind: keep the newest pictures.
            inbox.dropped += screen ? 1 : 0;
        }
        queue.push_back(std::move(picture));
        inbox.ready.notify_one();
    }
    pw_stream_queue_buffer(self->stream, buffer);
}

void onSound(void* data) {
    auto* self = static_cast<Stream*>(data);
    pw_buffer* buffer = pw_stream_dequeue_buffer(self->stream);
    if (buffer == nullptr) {
        return;
    }
    const spa_data& plane = buffer->buffer->datas[0];
    if (plane.data != nullptr && plane.chunk->offset <= plane.maxsize &&
        plane.chunk->size <= plane.maxsize - plane.chunk->offset) {
        constexpr std::size_t kPairBytes = sizeof(float) * core::AudioMixer::kChannels;
        const std::size_t pairs = plane.chunk->size / kPairBytes;
        const auto* samples = reinterpret_cast<const float*>(
            static_cast<const std::uint8_t*>(plane.data) + plane.chunk->offset);
        const std::int64_t began = monotonicUs() - (static_cast<std::int64_t>(pairs) *
                                                    kUsPerSecond / core::AudioMixer::kRate);
        Inbox& inbox = *self->inbox;
        const std::scoped_lock lock(inbox.mutex);
        inbox.hasHeard(self->source) = true;
        const bool muted = inbox.muted.at(static_cast<std::size_t>(self->source));
        const auto place = inbox.clock.placeOf(began);
        if (place && !muted) {
            const std::size_t index = self->source == Source::Microphone ? 0 : 1;
            const std::int64_t moment = *place * core::AudioMixer::kRate / kUsPerSecond;
            const std::span sound(samples, pairs * core::AudioMixer::kChannels);
            inbox.mixers.front().add(index, moment, sound);
            if (inbox.mixers.size() > 1) {
                inbox.mixers.at(index + 1).add(index, moment, sound);
            }
        }
    }
    pw_stream_queue_buffer(self->stream, buffer);
}

constexpr pw_stream_events videoEvents() {
    pw_stream_events e{};
    e.version = PW_VERSION_STREAM_EVENTS;
    e.state_changed = onState;
    e.param_changed = onVideoFormat;
    e.process = onVideo;
    return e;
}

constexpr pw_stream_events soundEvents() {
    pw_stream_events e{};
    e.version = PW_VERSION_STREAM_EVENTS;
    e.state_changed = onState;
    e.process = onSound;
    return e;
}

constexpr pw_stream_events kVideoEvents = videoEvents();
constexpr pw_stream_events kSoundEvents = soundEvents();

// PipeWire's stream flags are a bit mask, so a combination is not a named enumerator.
// NOLINTBEGIN(clang-analyzer-optin.core.EnumCastOutOfRange)
constexpr auto kFlags =
    static_cast<pw_stream_flags>(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS);
// NOLINTEND(clang-analyzer-optin.core.EnumCastOutOfRange)

const spa_pod* screenFormat(spa_pod_builder& builder, int fps, bool window) {
    // A window's transparency tells where its shadow is.
    const spa_video_format best = window ? SPA_VIDEO_FORMAT_BGRA : SPA_VIDEO_FORMAT_BGRx;
    const spa_video_format other = window ? SPA_VIDEO_FORMAT_BGRx : SPA_VIDEO_FORMAT_BGRA;
    const spa_rectangle size{.width = 1920, .height = 1080};
    const spa_rectangle minSize{.width = 1, .height = 1};
    const spa_rectangle maxSize{.width = kMaxFrameSide, .height = kMaxFrameSide};
    const spa_fraction rate{.num = 0, .denom = 1};
    const spa_fraction minRate{.num = 0, .denom = 1};
    const spa_fraction maxRate{.num = kMaxFramerate, .denom = 1};
    const spa_fraction wanted{.num = static_cast<std::uint32_t>(fps), .denom = 1};
    const spa_fraction slowest{.num = 1, .denom = 1};
    // "framerate 0/1, at most maxFramerate" is how a desktop says that frames come when
    // something changes; the limit saves it the work of making frames that are not used.
    return static_cast<const spa_pod*>(spa_pod_builder_add_object(
        &builder, SPA_TYPE_OBJECT_Format, SPA_PARAM_EnumFormat, SPA_FORMAT_mediaType,
        SPA_POD_Id(SPA_MEDIA_TYPE_video), SPA_FORMAT_mediaSubtype,
        SPA_POD_Id(SPA_MEDIA_SUBTYPE_raw), SPA_FORMAT_VIDEO_format,
        SPA_POD_CHOICE_ENUM_Id(5, best, best, other, SPA_VIDEO_FORMAT_RGBx, SPA_VIDEO_FORMAT_RGBA),
        SPA_FORMAT_VIDEO_size, SPA_POD_CHOICE_RANGE_Rectangle(&size, &minSize, &maxSize),
        SPA_FORMAT_VIDEO_framerate, SPA_POD_CHOICE_RANGE_Fraction(&rate, &minRate, &maxRate),
        SPA_FORMAT_VIDEO_maxFramerate, SPA_POD_CHOICE_RANGE_Fraction(&wanted, &slowest, &wanted)));
}

// A webcam format of at least minSize, at 20 to 60 pictures a second unless `slow`.
const spa_pod* webcamFormat(spa_pod_builder& builder, bool jpeg, const spa_rectangle& minSize,
                            bool slow) {
    const spa_rectangle size{.width = 1280, .height = 720};
    const spa_rectangle maxSize{.width = 1920, .height = 1080};
    const spa_fraction rate{.num = 30, .denom = 1};
    const spa_fraction minRate{.num = slow ? 1U : 20U, .denom = 1};
    const spa_fraction maxRate{.num = 60, .denom = 1};
    spa_pod_frame frame{};
    spa_pod_builder_push_object(&builder, &frame, SPA_TYPE_OBJECT_Format, SPA_PARAM_EnumFormat);
    spa_pod_builder_add(&builder, SPA_FORMAT_mediaType, SPA_POD_Id(SPA_MEDIA_TYPE_video),
                        SPA_FORMAT_mediaSubtype,
                        SPA_POD_Id(jpeg ? SPA_MEDIA_SUBTYPE_mjpg : SPA_MEDIA_SUBTYPE_raw), 0);
    if (!jpeg) {
        spa_pod_builder_add(&builder, SPA_FORMAT_VIDEO_format,
                            SPA_POD_CHOICE_ENUM_Id(9, SPA_VIDEO_FORMAT_YUY2, SPA_VIDEO_FORMAT_YUY2,
                                                   SPA_VIDEO_FORMAT_UYVY, SPA_VIDEO_FORMAT_BGRx,
                                                   SPA_VIDEO_FORMAT_BGRA, SPA_VIDEO_FORMAT_RGBx,
                                                   SPA_VIDEO_FORMAT_RGBA, SPA_VIDEO_FORMAT_RGB,
                                                   SPA_VIDEO_FORMAT_BGR),
                            0);
    }
    const spa_rectangle& first = minSize.width > size.width ? minSize : size;
    spa_pod_builder_add(
        &builder, SPA_FORMAT_VIDEO_size, SPA_POD_CHOICE_RANGE_Rectangle(&first, &minSize, &maxSize),
        SPA_FORMAT_VIDEO_framerate, SPA_POD_CHOICE_RANGE_Fraction(&rate, &minRate, &maxRate), 0);
    return static_cast<const spa_pod*>(spa_pod_builder_pop(&builder, &frame));
}

// Keeps a stream on the device the user chose, and nothing else.
void aimAt(pw_properties* properties, const std::string& device) {
    if (device != "default") {
        pw_properties_set(properties, PW_KEY_TARGET_OBJECT, device.c_str());
        pw_properties_set(properties, "node.dont-fallback", "true");
        pw_properties_set(properties, PW_KEY_NODE_DONT_RECONNECT, "true");
    }
}

} // namespace

std::int64_t monotonicUs() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

struct Streams::Connection {
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-const-or-ref-data-members): it outlives this.
    const Options& options;
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-const-or-ref-data-members)
    Inbox& inbox;
    pw_thread_loop* loop = nullptr;
    pw_context* context = nullptr;
    pw_core* screens = nullptr; // The portal's connection.
    pw_core* session = nullptr;
    std::deque<Stream> streams; // A deque, as PipeWire keeps pointers to them.

    bool connect(Stream& stream, pw_core* core, const char* name, pw_properties* properties,
                 const pw_stream_events& events, std::uint32_t target,
                 std::span<const spa_pod* const> params) {
        stream.inbox = &inbox;
        stream.stream = pw_stream_new(core, name, properties);
        if (stream.stream == nullptr) {
            return false;
        }
        // PipeWire does not change the list, it only asks for it like this.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
        auto* list = const_cast<const spa_pod**>(params.data());
        pw_stream_add_listener(stream.stream, &stream.listener, &events, &stream);
        return pw_stream_connect(stream.stream, PW_DIRECTION_INPUT, target, kFlags, list,
                                 static_cast<std::uint32_t>(params.size())) >= 0;
    }

    bool addScreens() {
        {
            const std::scoped_lock lock(inbox.mutex);
            inbox.screensLeft = options.screens.size();
        }
        std::size_t index = 0;
        for (const Options::Screen& screen : options.screens) {
            Stream& stream = streams.emplace_back();
            stream.index = index++;
            stream.area = screen.area;
            stream.crop = options.crop;
            stream.alone = options.screens.size() == 1;
            std::uint8_t buffer[1024];
            spa_pod_builder builder = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));
            const spa_pod* const params[] = {screenFormat(builder, options.fps, stream.isWindow())};
            // WirePlumber only links a screen stream to a consumer that declares these (M0
            // finding).
            if (!connect(stream, screens, "daylayer-recorder",
                         pw_properties_new(PW_KEY_MEDIA_TYPE, "Video", PW_KEY_MEDIA_CATEGORY,
                                           "Capture", PW_KEY_MEDIA_ROLE, "Screen", nullptr),
                         kVideoEvents, screen.node, params)) {
                return false;
            }
        }
        return true;
    }

    bool addWebcam() {
        Stream& stream = streams.emplace_back();
        stream.source = Source::Webcam;
        pw_properties* properties =
            pw_properties_new(PW_KEY_MEDIA_TYPE, "Video", PW_KEY_MEDIA_CATEGORY, "Capture",
                              PW_KEY_MEDIA_ROLE, "Camera", nullptr);
        aimAt(properties, options.webcam);
        std::uint8_t buffer[4096];
        spa_pod_builder builder = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));
        // The best first. Cameras send large pictures often enough only as JPEG.
        std::vector<const spa_pod*> params;
        if (options.screens.empty() && !options.preview) {
            params.push_back(webcamFormat(builder, true, {.width = 1920, .height = 1080}, false));
        }
        params.push_back(webcamFormat(builder, true, {.width = 1280, .height = 720}, false));
        params.push_back(webcamFormat(builder, false, {.width = 640, .height = 360}, false));
        params.push_back(webcamFormat(builder, true, {.width = 1, .height = 1}, true));
        params.push_back(webcamFormat(builder, false, {.width = 1, .height = 1}, true));
        return connect(stream, session, "daylayer-recorder", properties, kVideoEvents, PW_ID_ANY,
                       params);
    }

    bool addSound(Source source) {
        Stream& stream = streams.emplace_back();
        stream.source = source;
        pw_properties* properties =
            pw_properties_new(PW_KEY_MEDIA_TYPE, "Audio", PW_KEY_MEDIA_CATEGORY, "Capture",
                              PW_KEY_MEDIA_ROLE, "Production", nullptr);
        if (source == Source::SystemAudio) {
            pw_properties_set(properties, PW_KEY_STREAM_CAPTURE_SINK, "true");
        } else {
            aimAt(properties, options.microphone);
        }
        std::uint8_t buffer[1024];
        spa_pod_builder builder = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));
        spa_audio_info_raw info{};
        info.format = SPA_AUDIO_FORMAT_F32;
        info.rate = core::AudioMixer::kRate;
        info.channels = core::AudioMixer::kChannels;
        info.position[0] = SPA_AUDIO_CHANNEL_FL;
        info.position[1] = SPA_AUDIO_CHANNEL_FR;
        const spa_pod* const params[] = {static_cast<const spa_pod*>(
            spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat, &info))};
        return connect(stream, session, "daylayer-recorder", properties, kSoundEvents, PW_ID_ANY,
                       params);
    }

    bool addAll() {
        if (!options.screens.empty()) {
            // Takes ownership of the portal's connection.
            screens = pw_context_connect_fd(context, kRemoteFd, nullptr, 0);
            if (screens == nullptr || !addScreens()) {
                return false;
            }
        }
        if (options.webcam.empty() && !options.hasSound()) {
            return true;
        }
        session = pw_context_connect(context, nullptr, 0);
        return session != nullptr && (options.webcam.empty() || addWebcam()) &&
               (options.microphone.empty() || addSound(Source::Microphone)) &&
               (!options.systemAudio || addSound(Source::SystemAudio));
    }
};

Streams::Streams(const Options& options, Inbox& inbox)
    : m_connection(new Connection{.options = options, .inbox = inbox, .streams = {}}) {}

Streams::~Streams() {
    stop();
}

bool Streams::start() {
    Connection& c = *m_connection;
    c.loop = pw_thread_loop_new("daylayer-recorder", nullptr);
    if (c.loop == nullptr) {
        return false;
    }
    c.context = pw_context_new(pw_thread_loop_get_loop(c.loop), nullptr, 0);
    if (c.context == nullptr || pw_thread_loop_start(c.loop) < 0) {
        return false;
    }
    pw_thread_loop_lock(c.loop);
    const bool ok = c.addAll();
    pw_thread_loop_unlock(c.loop);
    return ok;
}

void Streams::stop() {
    Connection& c = *m_connection;
    if (c.loop == nullptr) {
        return;
    }
    pw_thread_loop_stop(c.loop);
    for (const Stream& stream : c.streams) {
        if (stream.stream != nullptr) {
            pw_stream_destroy(stream.stream);
        }
    }
    c.streams.clear();
    for (pw_core* core : {c.screens, c.session}) {
        if (core != nullptr) {
            pw_core_disconnect(core);
        }
    }
    if (c.context != nullptr) {
        pw_context_destroy(c.context);
    }
    pw_thread_loop_destroy(c.loop);
    c.loop = nullptr;
}

namespace {

void onGlobal(void* /*data*/, std::uint32_t /*id*/, std::uint32_t /*permissions*/, const char* type,
              std::uint32_t /*version*/, const spa_dict* props) {
    if (props == nullptr || std::string_view(type) != PW_TYPE_INTERFACE_Node) {
        return;
    }
    const auto get = [props](const char* key) {
        const char* value = spa_dict_lookup(props, key);
        return std::string(value != nullptr ? value : "");
    };
    const std::string kind = get(PW_KEY_MEDIA_CLASS);
    const bool microphone = kind.starts_with("Audio/Source");
    if (!microphone && (kind != "Video/Source" || get(PW_KEY_MEDIA_ROLE) != "Camera")) {
        return;
    }
    const std::string name = get(PW_KEY_NODE_NAME);
    std::string description = get(PW_KEY_NODE_DESCRIPTION);
    for (char& c : description) {
        c = c == '\t' || c == '\n' ? ' ' : c;
    }
    if (!name.empty() && name.find_first_of("\t\n") == std::string::npos) {
        std::printf("%s\t%s\t%s\n", microphone ? "microphone" : "webcam", name.c_str(),
                    description.empty() ? name.c_str() : description.c_str());
    }
}

constexpr pw_registry_events registryEvents() {
    pw_registry_events e{};
    e.version = PW_VERSION_REGISTRY_EVENTS;
    e.global = onGlobal;
    return e;
}

constexpr pw_core_events coreEvents() {
    pw_core_events e{};
    e.version = PW_VERSION_CORE_EVENTS;
    e.done = [](void* loop, std::uint32_t /*id*/, int /*seq*/) {
        pw_main_loop_quit(static_cast<pw_main_loop*>(loop));
    };
    e.error = [](void* loop, std::uint32_t /*id*/, int /*seq*/, int /*result*/,
                 const char* /*message*/) { pw_main_loop_quit(static_cast<pw_main_loop*>(loop)); };
    return e;
}

constexpr pw_registry_events kRegistryEvents = registryEvents();
constexpr pw_core_events kCoreEvents = coreEvents();

} // namespace

int Streams::listDevices() {
    pw_main_loop* loop = pw_main_loop_new(nullptr);
    pw_context* context = pw_context_new(pw_main_loop_get_loop(loop), nullptr, 0);
    pw_core* core = context != nullptr ? pw_context_connect(context, nullptr, 0) : nullptr;
    if (core == nullptr) {
        std::fprintf(stderr, "daylayer-recorder: cannot connect to PipeWire\n");
        return 1; // The process ends, so nothing needs freeing.
    }
    spa_hook coreListener{};
    pw_core_add_listener(core, &coreListener, &kCoreEvents, loop);
    pw_registry* registry = pw_core_get_registry(core, PW_VERSION_REGISTRY, 0);
    spa_hook registryListener{};
    pw_registry_add_listener(registry, &registryListener, &kRegistryEvents, nullptr);
    pw_core_sync(core, PW_ID_CORE, 0); // Answered after everything that exists was announced.
    pw_main_loop_run(loop);
    pw_proxy_destroy(reinterpret_cast<pw_proxy*>(registry));
    pw_core_disconnect(core);
    pw_context_destroy(context);
    pw_main_loop_destroy(loop);
    return 0;
}

} // namespace daylayer::recorder
