// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#ifndef AA_SESSION_HPP
#define AA_SESSION_HPP

#include <stdint.h>
#include <stddef.h>
#include <vector>
#include <map>
#include <pthread.h>
#include "aa_cryptor.hpp"
#include "aa_sensor_msg.hpp"
#include "sdr_builder.hpp"

namespace nbt {

typedef void (*SessionEndedCallback)(void* user_data);
typedef void (*VideoFrameCallback)(uint32_t frame_index, std::vector<uint8_t>& frame_data, size_t data_offset,
                                   size_t data_len, uint64_t pts, void* user_data);
typedef void (*CodecConfigCallback)(const uint8_t* config_data, size_t config_len, void* user_data);
// Phone asked for video focus (VideoFocusRequest 0x8007 on the video channel): projected=false is the
// "exit to car" icon (focus_mode UNFOCUSED/NATIVE), projected=true asks to come back. reason = focus_reason.
typedef void (*VideoFocusCallback)(bool projected, uint32_t reason, void* user_data);
// Navigation status channel (ch 10, messages 0x8000 and up): the message id and its protobuf body (after the 2-byte
// message id). Session thread: copy what you need and return, never block.
typedef void (*NavStatusCallback)(uint16_t msg_id, const uint8_t* body, size_t len, void* user_data);
// The phone opened (true) or closed the microphone (AVInputOpenRequest on channel 14: Google Assistant, voice search).
// Session thread: never block. A session that ends with it open closes it (false).
typedef void (*MicRequestCallback)(bool open, void* user_data);
// An iPhone's CarPlay session stands in for the Android Auto one (carplay_link.hpp). While one is set the
// session counts as active and keys, knob and "who has the screen" go to it.
class ExternalPhone {
public:
    virtual ~ExternalPhone() {}
    virtual void key(uint32_t code, bool down) = 0;
    virtual void turn(uint32_t code, int steps) = 0;
    virtual void focus(bool projected) = 0;
};

class AASession {
public:
    void setExternal(ExternalPhone* phone);   // NULL: none
    ExternalPhone* external() const;
    AASession();
    ~AASession();

    bool start(int client_fd);
    void setCable(bool cable) { cable_ = cable; }   // before start(): by USB the phone may be silent for longer (rxTimeoutMs)
    void stop();
    void setDisconnectCallback(SessionEndedCallback cb, void* user_data = NULL);
    void setVideoFrameCallback(VideoFrameCallback cb, void* user_data = NULL);
    void setCodecConfigCallback(CodecConfigCallback cb, void* user_data = NULL);
    void setVideoFocusCallback(VideoFocusCallback cb, void* user_data = NULL);
    void setNavStatusCallback(NavStatusCallback cb, void* user_data = NULL);
    void setMediaStatusCallback(NavStatusCallback cb, void* user_data = NULL);   // channel 12: what the phone plays
    void setMicRequestCallback(MicRequestCallback cb, void* user_data = NULL);
    bool isActive() const { return isRunning() || external() != NULL; }   // true from start() until the session ended or stop()
    // The same once a phone's TLS handshake is done. Until then it is just something that has connected, and that alone must not
    // change what is on the screen or whose session it is.
    bool isEstablished() const { return (isRunning() && secure_) || external() != NULL; }
    // How the phone behaved in the session. Written by the session thread: read it in the session-ended callback.
    enum Outcome {
        kEstablished,   // a frame from the phone was decrypted
        kNoAnswer,      // nothing decrypted, and no encrypted frame either: silent, or the handshake never finished
        kStale          // the phone is still in an earlier session: only encrypted frames we can't decrypt, or a session by cable
                        // that we ended ourselves because nothing came any more, and that the phone knows nothing of
    };
    Outcome outcome() const { return silent_end_ ? kStale : decrypted_any_ ? kEstablished : undecrypted_ ? kStale : kNoAnswer; }
    // The daemon is stopping: asks the phone to end the session (ByeByeRequest, sent by the session thread) and waits
    // up to wait_ms for its answer, which ends the session. true: the session has ended. Thread-safe. Call it while
    // the connection is still up. Before the TLS handshake has finished nothing can be sent, and it just waits.
    // reason: the ByeByeReason sent (aa_control_msgs.hpp), QUIT unless the caller says otherwise.
    bool byeAndWait(uint32_t wait_ms, int reason = 1 /* AA_BYE_REASON_QUIT */);
    // iDrive controller (default on, NBT_KNOB=0 disables): hard keys / tilt / push as Android key events, rotary as a
    // relative event (keycode 65536 ROTARY_CONTROLLER). Thread-safe; sent on input channel 7.
    void postKeyEvent(uint32_t keycode, bool down);
    void postRelativeEvent(uint32_t keycode, int delta);
    // Tell the phone the car took (projected=false) or gave back (projected=true) the screen: an unrequested
    // VideoFocusIndication, sent by the session thread. Thread-safe.
    void postVideoFocus(bool projected);
    // Car day/night (iDrive's day/night change-over, via the iDrive app): 1 night, 0 day. Kept across sessions;
    // sent to the phone as a NIGHT_MODE sensor event once it has started that sensor. NBT_NIGHT_MODE=0/1 overrides.
    // Thread-safe.
    void postNightMode(bool night);
    // The newest position, about once a second: sent to the phone as a LOCATION (sensor 1) event once it has started that
    // sensor, unless older than kLocationMaxAgeMs by then. Thread-safe.
    void postCarLocation(const LocationFix& fix);
    // The newest satellite count. The session sends it as a GPS_SATELLITE (sensor 21) event about once a second once the
    // phone has started that sensor, whether or not anything was posted: with nothing recent the count is 0. Thread-safe.
    void postCarSatellites(const SatelliteStatus& status);
    // The newest heading, degrees * 1e6, clockwise from north: sent to the phone as a COMPASS (sensor 2) event once it has
    // started that sensor, and repeated if nothing new comes (kCompassRepeatMs). It has no age limit: the car's value stays
    // true while the car stands still. Thread-safe.
    void postCarCompass(int32_t bearing_e6);
    // The newest wheel speed: sent to the phone as a CAR_SPEED (sensor 3) event once it has started that sensor, unless
    // carSpeedSendable() says no by then. While the newest is 0 the session repeats it on a timer. Thread-safe.
    void postCarSpeed(const CarSpeedSample& speed);
    // The gear (AaGear) and the parking brake, when they change: sent to the phone as GEAR (sensor 8) and PARKING_BRAKE
    // (sensor 7) events once it has started that sensor, and the newest again whenever it starts one. The car only reports
    // changes, so these have no age limit and are kept across sessions. Thread-safe.
    void postCarGear(int aaGear);
    void postCarParkingBrake(bool on);
    // Microphone: 16 kHz mono 16-bit little-endian PCM from the car. Thread-safe; sent on channel 14 by the session thread
    // while the phone has the microphone open, dropped otherwise.
    void postMicData(const uint8_t* pcm, size_t len);
private:
    static void* sessionThreadStub(void* arg);
    void sessionLoop();

    bool sendFrame(uint8_t channel, uint8_t flags, const uint8_t* payload, size_t length);
    bool sendAll(const uint8_t* data, size_t length);
    std::vector<uint8_t> send_frame_scratch_;          // session thread: framed socket output, retains peak capacity
    bool sendSslHandshake(const std::vector<uint8_t>& tls_bytes);
    bool sendAuthComplete();
    bool sendServiceDiscoveryResponse();
    bool sendAvSetupResponse(uint8_t channel, uint8_t window = 10);
    bool sendVideoFocusIndication(uint8_t channel, bool focused = true, bool unrequested = false);
    // One frame acked. rx_wall_ns != 0: also its arrival time (Ack field 3, wall clock in ns), as Google's
    // Desktop Head Unit does for audio; 0 = none (video).
    bool sendAvMediaAck(uint8_t channel, uint64_t rx_wall_ns = 0);
    bool sendAudioFocusResponse(uint8_t focus_state);
    bool sendByeRequest(int reason);
    bool pending_bye_;                             // guarded by queue_mutex_: send a ByeByeRequest on next drain
    int pending_bye_reason_;                       // guarded by queue_mutex_: its ByeByeReason
    bool readExact(uint8_t* buffer, size_t length);
    uint32_t rxTimeoutMs() const;
    bool cable_;
    volatile bool secure_;   // the handshake of this session is done
    bool isRunning() const;
    void setRunning(bool v);
    bool exchangeRunningOff();   // clear the flag, return the previous value
    void wakeSession();      // shutdown(fd) so a blocked recv() returns
    void releaseSocket();    // session thread only: take + close the fd
    void finishSession();
    void drainQueue();                             // session thread only: what the other threads posted
    struct KeyOut { uint32_t keycode; int down; int delta; bool rel; };
    bool sendKeyEvent(const KeyOut& k);            // session thread only
    std::vector<KeyOut> key_queue_;                // guarded by queue_mutex_
    int pending_focus_;                            // guarded by queue_mutex_: 0 none, 1 projected, 2 native
    bool focus_native_;                            // guarded by queue_mutex_: what postVideoFocus() said last, native = iDrive has the screen
    bool video_ready_;                             // guarded by queue_mutex_: the phone has set its video channel up
    int night_state_;                              // guarded by queue_mutex_: -1 unknown, 0 day, 1 night (car)
    bool night_started_;                           // guarded by queue_mutex_: phone started sensor 10 this session
    bool pending_night_;                           // guarded by queue_mutex_: send a NIGHT_MODE event on next drain
    LocationFix car_fix_;                          // guarded by queue_mutex_: latest position
    bool have_fix_;                                // guarded by queue_mutex_: car_fix_ is set (kept across sessions, age-checked)
    bool location_started_;                        // guarded by queue_mutex_: phone started sensor 1 this session
    bool pending_location_;                        // guarded by queue_mutex_: send a LOCATION event on next drain
    uint32_t location_sent_;                       // session thread: LOCATION events this session
    SatelliteStatus car_satellites_;               // guarded by queue_mutex_: latest count
    bool have_satellites_;                         // guarded by queue_mutex_: car_satellites_ is set (kept across sessions, age-checked)
    bool satellites_started_;                      // session thread: phone started sensor 21 this session
    uint32_t satellites_sent_;                     // session thread: GPS_SATELLITE events this session
    uint32_t satellites_last_ms_;                  // session thread: when the last one went out
    uint32_t satellites_last_used_;                // session thread: the count it carried
    void drainSatellites();                        // session thread: send GPS_SATELLITE when one is due
    int32_t car_bearing_e6_;                       // guarded by queue_mutex_: latest heading
    bool have_compass_;                            // guarded by queue_mutex_: car_bearing_e6_ is set (kept across sessions)
    bool compass_started_;                         // guarded by queue_mutex_: phone started sensor 2 this session
    bool pending_compass_;                         // guarded by queue_mutex_: send a COMPASS event on next drain
    uint32_t compass_sent_;                        // session thread: COMPASS events this session
    uint32_t compass_last_ms_;                     // session thread: when the last one went out
    bool compassRunning();                         // the phone started sensor 2 and there is a heading to send
    void drainCompass();                           // session thread: repeat COMPASS when one is due
    CarSpeedSample car_speed_;                     // guarded by queue_mutex_: latest speed
    bool have_speed_;                              // guarded by queue_mutex_: car_speed_ is set (kept across sessions)
    bool speed_started_;                           // guarded by queue_mutex_: phone started sensor 3 this session
    bool pending_speed_;                           // guarded by queue_mutex_: send a CAR_SPEED event on next drain
    uint32_t speed_sent_;                          // session thread: CAR_SPEED events this session
    uint32_t speed_last_ms_;                       // session thread: when the last one went out
    bool speed_last_zero_;                         // session thread: it carried 0, so another is due on the timer
    void drainSpeed();                             // session thread: repeat a CAR_SPEED of 0 when one is due
    // A state sensor: gear or parking brake. Guarded by queue_mutex_, apart from sent.
    struct CarState {
        int value;                                 // the newest
        bool have;                                 // value is set (kept across sessions)
        bool started;                              // phone started this sensor this session
        bool pending;                              // send an event on next drain
        uint32_t sent;                             // session thread: events this session
        CarState() : value(0), have(false), started(false), pending(false), sent(0) {}
    };
    CarState gear_;
    CarState parking_brake_;
    void postCarState(CarState& state, int value);
    void startCarState(CarState& state);           // session thread: the phone started this sensor
    void resetCarState(CarState& state);           // with queue_mutex_ held: a session starts, nothing is started
    bool takeCarStatePending(CarState& state);     // with queue_mutex_ held: an event is due, and now it is not
    void drainPeriodic();                          // session thread: everything that is due on time, whatever woke it
    uint32_t periodicTickMs();                     // session thread: how long select may sleep before something is due
    uint32_t last_rx_ms_;                          // session thread: when the last byte from the phone arrived
    bool silenceEnds();                            // session thread: nothing came for rxTimeoutMs(). false: by cable that may be so
    void askSilentPhone(bool nothing_waits);       // session thread: by cable, a ping of our own when nothing comes, and some early on
    uint32_t ping_ms_;                             // session thread: when the last ping of our own went out
    uint32_t phone_ms_;                            // session thread: when its first frame was decrypted
    unsigned early_pings_;                         // session thread: how many went out early on
    bool ping_answered_;                           // session thread: the phone has answered one in this session
    bool screen_away_;                             // session thread: the phone was told that iDrive has the screen
    bool quiet_told_;                              // session thread: the log has it
    volatile bool silent_end_;                     // whoever finds the phone silent, before it ends the connection: see outcome()
    VideoFocusCallback focus_cb_;
    void* focus_user_data_;
    NavStatusCallback nav_cb_;
    NavStatusCallback media_cb_;
    void* media_user_data_;
    void* nav_user_data_;
    MicRequestCallback mic_cb_;
    void* mic_user_data_;
    bool mic_open_;                                       // guarded by queue_mutex_
    std::vector<std::vector<uint8_t> > mic_queue_;        // guarded by queue_mutex_
    uint32_t mic_sent_;                                   // session thread
    std::vector<uint8_t> mic_message_scratch_;            // session thread: timestamped PCM plaintext
    void setMicOpen(bool on);                             // session thread only
    bool sendMicFrame(const std::vector<uint8_t>& pcm);   // session thread only
    bool sendMicOpenResponse(uint8_t channel);            // session thread only
    bool sendBindingResponse(uint8_t channel);
    // Sensor channel (ch 1): answer SensorStartRequest and publish night mode, driving status and what the car says.
    bool sendSensorStartResponse(uint8_t channel, bool ok);
    // Bluetooth channel (ch 15): answer the phone's BluetoothPairingRequest. already_paired=true makes the phone skip
    // the pairing exchange and connect HFP to the address advertised in service discovery - that link carries calls.
    bool sendBluetoothPairingResponse(uint8_t channel, bool alreadyPaired);
    bool sendSensorEvent(uint32_t sensor_type);
    pthread_mutex_t queue_mutex_;
    bool input_ready_;                       // guarded by queue_mutex_
    int wake_pipe_[2];                       // a byte wakes the session thread out of select()
    void wakeSessionThread();

    // Socket ownership: only the session thread closes the fd (at the end of sessionLoop).
    // stop()/start() merely shutdown() it to wake the thread and then join. fd_mutex_ keeps
    // "shutdown(fd)" from racing with the thread releasing that fd number.
    ExternalPhone* external_;          // guarded by fd_mutex_
    int client_fd_;
    int running_;                      // guarded by fd_mutex_; use isRunning()/setRunning()
    pthread_t thread_;
    pthread_mutex_t lifecycle_mutex_;   // serialises start()/stop() (accept thread vs main thread)
    pthread_mutex_t fd_mutex_;
    AACryptor cryptor_;
    SessionEndedCallback disconnect_cb_;
    void* disconnect_user_data_;
    VideoFrameCallback video_cb_;
    void* video_user_data_;
    CodecConfigCallback config_cb_;
    void* config_user_data_;
    uint16_t aa_minor_;              // protocol minor version this session asked for (NBT_AA_MINOR, default 6)

    uint32_t av_session_[32];    // AV session id per channel from START_INDICATION; echoed in media acks (session thread)
    std::map<uint8_t, std::vector<uint8_t> > reassembly_;
    // Unfinished messages of all channels: together at most kMaxReassembly, or all are dropped.
    enum { kMaxReassembly = 16 * 1024 * 1024 };
    size_t reassemblyHeld() const;
    bool plain_told_;            // session thread: a plain frame on a channel other than 0 after the handshake was logged
    std::map<uint8_t, uint32_t> reassembly_total_;   // size the phone announced on the FIRST fragment
    std::map<uint8_t, uint32_t> reassembly_wire_;    // sum of the fragment length fields
    uint32_t media_frames_;
    std::vector<uint8_t> sps_pps_cache_;

    // TLS records from the phone (session thread): AES-GCM records carry the sender's sequence number as their
    // explicit nonce, so a gap or a repeat shows a record that went missing or arrived out of order.
    void checkRxRecord(uint8_t channel, uint8_t flags, const std::vector<uint8_t>& payload);
    uint64_t rx_seq_next_;
    bool rx_seq_known_;
    uint32_t rx_records_;
    bool decrypted_any_;       // session thread: see outcome()
    uint32_t undecrypted_;     // session thread: frames in a row that failed to decrypt (0 again after one that did)

    // The last frames from the phone (session thread), printed when the phone goes silent.
    struct RxNote { double t; uint8_t channel; uint8_t flags; uint16_t length; uint16_t msg_id; };
    enum { kRxNotes = 12 };
    RxNote rx_notes_[kRxNotes];
    uint32_t rx_note_count_;
    double rx_start_s_;
    void noteRx(uint8_t channel, uint8_t flags, uint16_t length);
    void noteRxMsg(uint16_t msg_id);
    void dumpRxNotes();
};

} // namespace nbt

#endif // AA_SESSION_HPP
