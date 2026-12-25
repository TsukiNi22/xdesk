/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/11/2026 by @author Tsukini

File Name:
##  @file Stream.hpp

File Description:
##  Capture thread of the host: grabs the screen at the asked rate and encodes it for each ready session
\**************************************************************/

#ifndef STREAM_H
    #define STREAM_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                                // _hot, _cold, _nodiscard
    #include "../../desktop/capture/IScreenCapture.hpp"       // xdesk::platform::IScreenCapture
    #include "../../video/frame/FrameEncoder.hpp"             // xdesk::platform::FrameEncoder
    #include "FlowControl.hpp"                                // xdesk::host::FlowControl
    #include <QByteArray>                                     // QByteArray
    #include <algorithm>                                      // std::max
    #include <QObject>                                        // QObject
    #include <QString>                                        // QString
    #include <cstdint>                                        // std::uint32_t
    #include <QTimer>                                         // QTimer
    #include <QPoint>                                         // QPoint
    #include <memory>                                         // std::unique_ptr
    #include <QRectF>                                         // QRectF
    #include <QSize>                                          // QSize
    #include <QHash>                                          // QHash

namespace xdesk::host { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct StreamClient {
    platform::FrameEncoder encoder; // what this client already has
    FlowControl flow; // frames in flight and quality, from the bandwidth and the ping of this client
    int quality = 70; // jpeg quality
    double scale = 1.0; // frame scale asked by the client
    bool palette = false; // the client decodes the palette tiles (used while its link is the bottleneck)
    bool copy = false; // the client applies the copy tiles (scroll)
    int codecs = 0; // video codecs the client decodes (VIDEO_* bits: used for the large moves while its link is the bottleneck)
    QString videoName = ""; // video encoder in use for it (logged when it changes)
    QString chosen = ""; // encoder chosen from the bench for its link ("" = the default order)
    double chosenMbits = 0.0; // bandwidth of that choice (chosen again when it moves by 30 %)
    qint64 chosenAt = 0; // ms of the last look
    bool ordered = true; // its frames arrive in the order they are sent (one tcp socket: no udp, no extra lane)
    bool settling = false; // ordered again, frames of the other paths may still be on their way: no copy until none is in flight
    double effective = 0.0; // scale applied: the asked one, capped by the max height of the host (0 = not computed yet)
    int fps = 30; // cap
    bool paused = false; // the client does not look at the screen (terminal tab, hidden page): no frame
    qint64 lastFrame = 0; // ms of the last frame sent
    qint64 idle = 0; // cacheKey of a captured frame that had nothing new for this client (skipped while the capture gives it again)
    qint64 lastTick = 0; // ms of the last tick that saw this client
    qint64 blocked = 0; // ms of the current second a frame was due but the window was full
    qint64 second = 0; // ms the current second of pressure started
};

//----------------------------------------------------------------//
/* CLASS */

// Lives in its own QThread: every public slot is called through queued connections / QMetaObject::invokeMethod
class Stream: public QObject {
    Q_OBJECT

    private:
        std::unique_ptr<platform::IScreenCapture> _capture; // created in the thread
        QHash<QString, StreamClient> _clients; // session id -> state
        QTimer* _timer = nullptr; // 4 ms tick: frame pacing (created in the thread)
        QTimer* _idle = nullptr; // closes the capture a while after the last viewer left
        QPoint _cursor = {-1, -1}; // last cursor sent
        quint32 _shapeSerial = 0; // last cursor shape sent
        QSize _size; // captured screen size
        QString _backend = ""; // name of the capture backend
        int _maxHeight = 0; // frames at most this tall, the width follows (0 = the screen size)
        bool _autoResolution = true; // the flow control may lower the resolution of a client whose link cannot follow
        bool _video = true; // the large moves go as video to the clients that decode it while their link is the bottleneck
        QString _prefer = "auto"; // codec asked (auto, h264, hevc, av1)
        bool _hardware = true; // the gpu encoders may be used

        // ---------- Pre-Function -------- //
        void tick_(void);
        _hot _nodiscard bool pace_(const qint64 now); // false = no client can take a frame now (pressure signals sent)
        _hot void serve_(const QString& session, StreamClient& client, const QImage& frame, QHash<int, QImage>& scaled, const qint64 now); // frame of one client, scaled = frames shared by scale
        _hot void tune_(StreamClient& client, const int height, const qint64 interval, const qint64 now); // encoder options from the state of its link (height = its frame)
        void chooseEncoder_(StreamClient& client, const int height, const bool linkBound, const qint64 now); // video encoder from the bench
        _hot void fitLink_(StreamClient& client, const qint64 interval) const; // refine budget and video bitrate of the link
        _hot void sendCursor_(void); // position and shape when they change
        void openCapture_(void); // first viewer: the capture starts only now (the Wayland portal asks the user here)
        void openIfWatched_(void); // the capture opened when a client looks at the screen (not paused)
        void closeCapture_(void); // no viewer anymore: the screen is released

    public slots:
        // ---------- Pre-Function -------- //
        void start(void); // prepare the timers (the capture waits for the first viewer)
        void stop(void);
        void addClient(const QString& session, const int quality, const double scale, const int fps, const bool palette = false, const bool copy = false, const int codecs = 0); // what the client decodes: lossless palette tiles, copy (scroll) tiles, video frames (VIDEO_* bits)
        void removeClient(const QString& session);
        void ack(const QString& session, const std::uint32_t id);
        void setQuality(const QString& session, const int quality, const double scale, const int fps);
        void refresh(const QString& session); // next frame complete
        void setOrdered(const QString& session, const bool ordered); // false: the copy tiles and the video frames stop (a complete frame if some were sent)
        void setPaused(const QString& session, const bool paused);
        void setAutoResolution(const bool enabled); // setting autoResolution (every client)
        void setVideoCodec(const QString& prefer, const bool hardware); // settings videoCodec / hardwareVideo (every client)
        void setView(const QString& session, const QRectF& view); // part of the screen this client shows (share of the frame): only its tiles are sent

        // ------------ Function ---------- //
        inline void setMaxHeight(const int height) {this->_maxHeight = std::max(0, height);}; // 0 = the screen size
        inline void setVideo(const bool enabled)   {this->_video = enabled;}; // setting h264 (every client)

    public:
        // ---------- Constructor --------- //
        explicit Stream(QObject* parent = nullptr);

        // ----------- Destructor --------- //
        ~Stream() override;

    signals:
        void ready(const QSize& size, const QString& backend);
        void closed(void); // capture released (no viewer)
        void failed(const QString& error);
        void frame(const QString& session, const QByteArray& message); // Binary::Frame for this session
        void cursor(const QPoint& position); // Binary::Cursor for every session
        void cursorShape(const QImage& shape, const QPoint& hotspot); // the cursor changed of shape (metadata of the capture)
        void cursorMode(const bool embedded); // the cursor is drawn in the frames (true) or by the viewers (false)
        void resized(const QSize& size);
        void scaled(const QString& session, const double scale); // scale applied to the frames of this session (input / cursor mapping)
        void pressure(const QString& session, const double pressure); // every second: 0 = the path keeps up, 1 = held back the whole time (full window, lowered quality)
        void encoder(const QString& session, const QString& name); // the video encoder of this session changed (h264_nvenc, openh264...)
};

} // namespace end
#endif /* STREAM_H */
