// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#include <time.h>
#include <fcntl.h>
#include "nbt_env.hpp"
#include "log_privacy.hpp"
#include "sdr_builder.hpp"
#include "crash_handler.hpp"
#include <sys/select.h>
#include <sys/time.h>
#include <stdlib.h>
#include "aa_session.hpp"
#include "aa_manifest.hpp"
#include "aa_control_msgs.hpp"
#include "aa_proto.hpp"
#include "aa_media_msgs.hpp"
#include "aa_step.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <vector>

namespace nbt {

static double monoS() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static uint32_t monoMs() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)ts.tv_sec * 1000u + (uint32_t)(ts.tv_nsec / 1000000);
}

// Under a second of video from a phone in an earlier session. A few are let through in case the first frames of a
// session are ever not application data. The same count ends a session that was up: once one TLS record is lost or
// damaged none of the following decrypt, so that many in a row means the stream will not recover.
static const uint32_t kMaxUndecrypted = 16;

AASession::AASession()
    : secure_(false), external_(NULL), client_fd_(-1),
      running_(0),
      thread_(0),
      disconnect_cb_(NULL),
      disconnect_user_data_(NULL),
      video_cb_(NULL),
      video_user_data_(NULL),
      config_cb_(NULL),
      config_user_data_(NULL),
      media_frames_(0),
      rx_seq_next_(0),
      rx_seq_known_(false),
      rx_records_(0),
      decrypted_any_(false),
      undecrypted_(0),
      rx_note_count_(0),
      rx_start_s_(0) {
    pthread_mutex_init(&lifecycle_mutex_, NULL);
    pthread_mutex_init(&fd_mutex_, NULL);
    pthread_mutex_init(&queue_mutex_, NULL);
    input_ready_ = false;
    cable_ = false;
    memset(av_session_, 0, sizeof(av_session_));
    pending_focus_ = 0;
    focus_native_ = false;
    video_ready_ = false;
    night_state_ = -1;
    night_started_ = false;
    pending_night_ = false;
    have_fix_ = false;
    location_started_ = false;
    pending_location_ = false;
    location_sent_ = 0;
    memset(&car_satellites_, 0, sizeof(car_satellites_));
    have_satellites_ = false;
    satellites_started_ = false;
    satellites_sent_ = 0;
    satellites_last_ms_ = 0;
    satellites_last_used_ = 0;
    car_bearing_e6_ = 0;
    have_compass_ = false;
    compass_started_ = false;
    pending_compass_ = false;
    compass_sent_ = 0;
    compass_last_ms_ = 0;
    memset(&car_speed_, 0, sizeof(car_speed_));
    have_speed_ = false;
    speed_started_ = false;
    pending_speed_ = false;
    speed_sent_ = 0;
    speed_last_ms_ = 0;
    speed_last_zero_ = false;
    mic_cb_ = NULL;
    mic_user_data_ = NULL;
    mic_open_ = false;
    mic_sent_ = 0;
    last_rx_ms_ = 0;
    ping_ms_ = phone_ms_ = early_pings_ = 0;
    ping_answered_ = false;
    screen_away_ = false;
    quiet_told_ = false;
    silent_end_ = false;
    pending_bye_ = false;
    pending_bye_reason_ = AA_BYE_REASON_QUIT;
    focus_cb_ = NULL;
    focus_user_data_ = NULL;
    nav_cb_ = NULL;
    media_cb_ = NULL;
    media_user_data_ = NULL;
    nav_user_data_ = NULL;
    aa_minor_ = 6;
    // The keys, the knob and the video focus are delivered through this pipe.
    wake_pipe_[0] = wake_pipe_[1] = -1;
    if (pipe(wake_pipe_) == 0) {
        fcntl(wake_pipe_[1], F_SETFL, fcntl(wake_pipe_[1], F_GETFL, 0) | O_NONBLOCK);
        fcntl(wake_pipe_[0], F_SETFL, fcntl(wake_pipe_[0], F_GETFL, 0) | O_NONBLOCK);
    } else {
        wake_pipe_[0] = wake_pipe_[1] = -1;
    }
}

AASession::~AASession() {
    stop();
    pthread_mutex_destroy(&fd_mutex_);
    pthread_mutex_destroy(&queue_mutex_);
    if (wake_pipe_[0] >= 0) close(wake_pipe_[0]);
    if (wake_pipe_[1] >= 0) close(wake_pipe_[1]);
    pthread_mutex_destroy(&lifecycle_mutex_);
}

void AASession::setDisconnectCallback(SessionEndedCallback cb, void* user_data) {
    disconnect_cb_ = cb;
    disconnect_user_data_ = user_data;
}

void AASession::setVideoFrameCallback(VideoFrameCallback cb, void* user_data) {
    video_cb_ = cb;
    video_user_data_ = user_data;
}

void AASession::setCodecConfigCallback(CodecConfigCallback cb, void* user_data) {
    config_cb_ = cb;
    config_user_data_ = user_data;
}

void AASession::setVideoFocusCallback(VideoFocusCallback cb, void* user_data) {
    focus_cb_ = cb;
    focus_user_data_ = user_data;
}

void AASession::setExternal(ExternalPhone* phone) {
    pthread_mutex_lock(&fd_mutex_);
    external_ = phone;
    pthread_mutex_unlock(&fd_mutex_);
}

ExternalPhone* AASession::external() const {
    pthread_mutex_t* m = const_cast<pthread_mutex_t*>(&fd_mutex_);
    pthread_mutex_lock(m);
    ExternalPhone* e = external_;
    pthread_mutex_unlock(m);
    return e;
}

void AASession::postVideoFocus(bool projected) {
    if (ExternalPhone* e = external()) { e->focus(projected); return; }
    if (wake_pipe_[1] < 0) { printf("[AASession] video focus %s not sent (no wake pipe)\n", projected ? "PROJECTED" : "NATIVE"); return; }
    pthread_mutex_lock(&queue_mutex_);
    pending_focus_ = projected ? 1 : 2;
    focus_native_ = !projected;
    pthread_mutex_unlock(&queue_mutex_);
    wakeSessionThread();
}

void AASession::postNightMode(bool night) {
    pthread_mutex_lock(&queue_mutex_);
    int v = night ? 1 : 0;
    bool changed = night_state_ != v;
    night_state_ = v;
    if (changed && night_started_) pending_night_ = true;
    bool wake = pending_night_;
    pthread_mutex_unlock(&queue_mutex_);
    if (wake) wakeSessionThread();
}

void AASession::postCarLocation(const LocationFix& fix) {
    pthread_mutex_lock(&queue_mutex_);
    car_fix_ = fix;
    have_fix_ = true;
    if (location_started_) pending_location_ = true;
    bool wake = pending_location_;
    pthread_mutex_unlock(&queue_mutex_);
    if (wake) wakeSessionThread();
}

void AASession::postCarSatellites(const SatelliteStatus& status) {
    pthread_mutex_lock(&queue_mutex_);
    car_satellites_ = status;
    have_satellites_ = true;
    pthread_mutex_unlock(&queue_mutex_);
}

void AASession::postCarCompass(int32_t bearing_e6) {
    pthread_mutex_lock(&queue_mutex_);
    car_bearing_e6_ = bearing_e6;
    have_compass_ = true;
    if (compass_started_) pending_compass_ = true;
    bool wake = pending_compass_;
    pthread_mutex_unlock(&queue_mutex_);
    if (wake) wakeSessionThread();
}

void AASession::postCarSpeed(const CarSpeedSample& speed) {
    pthread_mutex_lock(&queue_mutex_);
    car_speed_ = speed;
    have_speed_ = true;
    if (speed_started_) pending_speed_ = true;
    bool wake = pending_speed_;
    pthread_mutex_unlock(&queue_mutex_);
    if (wake) wakeSessionThread();
}

void AASession::postCarState(CarState& state, int value) {
    pthread_mutex_lock(&queue_mutex_);
    state.value = value;
    state.have = true;
    if (state.started) state.pending = true;
    bool wake = state.pending;
    pthread_mutex_unlock(&queue_mutex_);
    if (wake) wakeSessionThread();
}

void AASession::postCarGear(int aaGear) { postCarState(gear_, aaGear); }

void AASession::postCarParkingBrake(bool on) { postCarState(parking_brake_, on ? 1 : 0); }

void AASession::startCarState(CarState& state) {
    pthread_mutex_lock(&queue_mutex_);
    state.started = true;
    state.pending = false;      // the event that goes with the start carries the newest
    pthread_mutex_unlock(&queue_mutex_);
}

void AASession::resetCarState(CarState& state) {
    state.started = false;
    state.pending = false;
    state.sent = 0;
}

bool AASession::takeCarStatePending(CarState& state) {
    const bool due = state.pending && state.started;
    state.pending = false;
    return due;
}

void AASession::setNavStatusCallback(NavStatusCallback cb, void* user_data) {
    nav_cb_ = cb;
    nav_user_data_ = user_data;
}

void AASession::setMediaStatusCallback(NavStatusCallback cb, void* user_data) {
    media_cb_ = cb;
    media_user_data_ = user_data;
}

void AASession::setMicRequestCallback(MicRequestCallback cb, void* user_data) {
    mic_cb_ = cb;
    mic_user_data_ = user_data;
}

void AASession::setMicOpen(bool on) {
    pthread_mutex_lock(&queue_mutex_);
    const bool was = mic_open_;
    mic_open_ = on;
    if (!on) mic_queue_.clear();
    pthread_mutex_unlock(&queue_mutex_);
    if (on) mic_sent_ = 0;
    if ((on || was) && mic_cb_) mic_cb_(on, mic_user_data_);
}

void AASession::postMicData(const uint8_t* pcm, size_t len) {
    if (!pcm || len == 0 || len > 8192) return;
    pthread_mutex_lock(&queue_mutex_);
    const bool ok = mic_open_ && mic_queue_.size() < 64;   // about 1 s; older sound is of no use to the Assistant
    if (ok) mic_queue_.push_back(std::vector<uint8_t>(pcm, pcm + len));
    pthread_mutex_unlock(&queue_mutex_);
    if (ok) wakeSessionThread();
}

// AVInputOpenResponse 0x8006 {session=1, value=2 (0 = OK)} (aasdk / openauto).
bool AASession::sendMicOpenResponse(uint8_t channel) {
    uint8_t plain[6] = { 0x80, 0x06, 0x08, 0x00, 0x10, 0x00 };
    std::vector<uint8_t> enc;
    if (!cryptor_.encrypt(plain, sizeof(plain), enc)) return false;
    return sendFrame(channel, 0x0B, &enc[0], enc.size());
}

// AV_MEDIA_WITH_TIMESTAMP_INDICATION 0x0000: 8-byte big-endian timestamp (us, monotonic) + PCM, on ch 14.
bool AASession::sendMicFrame(const std::vector<uint8_t>& pcm) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    uint64_t us = (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000);
    std::vector<uint8_t>& msg = mic_message_scratch_;
    msg.clear();
    msg.reserve(pcm.size() + 10);
    msg.push_back(0x00);
    msg.push_back(0x00);
    for (int i = 7; i >= 0; --i) msg.push_back((uint8_t)((us >> (i * 8)) & 0xFF));
    msg.insert(msg.end(), pcm.begin(), pcm.end());
    std::vector<uint8_t> enc;
    if (!cryptor_.encrypt(&msg[0], msg.size(), enc)) return false;
    return sendFrame(14, 0x0B, &enc[0], enc.size());
}

// Wall clock in ns, like the DHU's getCurrentNanos() (gettimeofday): the clock of Ack field 3.
static uint64_t wallNs() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000000ull + (uint64_t)tv.tv_usec * 1000ull;
}

void AASession::wakeSessionThread() {
    if (wake_pipe_[1] >= 0) {
        char b = 1;
        ssize_t w = write(wake_pipe_[1], &b, 1);
        (void)w;
    }
}

// QNX 6.5 / GCC 4.4 ARM libgcc has no atomic builtins, so the running flag is guarded by
// fd_mutex_ (never held across any other lock or blocking call).
bool AASession::isRunning() const {
    pthread_mutex_t* m = const_cast<pthread_mutex_t*>(&fd_mutex_);
    pthread_mutex_lock(m);
    bool r = (running_ != 0);
    pthread_mutex_unlock(m);
    return r;
}

void AASession::setRunning(bool v) {
    pthread_mutex_lock(&fd_mutex_);
    running_ = v ? 1 : 0;
    pthread_mutex_unlock(&fd_mutex_);
}

bool AASession::exchangeRunningOff() {
    pthread_mutex_lock(&fd_mutex_);
    bool was = (running_ != 0);
    running_ = 0;
    pthread_mutex_unlock(&fd_mutex_);
    return was;
}

void AASession::wakeSession() {
    pthread_mutex_lock(&fd_mutex_);
    if (client_fd_ >= 0) {
        shutdown(client_fd_, SHUT_RDWR);   // wakes a recv()/send() blocked in the session thread
    }
    pthread_mutex_unlock(&fd_mutex_);
}

void AASession::releaseSocket() {
    pthread_mutex_lock(&fd_mutex_);
    int fd = client_fd_;
    client_fd_ = -1;
    pthread_mutex_unlock(&fd_mutex_);
    if (fd >= 0) {
        shutdown(fd, SHUT_RDWR);
        close(fd);
    }
}

size_t AASession::reassemblyHeld() const {
    size_t held = 0;   // capacity: a buffer keeps its memory after clear()
    for (std::map<uint8_t, std::vector<uint8_t> >::const_iterator i = reassembly_.begin(); i != reassembly_.end(); ++i)
        held += i->second.capacity();
    return held;
}

bool AASession::start(int client_fd) {
    pthread_mutex_lock(&lifecycle_mutex_);

    // Tear down any previous session first (phone reconnected before we noticed it left, or
    // the previous one ended on its own and was never reaped): wake it, then join.
    // Clearing the flag before the join makes finishSession skip its callback, so a session
    // that was still running is cleaned up here. A session that already ended has already run it.
    bool live = isRunning();
    setRunning(false);
    wakeSession();
    if (thread_) {
        pthread_join(thread_, NULL);
        thread_ = 0;
    }
    releaseSocket();   // normally already done by the session thread; harmless if not
    if (live && disconnect_cb_) disconnect_cb_(disconnect_user_data_);

    // A phone that is gone takes nothing any more: with the microphone open the buffer is soon full, and this thread, which
    // also looks at the silence, would wait in send() for minutes.
    if (const uint32_t limit = rxTimeoutMs()) {
        struct timeval tv;
        tv.tv_sec = limit / 1000u;
        tv.tv_usec = (limit % 1000u) * 1000u;
        setsockopt(client_fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    }
    pthread_mutex_lock(&fd_mutex_);
    client_fd_ = client_fd;
    pthread_mutex_unlock(&fd_mutex_);
    reassembly_.clear();
    reassembly_total_.clear();
    reassembly_wire_.clear();
    cryptor_.cleanup();   // the last phone's handshake does not count for this one
    plain_told_ = false;
    sps_pps_cache_.clear();
    pthread_mutex_lock(&queue_mutex_);
    input_ready_ = false;
    key_queue_.clear();
    pending_focus_ = 0;
    focus_native_ = false;
    video_ready_ = false;
    night_started_ = false;
    pending_night_ = false;
    location_started_ = false;
    pending_location_ = false;
    compass_started_ = false;
    pending_compass_ = false;
    speed_started_ = false;
    pending_speed_ = false;
    resetCarState(gear_);
    resetCarState(parking_brake_);
    mic_open_ = false;
    mic_queue_.clear();
    pending_bye_ = false;
    pending_bye_reason_ = AA_BYE_REASON_QUIT;
    pthread_mutex_unlock(&queue_mutex_);
    mic_sent_ = 0;
    location_sent_ = 0;
    satellites_started_ = false;
    satellites_sent_ = 0;
    compass_sent_ = 0;
    compass_last_ms_ = 0;
    speed_sent_ = 0;
    speed_last_zero_ = false;
    media_frames_ = 0;
    rx_seq_next_ = 0;
    rx_seq_known_ = false;
    rx_records_ = 0;
    decrypted_any_ = false;
    ping_ms_ = phone_ms_ = early_pings_ = 0;
    ping_answered_ = false;
    screen_away_ = false;
    quiet_told_ = false;
    silent_end_ = false;
    secure_ = false;
    undecrypted_ = 0;
    rx_note_count_ = 0;
    rx_start_s_ = monoS();
    memset(av_session_, 0, sizeof(av_session_));
    setRunning(true);

    if (pthread_create(&thread_, NULL, &AASession::sessionThreadStub, this) != 0) {
        perror("[AASession] Failed to spawn session thread");
        setRunning(false);
        releaseSocket();
        thread_ = 0;
        pthread_mutex_unlock(&lifecycle_mutex_);
        return false;
    }

    pthread_mutex_unlock(&lifecycle_mutex_);
    return true;
}

void AASession::stop() {
    pthread_mutex_lock(&lifecycle_mutex_);
    setRunning(false);
    wakeSession();
    // Always reap the thread, also when the session ended on its own: otherwise its
    // resources leak. The session thread closes the socket as it exits.
    if (thread_) {
        pthread_join(thread_, NULL);
        thread_ = 0;
    }
    releaseSocket();
    pthread_mutex_unlock(&lifecycle_mutex_);
}

bool AASession::byeAndWait(uint32_t wait_ms, int reason) {
    if (!isRunning()) return true;
    pthread_mutex_lock(&queue_mutex_);
    pending_bye_ = true;
    pending_bye_reason_ = reason;
    pthread_mutex_unlock(&queue_mutex_);
    wakeSessionThread();
    for (uint32_t waited = 0; waited < wait_ms && isRunning(); waited += 10) usleep(10000);
    return !isRunning();
}

bool AASession::sendByeRequest(int reason) {
    const std::vector<uint8_t> plain = aaByeByeRequest(reason);
    std::vector<uint8_t> enc;
    return cryptor_.encrypt(&plain[0], plain.size(), enc) && sendFrame(0x00, 0x0B, &enc[0], enc.size());
}

void AASession::noteRx(uint8_t channel, uint8_t flags, uint16_t length) {
    RxNote& n = rx_notes_[rx_note_count_ % kRxNotes];
    n.t = monoS() - rx_start_s_;
    n.channel = channel;
    n.flags = flags;
    n.length = length;
    n.msg_id = 0xFFFF;   // not known until decrypted and complete
    ++rx_note_count_;
}

void AASession::noteRxMsg(uint16_t msg_id) {
    if (rx_note_count_) rx_notes_[(rx_note_count_ - 1) % kRxNotes].msg_id = msg_id;
}

void AASession::dumpRxNotes() {
    uint32_t first = rx_note_count_ > kRxNotes ? rx_note_count_ - kRxNotes : 0;
    printf("[AASession] last %u of %u frames from the phone (s since the session started):\n",
           (unsigned)(rx_note_count_ - first), (unsigned)rx_note_count_);
    for (uint32_t i = first; i < rx_note_count_; ++i) {
        const RxNote& n = rx_notes_[i % kRxNotes];
        if (n.msg_id == 0xFFFF)
            printf("            +%.3f ch %u flags 0x%02X len %u\n", n.t, n.channel, n.flags, n.length);
        else
            printf("            +%.3f ch %u flags 0x%02X len %u msg 0x%04X\n", n.t, n.channel, n.flags, n.length,
                   n.msg_id);
    }
}

void AASession::checkRxRecord(uint8_t channel, uint8_t flags, const std::vector<uint8_t>& payload) {
    ++rx_records_;
    if (payload.size() < 13) {
        printf("[AASession] TLS record %u on ch %u: only %u bytes\n", rx_records_, channel, (unsigned)payload.size());
        return;
    }
    const uint8_t* p = &payload[0];
    unsigned type = p[0];
    unsigned rlen = ((unsigned)p[3] << 8) | p[4];
    uint64_t seq = 0;
    for (int i = 5; i < 13; ++i) seq = (seq << 8) | p[i];
    bool odd = type != 0x17 || p[1] != 0x03 || p[2] != 0x03 || rlen + 5 != payload.size();
    bool jump = rx_seq_known_ && seq != rx_seq_next_;
    if (odd || jump || (rx_records_ <= 32 && nbt::logVerbose())) {
        char note[64] = "";
        if (jump) snprintf(note, sizeof(note), " SEQUENCE JUMP (expected %llu)", (unsigned long long)rx_seq_next_);
        else if (odd) snprintf(note, sizeof(note), " UNEXPECTED HEADER");
        printf("[AASession] TLS record %u ch %u flags 0x%02X: type 0x%02X ver %02X%02X len %u (frame %u), seq %llu%s\n",
               rx_records_, channel, flags, type, p[1], p[2], rlen, (unsigned)payload.size(), (unsigned long long)seq,
               note);
    }
    rx_seq_next_ = seq + 1;
    rx_seq_known_ = true;
}

void* AASession::sessionThreadStub(void* arg) {
    reinterpret_cast<AASession*>(arg)->sessionLoop();
    return NULL;
}

// NBT_RX_TIMEOUT_S: seconds of total silence from the phone after which the session is
// considered dead (wireless phones can vanish without closing the socket). 0 = off.
uint32_t AASession::rxTimeoutMs() const {
    static uint32_t cached[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
    if (cached[cable_] == 0xFFFFFFFFu) {
        const char* e = getenv("NBT_RX_TIMEOUT_S");
        // Default 5 s (PR #66; 2 s since v1.6.6, 6 s before): on a slower head unit (F22, NBTevo_N18032I) 2 s ended
        // sessions on brief wireless gaps. The phone pings exactly once a second (car log 2026-10-24: 78 pings, max gap
        // 1.005 s) and sends ch12 status every second even while iDrive owns the screen, so silence still means the
        // Wi-Fi link is gone: without a timeout a sudden drop never ended the session (no RST arrives) and the last
        // frame stayed on screen. It is checked each time select returns, at least once a second, so the real cut-off
        // is 5-6 s.
        // By cable 15 s, as the NBT's 2.3: a pulled cable ends the session at once by itself, so silence there is only a
        // slow phone, and 5 s ended sessions that would have gone on. Over the cable a phone need not ping (a car's
        // log, 2026-12-31): askSilentPhone() and silenceEnds() see to that.
        // NBT_RX_TIMEOUT_S=0 disables.
        cached[cable_] = (e && *e) ? (uint32_t)atoi(e) * 1000u : cable_ ? 15000u : 5000u;
    }
    return cached[cable_];
}

#ifndef NBT_HANDSHAKE_S
#define NBT_HANDSHAKE_S 30   // a host test has less time
#endif
enum { kHandshakeS = NBT_HANDSHAKE_S };

// By cable, while iDrive has the screen, a phone without music and without a route sends nothing at all: no picture, no media
// state, no directions, and no ping (log of an F36, 2026-12-31: three healthy sessions ended after 15 s with reverse or the
// parking view on the screen, and the phone, still in the old session, took no new one). So we ask: PingRequest {timestamp=1},
// plain like the phone's own, and its answer counts like any other byte. And early on, while the phone still sends something: whether it
// answers pings has to be known before it may die in the middle of a song (silenceEnds).
void AASession::askSilentPhone(bool nothing_waits) {
    enum { MSG_PING_REQUEST = 0x000B, F_TIMESTAMP = 1, kAskAfterMs = 4000, kAskEveryMs = 3000, kEarlyAfterMs = 3000, kEarlyPings = 5 };
    if (!cable_ || !decrypted_any_ || !cryptor_.isHandshakeComplete()) return;
    const uint32_t now = monoMs();
    if (!phone_ms_) phone_ms_ = now ? now : 1u;      // never in the future: the differences below would wrap
    const bool early = !ping_answered_ && early_pings_ < kEarlyPings && now - phone_ms_ >= kEarlyAfterMs;
    const bool silent = nothing_waits && now - last_rx_ms_ >= kAskAfterMs;
    if ((!early && !silent) || (ping_ms_ && now - ping_ms_ < kAskEveryMs)) return;
    if (early) ++early_pings_;
    ping_ms_ = now ? now : 1u;
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    proto::ProtoWriter ping(MSG_PING_REQUEST);
    ping.unsignedInteger(F_TIMESTAMP, (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000));
    sendFrame(0x00, 0x03, &ping.bytes()[0], ping.bytes().size());
}

// Whether a phone that has not answered our pings either is gone is only known when it has answered one before. Until then its
// silence behind iDrive's screen says nothing; a pulled cable ends the session by itself.
bool AASession::silenceEnds() {
    if (cable_ && screen_away_ && !ping_answered_ && cryptor_.isHandshakeComplete()) {
        if (!quiet_told_) printf("[AASession] No data from phone while iDrive has the screen: by cable the session stays.\n");
        quiet_told_ = true;
        return false;
    }
    silent_end_ = cable_ && decrypted_any_;
    return true;
}

bool AASession::readExact(uint8_t* buffer, size_t length) {
    size_t total = 0;
    const uint32_t limit_ms = rxTimeoutMs();
    const bool have_wake = wake_pipe_[0] >= 0;
    const bool need_select = (limit_ms != 0) || have_wake;
    while (total < length && isRunning()) {
        int fd = client_fd_;
        if (fd < 0) return false;
        if (need_select) {
            fd_set rf;
            FD_ZERO(&rf);
            FD_SET(fd, &rf);
            int maxfd = fd;
            if (have_wake) {
                FD_SET(wake_pipe_[0], &rf);
                if (wake_pipe_[0] > maxfd) maxfd = wake_pipe_[0];
            }
            const uint32_t tick_ms = periodicTickMs();
            struct timeval tv;
            tv.tv_sec = tick_ms / 1000u;
            tv.tv_usec = (tick_ms % 1000u) * 1000u;
            int r = select(maxfd + 1, &rf, NULL, NULL, &tv);
            if (r < 0) {
                if (errno == EINTR) continue;
                return false;
            }
            const bool readable = r > 0 && FD_ISSET(fd, &rf);
            const bool woke = r > 0 && have_wake && FD_ISSET(wake_pipe_[0], &rf);
            // Timed from the last byte and not counted in select timeouts, because other threads wake this one at any
            // rate. Only with nothing waiting: after a stall on this thread, the phone's bytes may be queued unread.
            if (!readable && limit_ms) {
                const uint32_t silent_ms = monoMs() - last_rx_ms_;
                if (silent_ms >= limit_ms && silenceEnds()) {
                    printf("[AASession] No data from phone for %u s: treating session as dead.\n",
                           (unsigned)(silent_ms / 1000));
                    dumpRxNotes();
                    return false;
                }
                askSilentPhone(true);
            }
            // A phone is through with TLS in a second or two. Whoever only keeps the connection busy does not hold the car.
            if (!cryptor_.isHandshakeComplete() && monoS() - rx_start_s_ > kHandshakeS) {
                printf("[AASession] No TLS handshake in %d s: this is no Android Auto phone, the connection ends.\n", kHandshakeS);
                return false;
            }
            if (woke) {
                char junk[64];
                while (read(wake_pipe_[0], junk, sizeof(junk)) > 0) { }
                drainQueue();
            }
            if (r == 0 || woke) drainPeriodic();
            if (!readable) continue;
        }
        ssize_t n = recv(fd, buffer + total, length - total, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            return false;
        }
        total += static_cast<size_t>(n);
        last_rx_ms_ = monoMs();
    }
    return total == length;
}

static void putVar(std::vector<uint8_t>& o, uint64_t v) { proto::putVarint(o, v); }

void AASession::postKeyEvent(uint32_t keycode, bool down) {
    if (ExternalPhone* e = external()) { e->key(keycode, down); return; }
    KeyOut k; k.keycode = keycode; k.down = down ? 1 : 0; k.delta = 0; k.rel = false;
    pthread_mutex_lock(&queue_mutex_);
    bool ok = input_ready_ && key_queue_.size() < 64;
    if (ok) key_queue_.push_back(k);
    pthread_mutex_unlock(&queue_mutex_);
    if (!ok) {
        static int drops = 0;
        if (++drops <= 5) printf("[AASession] key %u %s dropped (input channel not bound)\n", keycode, down ? "down" : "up");
        return;
    }
    wakeSessionThread();
}

void AASession::postRelativeEvent(uint32_t keycode, int delta) {
    if (ExternalPhone* e = external()) { e->turn(keycode, delta); return; }
    KeyOut k; k.keycode = keycode; k.down = 0; k.delta = delta; k.rel = true;
    pthread_mutex_lock(&queue_mutex_);
    bool ok = input_ready_ && key_queue_.size() < 64;
    if (ok) {
        // Coalesce consecutive rotary steps that have not been sent yet.
        if (!key_queue_.empty() && key_queue_.back().rel && key_queue_.back().keycode == keycode) key_queue_.back().delta += delta;
        else key_queue_.push_back(k);
    }
    pthread_mutex_unlock(&queue_mutex_);
    if (!ok) {
        static int drops = 0;
        if (++drops <= 5) printf("[AASession] rotary %d dropped (input channel not bound)\n", delta);
        return;
    }
    wakeSessionThread();
}

// InputEventIndication (0x8001) on input channel 7 (aasdk InputEventIndication):
//   key:      {1: timestamp(us), 4: ButtonEvents{1: ButtonEvent{1: scan_code, 2: is_pressed, 3: meta=0, 4: long_press=0}}}
//   relative: {1: timestamp(us), 6: RelativeInputEvents{1: RelativeInputEvent{1: scan_code, 2: delta (int32)}}}
bool AASession::sendKeyEvent(const KeyOut& k) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    uint64_t us = (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000);
    std::vector<uint8_t> ev;
    ev.push_back(0x08); putVar(ev, k.keycode);
    if (k.rel) {
        ev.push_back(0x10); putVar(ev, (uint64_t)(int64_t)k.delta);   // int32 negative -> 10-byte varint
    } else {
        ev.push_back(0x10); putVar(ev, k.down ? 1 : 0);
        ev.push_back(0x18); putVar(ev, 0);
        ev.push_back(0x20); putVar(ev, 0);
    }
    std::vector<uint8_t> list;
    list.push_back(0x0A); putVar(list, ev.size());
    list.insert(list.end(), ev.begin(), ev.end());
    std::vector<uint8_t> msg;
    msg.push_back(0x80); msg.push_back(0x01);
    msg.push_back(0x08); putVar(msg, us);
    msg.push_back(k.rel ? 0x32 : 0x22); putVar(msg, list.size());
    msg.insert(msg.end(), list.begin(), list.end());
    std::vector<uint8_t> enc;
    if (!cryptor_.encrypt(&msg[0], msg.size(), enc)) return false;
    return sendFrame(7, 0x0B, &enc[0], enc.size());
}

void AASession::drainQueue() {
    std::vector<KeyOut> keys;
    pthread_mutex_lock(&queue_mutex_);
    keys.swap(key_queue_);
    const int focus = video_ready_ ? pending_focus_ : 0;   // before, the phone has no channel to take it on: its setup is answered with it
    if (focus) pending_focus_ = 0;
    bool night = pending_night_ && night_started_;
    pending_night_ = false;
    bool location = pending_location_ && location_started_;
    pending_location_ = false;
    bool compass = pending_compass_ && compass_started_;
    pending_compass_ = false;
    bool speed = pending_speed_ && speed_started_;
    pending_speed_ = false;
    bool gear = takeCarStatePending(gear_);
    bool parking_brake = takeCarStatePending(parking_brake_);
    std::vector<std::vector<uint8_t> > mic;
    mic.swap(mic_queue_);
    bool bye = pending_bye_;
    const int bye_reason = pending_bye_reason_;
    pending_bye_ = false;
    pthread_mutex_unlock(&queue_mutex_);
    if (bye) {   // nothing queued matters any more
        printf("[AASession] >>> ByeByeRequest (reason %d%s) to the phone: %s\n", bye_reason,
               bye_reason == AA_BYE_REASON_DEVICE_SWITCH ? " = device switch" : bye_reason == AA_BYE_REASON_QUIT ? " = quit" : "",
               sendByeRequest(bye_reason) ? "sent" : "not sent");
        return;
    }
    for (size_t i = 0; i < mic.size(); ++i) {
        if (!sendMicFrame(mic[i])) { printf("[AASession] mic -> phone: SEND FAILED\n"); break; }
        if ((mic_sent_++ % 250) == 0) printf("[AASession] mic -> phone: %u chunks sent (%u bytes each)\n", mic_sent_, (unsigned)mic[i].size());
    }
    if (night && !sendSensorEvent(10)) printf("[AASession] NIGHT_MODE event: SEND FAILED\n");
    if (location && !sendSensorEvent(1)) printf("[AASession] LOCATION event: SEND FAILED\n");
    if (compass && !sendSensorEvent(2)) printf("[AASession] COMPASS event: SEND FAILED\n");
    if (speed && !sendSensorEvent(3)) printf("[AASession] CAR_SPEED event: SEND FAILED\n");
    if (gear && !sendSensorEvent(8)) printf("[AASession] GEAR event: SEND FAILED\n");
    if (parking_brake && !sendSensorEvent(7)) printf("[AASession] PARKING_BRAKE event: SEND FAILED\n");
    if (focus) {
        bool ok = sendVideoFocusIndication(6, focus == 1, true);
        if (screen_away_ && focus == 1) last_rx_ms_ = monoMs();   // its pictures are due from now on: the silence before does not count
        screen_away_ = focus != 1;
        printf("[AASession] video focus -> phone: %s (unrequested) %s\n", focus == 1 ? "FOCUSED/projected" : "UNFOCUSED/native", ok ? "sent" : "SEND FAILED");
    }
    for (size_t i = 0; i < keys.size(); ++i) {
        bool ok = sendKeyEvent(keys[i]);
        if (keys[i].rel)
            printf("[AASession] rotary -> phone: key=%u delta=%d (%s)\n", keys[i].keycode, keys[i].delta, ok ? "sent" : "SEND FAILED");
        else
            printf("[AASession] key -> phone: key=%u %s (%s)\n", keys[i].keycode, keys[i].down ? "down" : "up", ok ? "sent" : "SEND FAILED");
        if (!ok) return;
    }
}

bool AASession::sendBindingResponse(uint8_t channel) {
    uint8_t resp[4] = { 0x80, 0x03, 0x08, 0x00 };      // BindingResponse{status = SUCCESS}
    std::vector<uint8_t> enc;
    if (!cryptor_.encrypt(resp, sizeof(resp), enc)) return false;
    return sendFrame(channel, 0x0B, &enc[0], enc.size());
}

bool AASession::sendAll(const uint8_t* data, size_t length) {
    size_t total = 0;
    while (total < length && isRunning()) {
        int fd = client_fd_;
        if (fd < 0) return false;
        ssize_t n = send(fd, data + total, length - total, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                silent_end_ = cable_ && decrypted_any_;   // as in silenceEnds(). Before the shutdown, which wakes the reader: any thread sends
                printf("[AASession] The phone has taken nothing for %u s: treating session as dead.\n", (unsigned)(rxTimeoutMs() / 1000));
            }
            shutdown(fd, SHUT_RDWR);   // part of a frame may be out: nothing can follow it, and the reader ends the session
            return false;
        }
        total += static_cast<size_t>(n);
    }
    return total == length;
}

bool AASession::sendFrame(uint8_t channel, uint8_t flags, const uint8_t* payload, size_t length) {
    if (length > 0xFFFFU || (length > 0 && !payload)) return false;
    std::vector<uint8_t>& frame = send_frame_scratch_;
    frame.resize(length + 4);
    frame[0] = channel;
    frame[1] = flags;
    frame[2] = static_cast<uint8_t>((length >> 8) & 0xFF);
    frame[3] = static_cast<uint8_t>(length & 0xFF);
    if (length) memcpy(&frame[4], payload, length);
    return sendAll(&frame[0], frame.size());
}

bool AASession::sendSslHandshake(const std::vector<uint8_t>& tls_bytes) {
    if (tls_bytes.empty()) return true;

    // Control Message ID 0x0003 (MESSAGE_SSL_HANDSHAKE)
    std::vector<uint8_t> payload;
    payload.reserve(tls_bytes.size() + 2);
    payload.push_back(0x00);
    payload.push_back(0x03);
    payload.insert(payload.end(), tls_bytes.begin(), tls_bytes.end());

    return sendFrame(0x00, 0x03, &payload[0], payload.size());
}

bool AASession::sendAuthComplete() {
    // Control Message ID 0x0004 (MESSAGE_AUTH_COMPLETE)
    // Per canonical aasdk specification (ControlServiceChannel.cpp:65):
    // AUTH_COMPLETE is transmitted as messenger::EncryptionType::PLAIN (Flags = 0x03)!
    // Protobuf payload: 08 00 (field 1 = 0, status SUCCESS)
    uint8_t auth_payload[4] = { 0x00, 0x04, 0x08, 0x00 };
    printf("[AASession] Sent AuthCompleteNotification (Flags=0x03, 4 bytes).\n");
    return sendFrame(0x00, 0x03, auth_payload, sizeof(auth_payload));
}

bool AASession::sendServiceDiscoveryResponse() {
    // Control Message ID 0x0006 (MESSAGE_SERVICE_DISCOVERY_RESPONSE)
    // Starts from the manifest Google's reference Desktop Head Unit (DHU) advertises, including all 9 mandatory
    // channels: Video, Media Audio, Speech, System Audio, Input (touch/rotary), Sensors, Mic, and Nav.
    // The head unit identifies as the car on every transport (override with NBT_CAR_* / NBT_HU_* env).
    SdrIdentity ident;
    ident.loadEnv();
    printf("[AASession] ServiceDiscovery identity: %s %s %s (BT channel: %s)\n",
           ident.carMake.c_str(), ident.carModel.c_str(), ident.carYear.c_str(),
           ident.btAdapterAddress.empty() ? "none" : ident.btAdapterAddress.c_str());
    const ServiceDiscovery manifest = sessionManifest(ident);
    const std::vector<uint8_t> sdr = serializeManifest(manifest);
    std::vector<uint8_t> plain_sdr;
    plain_sdr.push_back(0x00);
    plain_sdr.push_back(0x06); // Message ID: 6 (ServiceDiscoveryResponse)
    plain_sdr.insert(plain_sdr.end(), sdr.begin(), sdr.end());

    std::vector<uint8_t> encrypted_payload;
    if (cryptor_.encrypt(&plain_sdr[0], plain_sdr.size(), encrypted_payload)) {
        printf("[AASession] >>> Sent Google DHU ServiceDiscoveryResponse (%u bytes: All Channels, Audio, Video, Sensors, Input)!\n",
               static_cast<unsigned int>(encrypted_payload.size()));
        return sendFrame(0x00, 0x0B, &encrypted_payload[0], encrypted_payload.size());
    }
    return false;
}

bool AASession::sendAvSetupResponse(uint8_t channel, uint8_t window) {
    // AVChannelSetupResponse: media_status=OK(2), max_unacked=window, configs[0]=0.
    uint8_t plain[8] = { 0x80, 0x03, 0x08, 0x02, 0x10, window, 0x18, 0x00 };
    std::vector<uint8_t> enc;
    if (cryptor_.encrypt(plain, sizeof(plain), enc)) {
        printf("[AASession] >>> Sent AV SETUP_RESPONSE on Channel %u (max_unacked=%u)!\n", channel, window);
        return sendFrame(channel, 0x0B, &enc[0], enc.size());
    }
    return false;
}

bool AASession::sendVideoFocusIndication(uint8_t channel, bool focused, bool unrequested) {
    // VideoFocusIndication {focus_mode=1: FOCUSED(1) / UNFOCUSED(2), unrequested=2}
    uint8_t plain[6] = { 0x80, 0x08, 0x08, (uint8_t)(focused ? 0x01 : 0x02), 0x10, (uint8_t)(unrequested ? 1 : 0) };
    std::vector<uint8_t> enc;
    if (cryptor_.encrypt(plain, sizeof(plain), enc)) {
        printf("[AASession] >>> Sent VideoFocusIndication (%s%s) on Channel %u!\n", focused ? "FOCUSED" : "UNFOCUSED",
               unrequested ? ", unrequested" : "", channel);
        return sendFrame(channel, 0x0B, &enc[0], enc.size());
    }
    return false;
}

bool AASession::sendAvMediaAck(uint8_t channel, uint64_t rx_wall_ns) {
    // AVMediaAckIndication {session=1, value=2 (frames acked), receive_time=3}: the session must be the one the phone
    // gave in this channel's START_INDICATION. It is 0 for the first start (video, media) but a stream that is stopped
    // and restarted (navigation guidance, assistant) gets a new id; acking with 0 then leaves the phone's
    // "max unacked" window full and the stream stalls.
    const std::vector<uint8_t> plain = aaMediaAck(av_session_[channel & 31], 1, rx_wall_ns ? &rx_wall_ns : NULL,
                                                  rx_wall_ns ? 1 : 0);
    std::vector<uint8_t> enc;
    if (cryptor_.encrypt(&plain[0], plain.size(), enc)) {
        return sendFrame(channel, 0x0B, &enc[0], enc.size());
    }
    return false;
}

bool AASession::sendAudioFocusResponse(uint8_t focus_state) {
    uint8_t plain[4] = { 0x00, 0x13, 0x08, focus_state };
    std::vector<uint8_t> enc;
    if (cryptor_.encrypt(plain, sizeof(plain), enc)) {
        printf("[AASession] >>> Sent AudioFocusResponse (state=%u)!\n", focus_state);
        return sendFrame(0x00, 0x0B, &enc[0], enc.size());
    }
    return false;
}

// ---- Sensor channel (AA channel 1) -------------------------------------------
// Wire layout (aasdk): SensorStartRequest 0x8001 {sensor_type=1 varint, min_period=2},
// SensorStartResponse 0x8002 {status=1}, SensorEventIndication 0x8003 with repeated
// NightMode night_mode=10 {is_night=1} and DrivingStatus driving_status=13 {status=1}. LocationData location_data=1,
// CompassData compass_data=2, CarSpeedData car_speed=3, ParkingBrakeData parking_brake=7, GearData gear=8 and
// GpsSatelliteData gps_satellite=21 are built in aa_sensor_msg.hpp, from what the car says (car/gps, car/vehicle).
// Env: NBT_NIGHT_MODE (0/1, default 0), NBT_DRIVING_STATUS (0=unrestricted, default 0).
using proto::pbFirstVarint;

// SensorStartRequest min_update_period (field 2, int64). DHU r2.1 treats -1 as "do not send", and otherwise sends each
// report as it comes. Here it is only logged, to see what the phone asks for. False: the field is absent.
static bool pbSensorPeriod(const std::vector<uint8_t>& d, size_t off, int64_t& out) {
    enum { F_MIN_PERIOD = 2 };
    uint64_t v;
    if (off >= d.size() || !proto::pbFindVarint(&d[off], d.size() - off, F_MIN_PERIOD, v)) return false;
    out = (int64_t)v;
    return true;
}

bool AASession::sendSensorStartResponse(uint8_t channel, bool ok) {
    uint8_t plain[4] = { 0x80, 0x02, 0x08, (uint8_t)(ok ? 0x00 : 0x01) };
    std::vector<uint8_t> enc;
    if (cryptor_.encrypt(plain, sizeof(plain), enc)) {
        return sendFrame(channel, 0x0B, &enc[0], enc.size());
    }
    return false;
}

// ---- Bluetooth channel (AA channel 15) ---------------------------------------------------------------------------
// Call audio never runs over Android Auto: it is Bluetooth HFP between the phone and the car (HUIG 1.3, "Setting Up
// Bluetooth"). The channel exists so the phone learns the car's adapter (BluetoothPairingRequest -> our
// BluetoothPairingResponse) and then connects HFP to it. Wire layout (HUIG, aasdk, open-android-auto):
//   request 0x8001 {phone_address = 1 string, pairing_method = 2 enum, phone_name = 3 string}  (phone -> HU)
//   response 0x8002 {status = 1 int32 (0 = OK), already_paired = 2 bool}                       (HU -> phone)
// With already_paired the phone skips pairing and connects HFP when both sides hold the link key, which is the case
// for every phone that was ever paired with the car (the normal state on this head unit).
bool AASession::sendBluetoothPairingResponse(uint8_t channel, bool alreadyPaired) {
    uint8_t plain[6] = { 0x80, 0x02, 0x08, 0x00, 0x10, (uint8_t)(alreadyPaired ? 0x01 : 0x00) };
    std::vector<uint8_t> enc;
    if (cryptor_.encrypt(plain, sizeof(plain), enc)) {
        return sendFrame(channel, 0x0B, &enc[0], enc.size());
    }
    return false;
}

bool AASession::sendSensorEvent(uint32_t sensor_type) {
    std::vector<uint8_t> plain;
    plain.push_back(0x80); plain.push_back(0x03);
    if (sensor_type == 10) { // NIGHT_MODE
        const char* e = getenv("NBT_NIGHT_MODE");
        uint8_t night;
        const char* src;
        if (e && (e[0] == '0' || e[0] == '1')) { night = (e[0] == '1') ? 1 : 0; src = "NBT_NIGHT_MODE"; }
        else {
            pthread_mutex_lock(&queue_mutex_);
            int s = night_state_;
            pthread_mutex_unlock(&queue_mutex_);
            night = s > 0 ? 1 : 0;
            src = s < 0 ? "car state unknown yet: day" : "car day/night";
        }
        plain.push_back(0x52); plain.push_back(0x02); plain.push_back(0x08); plain.push_back(night);
        printf("[AASession] >>> Sensor NIGHT_MODE event (is_night=%u, %s)\n", night, src);
    } else if (sensor_type == 13) { // DRIVING_STATUS
        const char* e = getenv("NBT_DRIVING_STATUS");
        uint8_t st = e ? (uint8_t)atoi(e) : 0;
        plain.push_back(0x6A); plain.push_back(0x02); plain.push_back(0x08); plain.push_back(st);
        printf("[AASession] >>> Sensor DRIVING_STATUS event (status=%u)\n", st);
    } else if (sensor_type == 1) { // LOCATION: the newest position (postCarLocation)
        pthread_mutex_lock(&queue_mutex_);
        bool have = have_fix_;
        LocationFix f = car_fix_;
        pthread_mutex_unlock(&queue_mutex_);
        if (!have || !locationFresh(f, monoMs())) {
            printf("[AASession] >>> Sensor LOCATION: no recent car GPS fix (sent when one arrives)\n");
            return true;
        }
        buildLocationEvent(f, plain);
        if (location_sent_++ % 60 == 0)
            printf("[AASession] >>> Sensor LOCATION event #%u (%s, accuracy %.1f m, speed %.2f m/s%s, bearing %.1f%s, "
                   "altitude %.1f m%s)\n",
                   location_sent_, nbt::logPosition(f.lat_e7, f.lon_e7).c_str(), f.accuracy_e3 / 1000.0, f.speed_e3 / 1000.0,
                   f.has_speed ? "" : " not sent", f.bearing_e6 / 1e6, f.has_bearing ? "" : " not sent",
                   f.altitude_e2 / 100.0, f.has_altitude ? "" : " not sent");
    } else if (sensor_type == 2) { // COMPASS: the newest heading (postCarCompass)
        pthread_mutex_lock(&queue_mutex_);
        bool have = have_compass_;
        int32_t bearing_e6 = car_bearing_e6_;
        pthread_mutex_unlock(&queue_mutex_);
        if (!have) {
            printf("[AASession] >>> Sensor COMPASS: no heading from the car yet (sent when one arrives)\n");
            return true;
        }
        buildCompassEvent(bearing_e6, plain);
        // Set before sending: a failing send must not run again on every pass of the session loop.
        compass_last_ms_ = monoMs();
        if (compass_sent_++ % 60 == 0)
            printf("[AASession] >>> Sensor COMPASS event #%u (bearing %.1f)\n", compass_sent_, bearing_e6 / 1e6);
    } else if (sensor_type == 21) { // GPS_SATELLITE: the newest count (postCarSatellites), 0 with nothing recent
        const uint32_t now = monoMs();
        pthread_mutex_lock(&queue_mutex_);
        bool have = have_satellites_;
        SatelliteStatus s = car_satellites_;
        pthread_mutex_unlock(&queue_mutex_);
        uint32_t used = satellitesUsedNow(have, s, now);
        buildSatelliteEvent(used, plain);
        // Set before sending: a failing send must not run again on every pass of the session loop.
        satellites_last_ms_ = now;
        if (satellites_sent_++ % 60 == 0 || used != satellites_last_used_)
            printf("[AASession] >>> Sensor GPS_SATELLITE event #%u (used=%u)\n", satellites_sent_, used);
        satellites_last_used_ = used;
    } else if (sensor_type == 3) { // CAR_SPEED: the newest wheel speed (postCarSpeed)
        const uint32_t now = monoMs();
        pthread_mutex_lock(&queue_mutex_);
        bool have = have_speed_;
        CarSpeedSample s = car_speed_;
        pthread_mutex_unlock(&queue_mutex_);
        if (!have || !carSpeedSendable(s, now)) {
            printf("[AASession] >>> Sensor CAR_SPEED: no recent wheel speed (sent when one arrives)\n");
            speed_last_zero_ = false;
            return true;
        }
        buildCarSpeedEvent(s.speed_e3, plain);
        // Set before sending: a failing send must not run again on every pass of the session loop.
        speed_last_ms_ = now;
        speed_last_zero_ = s.speed_e3 == 0;
        if (speed_sent_++ % 60 == 0)
            printf("[AASession] >>> Sensor CAR_SPEED event #%u (%.2f m/s)\n", speed_sent_, s.speed_e3 / 1000.0);
    } else if (sensor_type == 8 || sensor_type == 7) { // GEAR, PARKING_BRAKE: the newest state (postCarGear, postCarParkingBrake)
        CarState& state = sensor_type == 8 ? gear_ : parking_brake_;
        const char* name = sensor_type == 8 ? "GEAR" : "PARKING_BRAKE";
        pthread_mutex_lock(&queue_mutex_);
        bool have = state.have;
        int value = state.value;
        pthread_mutex_unlock(&queue_mutex_);
        if (!have) {
            printf("[AASession] >>> Sensor %s: nothing from the car yet (sent when it reports)\n", name);
            return true;
        }
        if (sensor_type == 8) buildGearEvent(value, plain);
        else buildParkingBrakeEvent(value != 0, plain);
        // Only on a change or a start, so every one is logged.
        printf("[AASession] >>> Sensor %s event #%u (%d)\n", name, ++state.sent, value);
    } else {
        return true; // no data source for other sensors: ack only
    }
    std::vector<uint8_t> enc;
    if (cryptor_.encrypt(&plain[0], plain.size(), enc)) {
        return sendFrame(1, 0x0B, &enc[0], enc.size());
    }
    return false;
}

void AASession::drainSatellites() {
    if (!satellites_started_ || monoMs() - satellites_last_ms_ < kSatelliteSendEveryMs) return;
    if (!sendSensorEvent(21)) printf("[AASession] GPS_SATELLITE event: SEND FAILED\n");
}

bool AASession::compassRunning() {
    pthread_mutex_lock(&queue_mutex_);
    const bool running = compass_started_ && have_compass_;
    pthread_mutex_unlock(&queue_mutex_);
    return running;
}

void AASession::drainCompass() {
    if (!compassRepeatDue(compass_last_ms_, monoMs()) || !compassRunning()) return;
    if (!sendSensorEvent(2)) printf("[AASession] COMPASS event: SEND FAILED\n");
}

void AASession::drainSpeed() {
    if (!speed_last_zero_ || monoMs() - speed_last_ms_ < kCarSpeedRepeatZeroEveryMs) return;
    if (!sendSensorEvent(3)) printf("[AASession] CAR_SPEED event: SEND FAILED\n");
}

void AASession::drainPeriodic() {
    drainSatellites();
    drainCompass();
    drainSpeed();
    askSilentPhone(false);
}

static uint32_t msLeft(uint32_t last_ms, uint32_t every_ms, uint32_t now) {
    const uint32_t elapsed = now - last_ms;
    return elapsed >= every_ms ? 0 : every_ms - elapsed;
}

// 1 s ticks, and never past the next timed sensor event: a phone frame just before one is due would otherwise put it off by a
// whole tick. A 0 here cannot spin, because sendSensorEvent stamps the time before it sends.
uint32_t AASession::periodicTickMs() {
    uint32_t tick = 1000u;
    const uint32_t now = monoMs();
    if (satellites_started_) {
        const uint32_t left = msLeft(satellites_last_ms_, kSatelliteSendEveryMs, now);
        if (left < tick) tick = left;
    }
    if (compassRunning()) {
        const uint32_t left = msLeft(compass_last_ms_, kCompassRepeatMs, now);
        if (left < tick) tick = left;
    }
    if (speed_last_zero_) {
        const uint32_t left = msLeft(speed_last_ms_, kCarSpeedRepeatZeroEveryMs, now);
        if (left < tick) tick = left;
    }
    return tick;
}

void AASession::sessionLoop() {
    printf("[AASession] Protocol thread active on fd %d.\n", client_fd_);
    last_rx_ms_ = monoMs();     // the phone's silence counts from here

    // Step 1: Send Android Auto VersionRequest (Major 1, Minor NBT_AA_MINOR = 6 by default)
    // Frame: Channel 0 (Control), Flags 0x03 (First | Last, Unencrypted)
    // Every car session so far: the phone answers 1.7, status 0. Google's DHU (r2.1) asks for 1.7 and sends 6 bytes
    // plus an empty VersionRequestOptions; the two trailing zero bytes here have always been accepted and are kept,
    // so NBT_AA_MINOR=7 changes nothing but the number.
    const uint16_t req_minor = (uint16_t)envRange("NBT_AA_MINOR", 6, 0, 0xFFFF);
    uint8_t version_req[8] = {
        0x00, 0x01, // Message ID: 1 (VersionRequest)
        0x00, 0x01, // Major version: 1
        (uint8_t)(req_minor >> 8), (uint8_t)(req_minor & 0xFF),   // Minor version
        0x00, 0x00  // trailing zeros (see above)
    };
    aa_minor_ = req_minor;

    printf("[AASession] Sending VersionRequest (v1.%u%s)...\n", req_minor, req_minor == 6 ? "" : ", NBT_AA_MINOR");
    if (!sendFrame(0x00, 0x03, version_req, sizeof(version_req))) {
        printf("[AASession] Error: Failed to send VersionRequest.\n");
        finishSession();
        return;
    }

    // Reuse the input buffer across frames. Encrypted frames leave this vector untouched after decrypting,
    // which avoids one allocation/free per incoming fragment. unencrypted frames may transfer its storage below.
    std::vector<uint8_t> payload;
    // These buffers form a small reusable pool for decrypted, unfragmented messages. Video hands its buffer to the
    // decoder queue and receives a recycled buffer back through the callback.
    std::vector<uint8_t> decrypted_chunk;
    std::vector<uint8_t> frame_data;

    // Step 2: Read incoming frames from the phone
    while (isRunning()) {
        drainPeriodic();   // on time even while video keeps select() from ever timing out
        uint8_t header[4];
        if (!readExact(header, 4)) {
            if (isRunning()) {
                printf("[AASession] Phone closed socket or read error.\n");
            }
            break;
        }

        uint8_t channel = header[0];
        uint8_t flags   = header[1];
        uint16_t length = (static_cast<uint16_t>(header[2]) << 8) | header[3];
        noteRx(channel, flags, length);
        g_crumb_stage = 1;
        g_crumb_channel = channel;

        uint32_t total_size = 0;
        // Check if frame has FrameType::FIRST (bit 0 set, bit 1 clear: flags & 0x03 == 1)
        // Per canonical aasdk specification (FrameHeader.cpp:33, FrameSize.cpp:52):
        // Per-frame logging is throttled on the media channels (video/audio/metadata): hundreds of
        // lines per second lost log data on the car. NBT_VERBOSE=1 logs everything.
        bool logit = true;
        {
            static unsigned frame_count[256];
            static int verbose = -1;
            if (verbose < 0) verbose = nbt::logVerbose() ? 1 : 0;   // NBT_VERBOSE=0 used to count as on
            // Without NBT_VERBOSE no per-frame lines at all (#324): they fill the log, and the message lines below
            // ("Received ...", "Sent ...") already say what the phone did. Errors are logged either way.
            if (!verbose) logit = false;
            else if (channel == 6 || channel == 9 || channel == 12 || channel == 14) {
                unsigned n = frame_count[channel]++;
                logit = (n < 30) || ((n % 300) == 0);
            }
        }
        // FrameType::FIRST carries an extended 6-byte size header (2 bytes length + 4 bytes totalSize).
        if ((flags & 0x03) == 0x01) {
            uint8_t total_buf[4];
            if (!readExact(total_buf, 4)) {
                printf("[AASession] Failed to read extended total_size header.\n");
                break;
            }
            total_size = (static_cast<uint32_t>(total_buf[0]) << 24) |
                         (static_cast<uint32_t>(total_buf[1]) << 16) |
                         (static_cast<uint32_t>(total_buf[2]) << 8)  |
                          static_cast<uint32_t>(total_buf[3]);
            if (logit) printf("[AASession] Frame RX (EXTENDED FIRST): Ch=%u, Flags=0x%02X, Len=%u, Total=%u\n",
                   channel, flags, length, total_size);
        } else {
            if (logit) printf("[AASession] Frame RX: Ch=%u, Flags=0x%02X, Len=%u\n",
                   channel, flags, length);
        }

        if (length > 0) {
            payload.resize(length);
            if (!readExact(&payload[0], length)) {
                printf("[AASession] Failed to read payload bytes (%u bytes).\n", length);
                break;
            }

            // Until the TLS handshake is through there is only the control channel: the phone learns of the others from
            // our (encrypted) ServiceDiscoveryResponse. Anything else comes from no phone.
            if (channel != 0 && !(flags & 0x08)) {
                if (!cryptor_.isHandshakeComplete()) {
                    if (!plain_told_) printf("[AASession] plain frame on channel %u before the TLS handshake: dropped\n", channel);
                    plain_told_ = true;
                    continue;
                }
                if (!plain_told_) printf("[AASession] plain frame on channel %u after the TLS handshake (flags 0x%02X)\n", channel, flags);
                plain_told_ = true;
            }

            // Decrypt payload if frame has encryption flag (0x08)
            g_crumb_stage = 2;
            decrypted_chunk.clear();
            frame_data.clear();
            if (flags & 0x08) {
                checkRxRecord(channel, flags, payload);
                if (!cryptor_.decrypt(&payload[0], payload.size(), decrypted_chunk)) {
                    printf("[AASession] Failed to decrypt encrypted frame (%u bytes): %s; %u bytes queued for the phone\n",
                           length, cryptor_.lastError(), (unsigned)cryptor_.pendingOut());
                    printf("            Raw: ");
                    for (size_t i = 0; i < payload.size() && i < 24; ++i) printf("%02X ", payload[i]);
                    printf("\n");
                    reassembly_[channel].clear();
                    reassembly_total_.erase(channel);
                    reassembly_wire_.erase(channel);
                    // A phone still streaming an earlier session never answers this one, and its frames keep the
                    // no-data timeout from firing: without this the session would sit here for as long as it streams.
                    // Mid-session it is the same trap: the frames that no longer decrypt keep arriving.
                    if (++undecrypted_ >= kMaxUndecrypted) {
                        silent_end_ = cable_ && decrypted_any_;   // the phone knows nothing of the end: it goes on with this session
                        if (decrypted_any_)
                            printf("[AASession] %u encrypted frames in a row could not be decrypted: the encrypted stream "
                                   "is broken, ending the session\n", (unsigned)undecrypted_);
                        else
                            printf("[AASession] none of the first %u encrypted frames could be decrypted: the phone is "
                                   "still in an earlier session, ending this one\n", (unsigned)undecrypted_);
                        break;
                    }
                    continue;
                }
                decrypted_any_ = true;
                undecrypted_ = 0;
            } else {
                decrypted_chunk.swap(payload);  // this input buffer is no longer needed separately
            }

            // Reassemble fragmented frames per channel
            uint8_t frame_type = flags & 0x03; // 0=MIDDLE, 1=FIRST, 2=LAST, 3=BULK

            // Bound reassembly memory: a lost LAST fragment or garbage must not grow it forever.
            if (reassembly_[channel].size() + decrypted_chunk.size() > (8u * 1024u * 1024u)) {
                printf("[AASession] Reassembly overflow on channel %u: dropping fragments.\n", channel);
                reassembly_[channel].clear();
                reassembly_total_.erase(channel);
                reassembly_wire_.erase(channel);
                continue;
            }
            if (frame_type != 0x03 && reassemblyHeld() + decrypted_chunk.size() > (size_t)kMaxReassembly) {
                printf("[AASession] Reassembly overflow, all channels together: dropping their fragments.\n");
                reassembly_.clear();   // the memory too
                reassembly_total_.clear();
                reassembly_wire_.clear();
                continue;
            }

            if (frame_type == 0x01) { // FIRST
                reassembly_[channel].clear();
                reassembly_[channel].insert(reassembly_[channel].end(),
                                             decrypted_chunk.begin(), decrypted_chunk.end());
                reassembly_total_[channel] = total_size;
                reassembly_wire_[channel] = length;
                continue; // Wait for remaining fragments
            } else if (frame_type == 0x00) { // MIDDLE
                if (reassembly_total_.find(channel) == reassembly_total_.end()) {
                    printf("[AASession] MIDDLE fragment on channel %u with no FIRST: dropping\n", channel);
                    continue;
                }
                reassembly_[channel].insert(reassembly_[channel].end(),
                                             decrypted_chunk.begin(), decrypted_chunk.end());
                reassembly_wire_[channel] += length;
                continue; // Wait for remaining fragments
            } else if (frame_type == 0x02) { // LAST
                bool had_first = reassembly_total_.find(channel) != reassembly_total_.end();
                reassembly_[channel].insert(reassembly_[channel].end(),
                                             decrypted_chunk.begin(), decrypted_chunk.end());
                reassembly_wire_[channel] += length;
                uint32_t expect = reassembly_total_[channel];
                uint32_t wire = reassembly_wire_[channel];
                frame_data.swap(reassembly_[channel]);
                reassembly_[channel].clear();
                reassembly_total_.erase(channel);
                reassembly_wire_.erase(channel);
                if (!had_first) {
                    printf("[AASession] LAST fragment on channel %u with no FIRST: dropping\n", channel);
                    continue;
                }
                // total_size is the size the phone announced. The length fields are the bytes on the
                // wire (larger once encrypted). A shortfall means this LAST closed an incomplete message.
                if (expect != 0 && wire < expect) {
                    printf("[AASession] channel %u reassembled %u wire bytes, phone announced %u: dropping\n",
                           channel, wire, expect);
                    continue;
                }
            } else { // 0x03 = BULK (Single unfragmented message)
                reassembly_[channel].clear();
                reassembly_total_.erase(channel);
                reassembly_wire_.erase(channel);
                frame_data.swap(decrypted_chunk);
            }

            // Dump first bytes in hex
            if (logit) {
                printf("            Data: ");
                for (size_t i = 0; i < frame_data.size() && i < 16; ++i) {
                    printf("%02X ", frame_data[i]);
                }
                if (frame_data.size() > 16) printf("...");
                printf("\n");
            }

            // Universal Message Dispatcher based on protocol wire captures
            uint16_t msg_id = frame_data.size() >= 2 ? ((static_cast<uint16_t>(frame_data[0]) << 8) | frame_data[1]) : 0;
            noteRxMsg(msg_id);
            g_crumb_stage = 3;
            g_crumb_msg = msg_id;

            if (channel == 1 && msg_id == 0x8001) { // SensorStartRequest
                uint32_t st = pbFirstVarint(frame_data, 2, 1);
                int64_t period = 0;
                if (pbSensorPeriod(frame_data, 2, period))
                    printf("[AASession] >>> SensorStartRequest (type=%u, period=%lld)\n", st, (long long)period);
                else
                    printf("[AASession] >>> SensorStartRequest (type=%u, no period)\n", st);
                sendSensorStartResponse(channel, true);
                if (st == 10) {
                    pthread_mutex_lock(&queue_mutex_);
                    night_started_ = true;
                    pending_night_ = false;
                    pthread_mutex_unlock(&queue_mutex_);
                }
                if (st == 1) {
                    pthread_mutex_lock(&queue_mutex_);
                    location_started_ = true;
                    pending_location_ = false;
                    pthread_mutex_unlock(&queue_mutex_);
                }
                if (st == 2) {
                    pthread_mutex_lock(&queue_mutex_);
                    compass_started_ = true;
                    pending_compass_ = false;
                    pthread_mutex_unlock(&queue_mutex_);
                }
                if (st == 21) satellites_started_ = true;
                if (st == 3) {
                    pthread_mutex_lock(&queue_mutex_);
                    speed_started_ = true;
                    pending_speed_ = false;
                    pthread_mutex_unlock(&queue_mutex_);
                }
                if (st == 8) startCarState(gear_);
                if (st == 7) startCarState(parking_brake_);
                if (st != 0xFFFFFFFFu) sendSensorEvent(st);
            } else if (channel == 14 && msg_id == 0x8005) { // AVInputOpenRequest {open=1, anc=2, ec=3, max_unacked=4}
                uint32_t open = pbFirstVarint(frame_data, 2, 1);
                uint32_t maxu = pbFirstVarint(frame_data, 2, 4);
                bool on = (open == 1);
                printf("[AASession] >>> Microphone %s request (max_unacked=%d)\n", on ? "OPEN" : "CLOSE",
                       maxu == 0xFFFFFFFFu ? -1 : (int)maxu);
                if (on) sendMicOpenResponse(channel);
                setMicOpen(on);
            } else if (channel == 14 && msg_id == 0x8004) { // AVMediaAck for our mic frames: nothing to do
            } else if (msg_id == 7) { // ChannelOpenRequest (sent by phone on the channel being opened!)
                // { service_type = 1, channel_id = 2 }: the service type is the phone's own number for what it is opening.
                printf("[AASession] >>> Received ChannelOpenRequest on Channel %u (service type %u, channel id %u)! "
                       "Sending ChannelOpenResponse (SUCCESS)...\n", channel, pbFirstVarint(frame_data, 2, 1),
                       pbFirstVarint(frame_data, 2, 2));
                uint8_t open_resp[4] = { 0x00, 0x08, 0x08, 0x00 }; // Msg ID 8 (ChannelOpenResponse), Status 0 (OK)
                std::vector<uint8_t> enc_resp;
                if (cryptor_.encrypt(open_resp, sizeof(open_resp), enc_resp)) {
                    sendFrame(channel, 0x0F, &enc_resp[0], enc_resp.size()); // Specific channel flag 0x0F
                }
            } else if (channel == 10 && msg_id >= 0x8000) {
                // Navigation status channel: guidance state (0x8003), next turn (0x8006), turn distance (0x8007), ...
                // Nothing is answered; the messages go to the nav-status callback (the car's cluster). Before v1.6.3 the
                // generic handlers below caught 0x8007 as a VideoFocusRequest and answered with a video message on
                // ch 10: the phone dropped the session as soon as guidance started and kept reconnecting (car-seen
                // 2026-10-24, followed by a head-unit reset).
                static unsigned nav_msgs = 0;
                if ((nav_msgs++ % 50) == 0 || msg_id == 0x8003)
                    printf("[AASession] nav status ch10: msg 0x%04X (%u bytes)%s\n", msg_id, (unsigned)frame_data.size(),
                           msg_id == 0x8003 ? (pbFirstVarint(frame_data, 2, 1) == 1 ? " guidance ACTIVE" : " guidance inactive") : "");
                if (nav_cb_)
                    nav_cb_(msg_id, frame_data.size() > 2 ? &frame_data[2] : NULL,
                            frame_data.size() > 2 ? frame_data.size() - 2 : 0, nav_user_data_);
            } else if (channel == AA_CH_MEDIA_PLAYBACK && msg_id >= 0x8000) {
                // Media playback: 0x8001 = {state, source name, position} about once a second, 0x8003 = track and cover:
                // for the cluster (media_state.hpp). Not an AV channel, so its 0x8001 must not reach the AV start below; log the state changes.
                static uint32_t last_state = 0xFFFFFFFFu;
                if (msg_id == 0x8001) {
                    uint32_t st = pbFirstVarint(frame_data, 2, 1);
                    if (st != last_state) {
                        last_state = st;
                        printf("[AASession] media status ch12: state %u\n", st);
                    }
                }
                if (media_cb_ && frame_data.size() > 2) media_cb_(msg_id, &frame_data[2], frame_data.size() - 2, media_user_data_);
            } else if (channel == AA_CH_PHONE_STATUS && msg_id >= 0x8000) {
                // Phone status: calls and their state, not used. Not an AV channel either.
            } else if (channel == AA_CH_BLUETOOTH && msg_id == 0x8001) {
                // BluetoothPairingRequest from the phone (HUIG 1.3: the MD asks, the HU answers within 1 s). The phone
                // only reaches this channel when service discovery carried the car's adapter (sdr_builder), and the
                // answer is where the HFP link for call audio is set up. Without it the phone keeps the call on the
                // handset: issue #385, native audio over USB. The method is 2 (numeric comparison) on most phones;
                // it is only logged, because with already_paired the phone skips the exchange.
                printf("[AASession] >>> BluetoothPairingRequest on Channel %u (pairing method %u, %u bytes): "
                       "answering already_paired=1 (HFP for calls)\n", channel, pbFirstVarint(frame_data, 2, 2),
                       (unsigned)frame_data.size());
                sendBluetoothPairingResponse(channel, true);
            } else if (channel == AA_CH_CLUSTER_VIDEO && (msg_id == 0x8000 || msg_id == 0x8007)) {
                // The second screen's setup (0x8000) and its request for the focus (0x8007): offered as Google's
                // Desktop Head Unit does, but nothing here shows it, so it never gets the focus.
                if (msg_id == 0x8000) sendAvSetupResponse(channel, 4);
                sendVideoFocusIndication(channel, false, msg_id == 0x8000);
            } else if (msg_id == 0x8000) { // AV SETUP_REQUEST (Phone requests AV configuration on Video/Audio channel)
                // Only focus/open the main dashboard display. Advertising/focusing all
                // DHU display channels makes the phone encode several H.264 streams; we
                // only ingest Channel 6, so keep Channels 2/4 unfocused to reduce load.
                printf("[AASession] >>> Received AV SETUP_REQUEST on Channel %u! Sending SETUP_RESPONSE%s...\n",
                       channel, (channel == 6) ? " and VIDEO_FOCUS" : "");
                sendAvSetupResponse(channel);
                if (channel == 6) {
                    nbt::aaStep("");   // the picture is next
                    // Not when iDrive has the screen (reverse, "Phone to front"): then the phone sends its picture once it is told
                    // to, and starts with a keyframe.
                    pthread_mutex_lock(&queue_mutex_);
                    const bool native = focus_native_;
                    video_ready_ = true;
                    pending_focus_ = 0;
                    pthread_mutex_unlock(&queue_mutex_);
                    sendVideoFocusIndication(channel, !native, native);
                    screen_away_ = native;
                }
            } else if (msg_id == 0x8001) { // AV START_INDICATION
                uint32_t sess = pbFirstVarint(frame_data, 2, 1);
                if (sess != 0xFFFFFFFFu) av_session_[channel & 31] = sess;
                printf("[AASession] >>> Received AV START_INDICATION on Channel %u (session %u)! Projection ACTIVE!\n", channel,
                       sess == 0xFFFFFFFFu ? 0u : sess);
            } else if (msg_id == 0x8002 && isAaAudioSinkChannel(channel)) { // AV STOP_INDICATION (audio)
                printf("[AASession] >>> Received AV STOP_INDICATION on Channel %u.\n", channel);
            } else if (msg_id == 0x8002 && (channel == 3 || channel == 5 || channel == 7)) {
                // Input BindingRequest: the keys and the knob go out on channel 7, and the phone waits for this.
                printf("[AASession] >>> Input BindingRequest on Channel %u: accepting.\n", channel);
                if (channel == 7) {   // channel 7 = the main screen's input in our service discovery
                    // Before the answer: a key pressed right after it would be dropped else. This thread sends both, the answer first.
                    pthread_mutex_lock(&queue_mutex_);
                    input_ready_ = true;
                    key_queue_.clear();
                    pthread_mutex_unlock(&queue_mutex_);
                    printf("[AASession] keys and knob go to the phone.\n");
                }
                sendBindingResponse(channel);
            } else if (channel == 6 && msg_id == 0x8007) { // VIDEO_FOCUS_REQUEST {disp_index=1, focus_mode=2, focus_reason=3}
                // The phone's "exit to car" icon asks for UNFOCUSED (native UI); answer with the same mode and let
                // the owner hide the overlay. A request for FOCUSED (projection) is granted the same way.
                uint32_t mode = pbFirstVarint(frame_data, 2, 2);
                uint32_t reason = pbFirstVarint(frame_data, 2, 3);
                bool projected = (mode != 2);
                printf("[AASession] >>> VideoFocusRequest on Channel %u: mode=%u (%s) reason=%u\n", channel, mode,
                       projected ? "projected" : "native / exit to car", reason);
                sendVideoFocusIndication(channel, projected, false);
                screen_away_ = !projected;
                if (focus_cb_) focus_cb_(projected, reason, focus_user_data_);
            } else if (channel == 6 && msg_id == 0x8008) { // VIDEO_FOCUS_INDICATION
                printf("[AASession] >>> Received VideoFocusIndication on Channel %u.\n", channel);
            } else if (msg_id == 0x0000 || msg_id == 0x0001) { // AV Media Data (Live H.264 video frames)
                media_frames_++;
                if (nbt::logVerbose() && (media_frames_ % 30) == 1) {
                    printf("[AASession] >>> Streaming Media Frame %u on Channel %u (%u bytes)\n",
                           media_frames_, channel, static_cast<unsigned int>(frame_data.size()));
                }
                if (channel == 6) { // the main screen (display_id=0, display_type=MAIN)
                    // Use protocol boundaries, never scan the message ID or timestamp:
                    // 0x0001 = 2-byte ID + codec data; 0x0000 = ID + 8-byte PTS + video.
                    // Timestamps can contain 00 00 01 and look like Annex-B start codes.
                    const uint8_t* p = frame_data.empty() ? NULL : &frame_data[0];
                    size_t sz = frame_data.size();
                    const size_t offset = (msg_id == 0x0001) ? 2 : 10;
                    if (sz <= offset) {
                        printf("[AASession] Dropping truncated/empty video message 0x%04X (%u bytes).\n",
                               msg_id, static_cast<unsigned int>(sz));
                        continue;
                    }
                    const uint8_t* nal_ptr = p + offset;
                    size_t nal_len = sz - offset;

                    if (msg_id == 0x0001) { // AV_MEDIA_CONFIG (SPS / PPS)
                        sps_pps_cache_.assign(nal_ptr, nal_ptr + nal_len);
                        printf("[AASession] >>> Received H.264 SPS/PPS codec config (%u bytes)!\n",
                               static_cast<unsigned int>(nal_len));
                        if (config_cb_) {
                            config_cb_(nal_ptr, nal_len, config_user_data_);
                        }
                    } else { // 0x0000 = AV_MEDIA_DATA (Video Slices with 8-byte PTS)
                        uint64_t pts = 0;
                        if (sz >= 10) {
                            pts = (static_cast<uint64_t>(p[2]) << 56) |
                                  (static_cast<uint64_t>(p[3]) << 48) |
                                  (static_cast<uint64_t>(p[4]) << 40) |
                                  (static_cast<uint64_t>(p[5]) << 32) |
                                  (static_cast<uint64_t>(p[6]) << 24) |
                                  (static_cast<uint64_t>(p[7]) << 16) |
                                  (static_cast<uint64_t>(p[8]) << 8)  |
                                   static_cast<uint64_t>(p[9]);
                        }

                        // VideoManager owns the hardware decoder feed and sends cached SPS/PPS beside the H.264 bytes
                        // in the mdev Message 3 iov. Transfer the decrypted message buffer so the access unit is not
                        // copied just to move it across the callback boundary.
                        if (video_cb_) {
                            g_crumb_stage = 4;
                            video_cb_(media_frames_, frame_data, offset, nal_len, pts, video_user_data_);
                            g_crumb_stage = 3;
                        }
                    }
                }
                // The sound comes over Bluetooth, so what arrives on an audio channel is only acknowledged, with its arrival
                // time. Unacknowledged frames would stall the phone's stream.
                if (isAaAudioSinkChannel(channel) && msg_id == 0x0000) sendAvMediaAck(channel, wallNs());
                else sendAvMediaAck(channel);
            } else if (channel == 0) {
                if (msg_id == 2) { // VersionResponse
                    if (frame_data.size() >= 8) {
                        uint16_t major  = (frame_data[2] << 8) | frame_data[3];
                        uint16_t minor  = (frame_data[4] << 8) | frame_data[5];
                        uint16_t status = (frame_data[6] << 8) | frame_data[7];
                        // Status 0 = the phone accepts our version; anything else is a refusal (aasdk: 0xFFFF
                        // MISMATCH). It used to print "(SUCCESS)" whatever the status. The handshake carries on either
                        // way, as before: a refusal shows up here first, then as the phone closing the session.
                        printf("[AASession] >>> VersionResponse: Major=%u, Minor=%u, Status=%u (%s; we asked for "
                               "1.%u)\n", major, minor, status, status == 0 ? "SUCCESS" : "REFUSED", aa_minor_);
                        if (status != 0)
                            printf("[AASession] WARNING: the phone refused protocol 1.%u (status 0x%04x); "
                                   "NBT_AA_MINOR changes what we ask for\n", aa_minor_, status);
                        printf("[Feature] aa_version: asked 1.%u, phone %u.%u, status %u\n", aa_minor_, major, minor,
                               status);

                        // Step 2: Initialize Cryptor with mTLS cert and send TLS ClientHello
                        // By cable the other end is what the driver plugged in, and a wireless adapter shows a certificate
                        // of its own. Over Wi-Fi it has to be an Android Auto phone's. NBT_AA_ANY_PHONE=1: no check.
                        cryptor_.setAnyPeer(cable_ || nbt::envFlag("NBT_AA_ANY_PHONE") > 0);
                        if (cryptor_.init()) {
                            std::vector<uint8_t> tls_client_hello;
                            if (cryptor_.startHandshake(tls_client_hello)) {
                                sendSslHandshake(tls_client_hello);
                                nbt::aaStep("Android Auto: securing the connection");
                                printf("[AASession] Sent TLS ClientHello (with mTLS client cert) to phone.\n");
                            }
                        }
                    }
                } else if (msg_id == 3) { // SSL Handshake
                    if (frame_data.size() < 3) {
                        printf("[AASession] Ignoring empty SSL handshake message.\n");
                        continue;
                    }
                    if (cryptor_.isHandshakeComplete()) continue;   // nobody reads it any more: it would only pile up
                    printf("[AASession] >>> Received SSL Handshake from phone (%u bytes)\n",
                           static_cast<unsigned int>(frame_data.size() - 2));

                    std::vector<uint8_t> tls_out;
                    cryptor_.processHandshakeData(&frame_data[2], frame_data.size() - 2, tls_out);

                    if (!tls_out.empty()) {
                        sendSslHandshake(tls_out);
                        printf("[AASession] Sent TLS Handshake response (%u bytes).\n",
                               static_cast<unsigned int>(tls_out.size()));
                    }

                    if (cryptor_.refused()) {
                        nbt::aaStep("Android Auto: this phone is not accepted");
                        printf("[AASession] this is not an Android Auto phone we know (see [AACryptor] above): ending the session. "
                               "NBT_AA_ANY_PHONE=1 in the file settings turns the check off\n");
                        break;
                    }
                    if (cryptor_.failed()) {
                        printf("[AASession] the TLS handshake has failed (see [AACryptor] above): ending the session\n");
                        break;
                    }
                    if (cryptor_.isHandshakeComplete()) {
                        secure_ = true;
                        printf("[AASession] >>> TLS Handshake Complete! Sending AuthCompleteNotification...\n");
                        sendAuthComplete();
                        printf("[AASession] >>> Awaiting ServiceDiscoveryRequest from phone...\n");
                    }
                } else if (msg_id == 5) { // ServiceDiscoveryRequest
                    nbt::aaStep("Android Auto: setting up");
                    printf("[AASession] >>> Received ServiceDiscoveryRequest from phone! Sending ServiceDiscoveryResponse...\n");
                    sendServiceDiscoveryResponse();
                } else if (msg_id == 0x0012) { // AudioFocusRequest
                    const uint32_t focus_field = pbFirstVarint(frame_data, 2, 1);   // AudioFocusRequest {type=1}
                    uint8_t requested_focus = focus_field == 0xFFFFFFFFu ? 0 : (uint8_t)focus_field;
                    // AudioFocusType 1 GAIN, 2 GAIN_TRANSIENT, 3 GAIN_NAVI (guidance prompts), 4 RELEASE. Like openauto, answer
                    // RELEASE with LOSS (3) and everything else with GAIN (1); answering RELEASE with NONE (0) left the
                    // phone without a clean end of each guidance prompt.
                    uint8_t response_focus = (requested_focus == 4) ? 3 : 1;
                    printf("[AASession] >>> Received AudioFocusRequest on Channel 0 (request=%u)! Sending AudioFocusResponse(state=%u)...\n",
                           requested_focus, response_focus);
                    sendAudioFocusResponse(response_focus);
                } else if (msg_id == 0x000D) { // NavigationFocusRequest {type=1}: 1 NATIVE, 2 PROJECTED
                    // Maps asks for navigation focus when guidance starts (2) and ends (1). Unanswered it never gets
                    // it. Like openauto, grant PROJECTED: this head unit has no native guidance of its own running.
                    uint32_t want = pbFirstVarint(frame_data, 2, 1);
                    uint8_t resp[4] = { 0x00, 0x0E, 0x08, 0x02 };   // NavigationFocusResponse {type=2 PROJECTED}
                    std::vector<uint8_t> enc;
                    bool ok = cryptor_.encrypt(resp, sizeof(resp), enc) && sendFrame(0x00, 0x0B, &enc[0], enc.size());
                    printf("[AASession] >>> NavigationFocusRequest (type=%d) -> NavigationFocusResponse(PROJECTED) %s\n",
                           want == 0xFFFFFFFFu ? -1 : (int)want, ok ? "sent" : "SEND FAILED");
                } else if (msg_id == 0x0011) { // VoiceSessionRequest {type=1}: 1 START, 2 STOP (informational)
                    uint32_t vs = pbFirstVarint(frame_data, 2, 1);
                    printf("[AASession] >>> VoiceSessionRequest: %s\n", vs == 1 ? "START" : vs == 2 ? "STOP" : "?");
                } else if (msg_id == 0x000F) { // ByeByeRequest {reason=1}: the phone ends the session
                    // Answer with ByeByeResponse (0x0010, empty) and end the session ourselves, as aasdk/openauto do.
                    // Up to v1.8.41 this was only logged as an unknown control message and the session waited for the
                    // phone to drop the socket (tester bootloop log 2026-10-29: 27 ByeByes, reason 1, mostly right
                    // after the ServiceDiscoveryResponse, phone reconnecting every ~3 s).
                    uint32_t reason = pbFirstVarint(frame_data, 2, 1);
                    uint8_t resp[2] = { 0x00, 0x10 };
                    std::vector<uint8_t> enc;
                    bool ok = cryptor_.encrypt(resp, sizeof(resp), enc) && sendFrame(0x00, 0x0B, &enc[0], enc.size());
                    printf("[AASession] >>> ByeByeRequest from the phone (reason=%d%s, %u media frames this session): "
                           "ByeByeResponse %s, ending the session\n",
                           reason == 0xFFFFFFFFu ? -1 : (int)reason, reason == 1 ? " = quit" : "",
                           (unsigned)media_frames_, ok ? "sent" : "SEND FAILED");
                    break;
                } else if (msg_id == 0x0010) { // ByeByeResponse: the phone has ended the session we asked it to
                    printf("[AASession] >>> ByeByeResponse from the phone: ending the session\n");
                    break;
                } else if (msg_id == 12) { // PingResponse to askSilentPhone()
                    if (!ping_answered_) printf("[AASession] the phone answers our ping.\n");
                    ping_answered_ = true;
                } else if (msg_id == 11) { // PingRequest
                    if (nbt::logVerbose()) printf("[AASession] >>> Received PingRequest. Replying with PingResponse...\n");
                    enum { MSG_PING_RESPONSE = 0x000C, F_TIMESTAMP = 1 };
                    proto::ProtoWriter ping_resp(MSG_PING_RESPONSE);   // echoes the request's timestamp
                    uint64_t timestamp;
                    if (frame_data.size() > 2 && proto::pbFindVarint(&frame_data[2], frame_data.size() - 2, F_TIMESTAMP, timestamp))
                        ping_resp.unsignedInteger(F_TIMESTAMP, timestamp);
                    sendFrame(0x00, 0x03, &ping_resp.bytes()[0], ping_resp.bytes().size()); // Pings are unencrypted
                } else {
                    printf("[AASession] Control Message RX: ID=0x%04X, Len=%u\n",
                           msg_id, static_cast<unsigned int>(frame_data.size()));
                }
            } else {
                printf("[AASession] Channel %u Message: ID=0x%04X, Len=%u\n",
                       channel, msg_id, static_cast<unsigned int>(frame_data.size()));
            }
        }
    }

    printf("[AASession] Session loop terminated.\n");
    g_crumb_stage = 0;
    finishSession();
}

void AASession::finishSession() {
    // Only this thread closes the socket. Whether the session ended on its own or stop()
    // asked it to, release the fd here, then tell the owner if nobody requested the stop.
    setMicOpen(false);
    bool ended_on_its_own = exchangeRunningOff();
    releaseSocket();
    if (ended_on_its_own && disconnect_cb_) {
        disconnect_cb_(disconnect_user_data_);
    }
}

} // namespace nbt
