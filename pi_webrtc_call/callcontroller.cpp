#include "callcontroller.h"
#include <gst/app/gstappsink.h>
#include <gst/sdp/sdp.h>
#include <QMetaObject>
#include <QFile>

RemoteImageProvider::RemoteImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image) {}

void RemoteImageProvider::setFrame(const QImage &img) {
    QMutexLocker locker(&m_mutex);
    m_frame = img.copy();
}

QImage RemoteImageProvider::requestImage(const QString &, QSize *size, const QSize &requestedSize) {
    QMutexLocker locker(&m_mutex);
    QImage out = m_frame.isNull() ? QImage(640, 360, QImage::Format_RGB888) : m_frame;
    if (size) *size = out.size();
    if (requestedSize.isValid()) {
        out = out.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return out;
}

callcontroller::callcontroller(RemoteImageProvider *provider, QObject *parent)
    : QObject(parent), m_provider(provider) {
    connect(&m_signaling, &signalingclient::connected, this, [this]() {
        emit statusChanged("Đã kết nối Signaling WebSocket");
    });
    connect(&m_signaling, &signalingclient::disconnected, this, [this]() {
        emit statusChanged("Mất kết nối Signaling WebSocket");
    });
    connect(&m_signaling, &signalingclient::sdpReceived, this, &callcontroller::onSdpReceived);
    connect(&m_signaling, &signalingclient::iceReceived, this, &callcontroller::onIceReceived);
}

callcontroller::~callcontroller() {
    hangUp();
}

void callcontroller::connectSignaling(const QString &url) {
    emit statusChanged("Đang kết nối WS: " + url);
    m_signaling.connectToServer(url);
}

GstFlowReturn callcontroller::onNewSample(GstElement *sink, gpointer user_data) {
    auto *self = static_cast<callcontroller *>(user_data);
    GstSample *sample = gst_app_sink_pull_sample(GST_APP_SINK(sink));
    if (!sample) return GST_FLOW_ERROR;

    GstBuffer *buffer = gst_sample_get_buffer(sample);
    GstCaps *caps = gst_sample_get_caps(sample);
    if (!buffer || !caps) {
        gst_sample_unref(sample);
        return GST_FLOW_OK;
    }

    GstStructure *s = gst_caps_get_structure(caps, 0);
    int width = 0, height = 0;
    gst_structure_get_int(s, "width", &width);
    gst_structure_get_int(s, "height", &height);

    GstMapInfo map;
    if (gst_buffer_map(buffer, &map, GST_MAP_READ) && width > 0 && height > 0) {
        // GStreamer canh lề hàng ảnh RGB theo bội số của 4 byte
        int stride = GST_ROUND_UP_4(width * 3);
        if (static_cast<int>(map.size) >= stride * height) {
            QImage img(map.data, width, height, stride, QImage::Format_RGB888);
            self->m_provider->setFrame(img);
            QMetaObject::invokeMethod(self, "remoteFrameUpdated", Qt::QueuedConnection);
        }
        gst_buffer_unmap(buffer, &map);
    }

    gst_sample_unref(sample);
    return GST_FLOW_OK;
}

void callcontroller::onPadAdded(GstElement *webrtc, GstPad *pad, gpointer user_data) {
    auto *self = static_cast<callcontroller *>(user_data);
    if (GST_PAD_DIRECTION(pad) != GST_PAD_SRC) return;

    // Lấy trực tiếp GstBin cấp cha của phần tử đang giữ pad để đảm bảo cùng cấp phân cấp
    GstObject *padParent = gst_object_get_parent(GST_OBJECT(pad));
    GstObject *targetBinObj = padParent ? gst_object_get_parent(padParent) : nullptr;
    GstBin *targetBin = targetBinObj ? GST_BIN(targetBinObj) : GST_BIN(self->m_pipeline);

    GstCaps *caps = gst_pad_get_current_caps(pad);
    if (!caps) caps = gst_pad_query_caps(pad, nullptr);

    const gchar *media = nullptr;
    const gchar *encoding = nullptr;
    if (caps && !gst_caps_is_empty(caps)) {
        const GstStructure *st = gst_caps_get_structure(caps, 0);
        media = gst_structure_get_string(st, "media");
        encoding = gst_structure_get_string(st, "encoding-name");
    }

    bool isNonVideo = (media && g_strcmp0(media, "video") != 0);
    bool isAuxStream = (encoding && (g_ascii_strcasecmp(encoding, "rtx") == 0 ||
                                     g_ascii_strcasecmp(encoding, "red") == 0 ||
                                     g_ascii_strcasecmp(encoding, "ulpfec") == 0));

    if (isNonVideo || isAuxStream) {
        if (caps) gst_caps_unref(caps);
        GstElement *fakesink = gst_element_factory_make("fakesink", nullptr);
        if (fakesink && targetBin) {
            g_object_set(fakesink, "sync", FALSE, "async", FALSE, nullptr);
            gst_bin_add(targetBin, fakesink);
            gst_element_sync_state_with_parent(fakesink);
            GstPad *sinkPad = gst_element_get_static_pad(fakesink, "sink");
            gst_pad_link(pad, sinkPad);
            gst_object_unref(sinkPad);
        }
        if (targetBinObj) gst_object_unref(targetBinObj);
        if (padParent) gst_object_unref(padParent);
        return;
    }
    if (caps) gst_caps_unref(caps);

    GstElement *depay = gst_element_factory_make("rtpvp8depay", nullptr);
    GstElement *dec = gst_element_factory_make("vp8dec", nullptr);
    GstElement *conv = gst_element_factory_make("videoconvert", nullptr);
    GstElement *capsfilter = gst_element_factory_make("capsfilter", nullptr);
    GstElement *sink = gst_element_factory_make("appsink", nullptr);

    if (!targetBin || !depay || !dec || !conv || !capsfilter || !sink) {
        QString missing = QString("Thiếu element: bin=%1 depay=%2 dec=%3")
                              .arg(targetBin != nullptr).arg(depay != nullptr).arg(dec != nullptr);
        if (depay) gst_object_unref(depay);
        if (dec) gst_object_unref(dec);
        if (conv) gst_object_unref(conv);
        if (capsfilter) gst_object_unref(capsfilter);
        if (sink) gst_object_unref(sink);
        if (targetBinObj) gst_object_unref(targetBinObj);
        if (padParent) gst_object_unref(padParent);
        QMetaObject::invokeMethod(self, [self, missing]() {
            emit self->statusChanged(missing);
        }, Qt::QueuedConnection);
        return;
    }

    GstCaps *rgbCaps = gst_caps_new_simple("video/x-raw",
                                           "format", G_TYPE_STRING, "RGB",
                                           nullptr);
    g_object_set(capsfilter, "caps", rgbCaps, nullptr);
    gst_caps_unref(rgbCaps);

    g_object_set(sink, "emit-signals", TRUE, "max-buffers", 2, "drop", TRUE, nullptr);
    g_signal_connect(sink, "new-sample", G_CALLBACK(onNewSample), self);

    gst_bin_add_many(targetBin, depay, dec, conv, capsfilter, sink, nullptr);
    if (!gst_element_link_many(depay, dec, conv, capsfilter, sink, nullptr)) {
        if (targetBinObj) gst_object_unref(targetBinObj);
        if (padParent) gst_object_unref(padParent);
        QMetaObject::invokeMethod(self, [self]() {
            emit self->statusChanged("Lỗi link nội bộ nhánh giải mã VP8");
        }, Qt::QueuedConnection);
        return;
    }

    gst_element_sync_state_with_parent(sink);
    gst_element_sync_state_with_parent(capsfilter);
    gst_element_sync_state_with_parent(conv);
    gst_element_sync_state_with_parent(dec);
    gst_element_sync_state_with_parent(depay);

    GstPad *sinkPad = gst_element_get_static_pad(depay, "sink");
    GstPadLinkReturn ret = gst_pad_link(pad, sinkPad);

    if (ret != GST_PAD_LINK_OK) {
        GstObject *depayParent = gst_object_get_parent(GST_OBJECT(depay));
        QString diag = QString("Lỗi pad (%1): padP=%2, bin=%3, depayP=%4")
                           .arg(ret)
                           .arg(padParent ? GST_OBJECT_NAME(padParent) : "null")
                           .arg(targetBinObj ? GST_OBJECT_NAME(targetBinObj) : "null")
                           .arg(depayParent ? GST_OBJECT_NAME(depayParent) : "null");
        if (depayParent) gst_object_unref(depayParent);
        gst_object_unref(sinkPad);
        if (targetBinObj) gst_object_unref(targetBinObj);
        if (padParent) gst_object_unref(padParent);
        QMetaObject::invokeMethod(self, [self, diag]() {
            emit self->statusChanged(diag);
        }, Qt::QueuedConnection);
        return;
    }

    gst_object_unref(sinkPad);
    if (targetBinObj) gst_object_unref(targetBinObj);
    if (padParent) gst_object_unref(padParent);

    QMetaObject::invokeMethod(self, [self]() {
        emit self->statusChanged("Đang nhận luồng video từ peer...");
    }, Qt::QueuedConnection);
}
void callcontroller::onNegotiationNeeded(GstElement *webrtc, gpointer user_data) {
    auto *self = static_cast<callcontroller *>(user_data);
    GstPromise *promise = gst_promise_new_with_change_func(
        +[](GstPromise *p, gpointer data) {
            auto *ctrl = static_cast<callcontroller *>(data);
            const GstStructure *reply = gst_promise_get_reply(p);
            GstWebRTCSessionDescription *offer = nullptr;
            gst_structure_get(reply, "offer", GST_TYPE_WEBRTC_SESSION_DESCRIPTION, &offer, nullptr);
            if (offer) {
                g_signal_emit_by_name(ctrl->m_webrtc, "set-local-description", offer, nullptr);
                gchar *sdp_text = gst_sdp_message_as_text(offer->sdp);
                QString sdpStr = QString::fromUtf8(sdp_text);
                g_free(sdp_text);
                gst_webrtc_session_description_free(offer);

                // Chuyển việc gửi WebSocket và cập nhật UI về luồng chính của Qt
                QMetaObject::invokeMethod(ctrl, [ctrl, sdpStr]() {
                    ctrl->m_signaling.sendSdp("offer", sdpStr);
                    emit ctrl->statusChanged("Đã gửi SDP offer, đang chờ answer...");
                }, Qt::QueuedConnection);
            }
            gst_promise_unref(p);
        },
        self, nullptr);
    g_signal_emit_by_name(webrtc, "create-offer", nullptr, promise);
}

void callcontroller::onIceCandidate(GstElement *, guint mline_index, gchar *candidate, gpointer user_data) {
    auto *self = static_cast<callcontroller *>(user_data);
    if (candidate) {
        int index = static_cast<int>(mline_index);
        QString candStr = QString::fromUtf8(candidate);

        // Chuyển việc gửi ICE candidate về luồng chính của Qt
        QMetaObject::invokeMethod(self, [self, index, candStr]() {
            self->m_signaling.sendIce(index, candStr);
        }, Qt::QueuedConnection);
    }
}

void callcontroller::onSdpReceived(const QString &type, const QString &sdpStr) {
    if (!m_webrtc) return;

    GstSDPMessage *sdp = nullptr;
    gst_sdp_message_new(&sdp);
    if (gst_sdp_message_parse_buffer(
            reinterpret_cast<const guint8 *>(sdpStr.toUtf8().constData()), -1, sdp) != GST_SDP_OK) {
        gst_sdp_message_free(sdp);
        return;
    }

    if (type == "offer") {
        GstWebRTCSessionDescription *offer =
            gst_webrtc_session_description_new(GST_WEBRTC_SDP_TYPE_OFFER, sdp);
        g_signal_emit_by_name(m_webrtc, "set-remote-description", offer, nullptr);
        gst_webrtc_session_description_free(offer);

        GstPromise *promise = gst_promise_new_with_change_func(
            +[](GstPromise *p, gpointer data) {
                auto *ctrl = static_cast<callcontroller *>(data);
                const GstStructure *reply = gst_promise_get_reply(p);
                GstWebRTCSessionDescription *answer = nullptr;
                gst_structure_get(reply, "answer", GST_TYPE_WEBRTC_SESSION_DESCRIPTION, &answer, nullptr);
                if (answer) {
                    g_signal_emit_by_name(ctrl->m_webrtc, "set-local-description", answer, nullptr);
                    gchar *sdp_text = gst_sdp_message_as_text(answer->sdp);
                    QString ansStr = QString::fromUtf8(sdp_text);
                    g_free(sdp_text);
                    gst_webrtc_session_description_free(answer);

                    // Chuyển việc gửi SDP answer về luồng chính của Qt
                    QMetaObject::invokeMethod(ctrl, [ctrl, ansStr]() {
                        ctrl->m_signaling.sendSdp("answer", ansStr);
                        emit ctrl->statusChanged("Đã gửi SDP answer, đang kết nối ICE...");
                    }, Qt::QueuedConnection);
                }
                gst_promise_unref(p);
            },
            this, nullptr);
        g_signal_emit_by_name(m_webrtc, "create-answer", nullptr, promise);
    } else if (type == "answer") {
        GstWebRTCSessionDescription *answer =
            gst_webrtc_session_description_new(GST_WEBRTC_SDP_TYPE_ANSWER, sdp);
        g_signal_emit_by_name(m_webrtc, "set-remote-description", answer, nullptr);
        gst_webrtc_session_description_free(answer);
        emit statusChanged("Đã nhận SDP answer, đang kết nối ICE...");
    } else {
        gst_sdp_message_free(sdp);
    }
}

void callcontroller::onIceReceived(int sdpMLineIndex, const QString &candidate) {
    if (!m_webrtc) return;
    g_signal_emit_by_name(m_webrtc, "add-ice-candidate",
                          static_cast<guint>(sdpMLineIndex),
                          candidate.toUtf8().constData());
}

void callcontroller::startCall() {
    if (m_pipeline) return;

    gst_init(nullptr, nullptr);

    const char *desc =
        "webrtcbin name=webrtc stun-server=stun://stun.l.google.com:19302 "
        "v4l2src device=/dev/video0 ! video/x-raw,width=640,height=480,framerate=20/1 ! "
        "videoconvert ! vp8enc deadline=1 ! rtpvp8pay pt=96 ! "
        "application/x-rtp,media=video,encoding-name=VP8,payload=96 ! webrtc.sink_0";

    GError *err = nullptr;
    m_pipeline = gst_parse_launch(desc, &err);
    if (!m_pipeline || err) {
        emit statusChanged(QString("Lỗi pipeline: %1").arg(err ? err->message : "unknown"));
        if (err) g_error_free(err);
        return;
    }

    m_webrtc = gst_bin_get_by_name(GST_BIN(m_pipeline), "webrtc");
    g_signal_connect(m_webrtc, "pad-added", G_CALLBACK(onPadAdded), this);
    g_signal_connect(m_webrtc, "on-negotiation-needed", G_CALLBACK(onNegotiationNeeded), this);
    g_signal_connect(m_webrtc, "on-ice-candidate", G_CALLBACK(onIceCandidate), this);

    emit statusChanged("Đang khởi tạo pipeline WebRTC...");

    GstBus *bus = gst_element_get_bus(m_pipeline);
    gst_bus_add_watch(bus, +[](GstBus *, GstMessage *msg, gpointer data) -> gboolean {
        auto *ctrl = static_cast<callcontroller *>(data);
        if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
            GError *err = nullptr;
            gchar *dbg = nullptr;
            gst_message_parse_error(msg, &err, &dbg);
            qWarning() << "[GstBus ERROR]" << (err ? err->message : "") << (dbg ? dbg : "");
            QString errStr = QString("%1 (%2)")
                                 .arg(err ? QString::fromUtf8(err->message) : "Unknown error")
                                 .arg(dbg ? QString::fromUtf8(dbg).section('\n', 0, 1) : "");
            QFile f("/tmp/err.txt");
            if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                f.write(errStr.toUtf8());
                f.close();
            }
            QMetaObject::invokeMethod(ctrl, [ctrl, errStr]() {
                emit ctrl->statusChanged("Lỗi GStreamer: " + errStr);
            }, Qt::QueuedConnection);
            if (err) g_error_free(err);
            g_free(dbg);
        }
        return TRUE;
    }, this);
    gst_object_unref(bus);

    gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
}

void callcontroller::hangUp() {
    if (m_pipeline) {
        gst_element_set_state(m_pipeline, GST_STATE_NULL);
        if (m_webrtc) {
            gst_object_unref(m_webrtc);
            m_webrtc = nullptr;
        }
        gst_object_unref(m_pipeline);
        m_pipeline = nullptr;
    }
    emit statusChanged("Đã ngắt cuộc gọi");
}