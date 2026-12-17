// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "streamvolume.h"

#include <QFile>
#include <QLoggingCategory>
#include <QTimerEvent>

#include <algorithm>
#include <cstdlib>

#include <wp/wp.h>

#include "mprisvalues.h"

Q_LOGGING_CATEGORY(lcStreamVolume, "org.ticktock.controls.streamvolume", QtWarningMsg)

using namespace Qt::StringLiterals;

namespace ticktock::media
{
uint parentOf(uint pid, const QString &procRoot)
{
    if (pid == 0) {
        return 0;
    }
    QFile stat(procRoot + u'/' + QString::number(pid) + "/stat"_L1);
    if (!stat.open(QIODevice::ReadOnly)) {
        return 0;
    }
    // "pid (comm) state ppid ...": the name may hold spaces and parentheses.
    const QByteArray line = stat.readAll();
    const qsizetype close = line.lastIndexOf(')');
    if (close < 0) {
        return 0;
    }
    const QList<QByteArray> fields = line.mid(close + 1).simplified().split(' ');
    return fields.size() > 1 ? fields.at(1).toUInt() : 0;
}

bool streamOfPlayer(const StreamOwner &stream, uint playerPid, const QString &playerFlatpakApp,
                    const std::function<uint(uint)> &parent, const std::function<QString(uint)> &flatpakApp)
{
    if (playerPid > 1) {
        for (uint pid : stream.pids) {
            // Up through its parents; a chain is never this long.
            for (int depth = 0; pid > 1 && depth < 64; ++depth, pid = parent(pid)) {
                if (pid == playerPid) {
                    return true;
                }
            }
        }
    }
    if (!playerFlatpakApp.isEmpty()) {
        if (stream.appId == playerFlatpakApp) {
            return true;
        }
        for (uint pid : stream.pids) {
            if (flatpakApp(pid) == playerFlatpakApp) {
                return true;
            }
        }
    }
    return false;
}
} // namespace ticktock::media

namespace
{
constexpr int retryMs = 2000;
constexpr int cubicScale = 1; // WP_MIXER_API_VOLUME_SCALE_CUBIC, as OutputVolume

uint pidProperty(WpPipewireObject *object, const char *key)
{
    const gchar *s = object ? wp_pipewire_object_get_property(object, key) : nullptr;
    return s ? uint(std::strtoul(s, nullptr, 10)) : 0;
}
QString textProperty(WpPipewireObject *object, const char *key)
{
    const gchar *s = object ? wp_pipewire_object_get_property(object, key) : nullptr;
    return s ? QString::fromUtf8(s) : QString();
}

/// The loudest channel of mixer-api's get-volume, as Plasma shows it.
double loudestOf(GVariant *v)
{
    double volume = 0;
    g_variant_lookup(v, "volume", "d", &volume);
    if (GVariant *channels = g_variant_lookup_value(v, "channelVolumes", G_VARIANT_TYPE_VARDICT)) {
        GVariantIter iter;
        g_variant_iter_init(&iter, channels);
        const gchar *index = nullptr;
        GVariant *channel = nullptr;
        double loudest = -1;
        while (g_variant_iter_loop(&iter, "{&sv}", &index, &channel)) {
            double level = 0;
            if (g_variant_lookup(channel, "volume", "d", &level)) {
                loudest = std::max(loudest, level);
            }
        }
        g_variant_unref(channels);
        if (loudest >= 0) {
            volume = loudest;
        }
    }
    return volume;
}
} // namespace

struct StreamVolume::Private {
    StreamVolume *q = nullptr;
    WpCore *core = nullptr;
    WpObjectManager *om = nullptr;
    WpPlugin *mixer = nullptr;
    bool installed = false;

    static void onLoaded(GObject *source, GAsyncResult *res, gpointer data)
    {
        const std::unique_ptr<std::weak_ptr<Private>> token(static_cast<std::weak_ptr<Private> *>(data));
        GError *error = nullptr;
        const bool loaded = wp_core_load_component_finish(WP_CORE(source), res, &error);
        const std::shared_ptr<Private> self = token->lock();
        if (!loaded && self) {
            qCWarning(lcStreamVolume) << "WirePlumber's mixer API did not load:" << (error ? error->message : "?");
        }
        g_clear_error(&error);
        if (self && loaded) {
            self->mixer = wp_plugin_find(self->core, "mixer-api");
            if (!self->mixer) {
                return;
            }
            g_object_set(self->mixer, "scale", cubicScale, nullptr);
            g_signal_connect(self->mixer, "changed", G_CALLBACK(onChanged), self.get());
            wp_core_install_object_manager(self->core, self->om);
        }
    }
    static void onChanged(gpointer, guint, gpointer data)
    {
        static_cast<Private *>(data)->q->refresh();
    }
    static void onInstalled(WpObjectManager *, gpointer data)
    {
        auto *self = static_cast<Private *>(data);
        self->installed = true;
        self->q->refresh();
    }
    static void onObjectsChanged(WpObjectManager *, gpointer data)
    {
        static_cast<Private *>(data)->q->refresh();
    }
    static void onDisconnected(WpCore *, gpointer data)
    {
        auto *self = static_cast<Private *>(data);
        QMetaObject::invokeMethod(self->q, [q = self->q] {
            q->disconnectFromPipeWire();
            q->refresh();
            q->m_retry.start(retryMs, q);
        }, Qt::QueuedConnection);
    }

    /// What a stream node and its client say about who plays it.
    ticktock::media::StreamOwner ownerOf(WpPipewireObject *node) const
    {
        ticktock::media::StreamOwner owner;
        auto add = [&owner](uint pid) {
            if (pid != 0 && !owner.pids.contains(pid)) {
                owner.pids.append(pid);
            }
        };
        add(pidProperty(node, "application.process.id"));
        owner.appId = textProperty(node, "pipewire.access.portal.app_id");
        if (const uint client = pidProperty(node, "client.id"); client != 0) {
            if (auto *c = static_cast<WpPipewireObject *>(
                    wp_object_manager_lookup(om, WP_TYPE_CLIENT, WP_CONSTRAINT_TYPE_G_PROPERTY, "bound-id", "=u", client, nullptr))) {
                add(pidProperty(c, "application.process.id"));
                add(pidProperty(c, "pipewire.sec.pid"));
                if (owner.appId.isEmpty()) {
                    owner.appId = textProperty(c, "pipewire.access.portal.app_id");
                }
                g_object_unref(c);
            }
        }
        return owner;
    }
};

StreamVolume::StreamVolume(QObject *parent)
    : QObject(parent)
{
    static const bool initialised = [] {
        // As OutputVolume: not WP_INIT_SET_GLIB_LOG, which GLib takes only once.
        wp_init(WpInitFlags(WP_INIT_ALL & ~WP_INIT_SET_GLIB_LOG));
        return true;
    }();
    (void)initialised;
    connectToPipeWire();
}

StreamVolume::~StreamVolume()
{
    disconnectFromPipeWire();
}

void StreamVolume::setPlayer(uint pid, const QString &flatpakApp)
{
    if (pid == m_pid && flatpakApp == m_flatpakApp) {
        return;
    }
    m_pid = pid;
    m_flatpakApp = flatpakApp;
    refresh();
}

void StreamVolume::connectToPipeWire()
{
    d = std::make_shared<Private>();
    d->q = this;
    d->core = wp_core_new(nullptr, nullptr, nullptr);
    d->om = wp_object_manager_new();
    wp_object_manager_add_interest(d->om, WP_TYPE_NODE, WP_CONSTRAINT_TYPE_PW_PROPERTY, "media.class", "=s", "Stream/Output/Audio", nullptr);
    wp_object_manager_add_interest(d->om, WP_TYPE_CLIENT, nullptr);
    wp_object_manager_request_object_features(d->om, WP_TYPE_GLOBAL_PROXY, WP_PIPEWIRE_OBJECT_FEATURES_MINIMAL);
    g_signal_connect(d->om, "installed", G_CALLBACK(Private::onInstalled), d.get());
    g_signal_connect(d->om, "objects-changed", G_CALLBACK(Private::onObjectsChanged), d.get());
    g_signal_connect(d->core, "disconnected", G_CALLBACK(Private::onDisconnected), d.get());
    wp_core_load_component(d->core, "libwireplumber-module-mixer-api", "module", nullptr, nullptr, nullptr, Private::onLoaded,
                           new std::weak_ptr<Private>(d));
    if (!wp_core_connect(d->core)) {
        qCDebug(lcStreamVolume) << "no PipeWire to connect to; retrying";
        m_retry.start(retryMs, this);
    }
}

void StreamVolume::disconnectFromPipeWire()
{
    if (!d) {
        return;
    }
    if (d->mixer) {
        g_signal_handlers_disconnect_by_data(d->mixer, d.get());
        g_clear_object(&d->mixer);
    }
    if (d->om) {
        g_signal_handlers_disconnect_by_data(d->om, d.get());
        g_clear_object(&d->om);
    }
    if (d->core) {
        g_signal_handlers_disconnect_by_data(d->core, d.get());
        wp_core_disconnect(d->core);
        g_clear_object(&d->core);
    }
    d.reset();
}

void StreamVolume::timerEvent(QTimerEvent *event)
{
    if (event->timerId() == m_retry.timerId()) {
        m_retry.stop();
        disconnectFromPipeWire();
        connectToPipeWire();
        return;
    }
    QObject::timerEvent(event);
}

void StreamVolume::refresh()
{
    QList<uint> streams;
    double loudest = 0;
    if (d && d->mixer && d->installed && (m_pid > 1 || !m_flatpakApp.isEmpty())) {
        WpIterator *it = wp_object_manager_new_filtered_iterator(d->om, WP_TYPE_NODE, nullptr);
        GValue value = G_VALUE_INIT;
        while (wp_iterator_next(it, &value)) {
            auto *node = static_cast<WpPipewireObject *>(g_value_get_object(&value));
            const ticktock::media::StreamOwner owner = d->ownerOf(node);
            const bool ours = ticktock::media::streamOfPlayer(owner, m_pid, m_flatpakApp, [](uint pid) {
                return ticktock::media::parentOf(pid);
            }, [](uint pid) {
                return ticktock::media::flatpakAppOf(pid);
            });
            if (ours) {
                const guint32 id = wp_proxy_get_bound_id(WP_PROXY(node));
                GVariant *v = nullptr;
                g_signal_emit_by_name(d->mixer, "get-volume", id, &v);
                if (v) {
                    loudest = std::max(loudest, loudestOf(v));
                    g_variant_unref(v);
                    streams.append(id);
                }
            }
            g_value_unset(&value);
        }
        wp_iterator_unref(it);
    }
    std::sort(streams.begin(), streams.end());
    if (streams != m_streams || loudest != m_volume) {
        qCDebug(lcStreamVolume) << "player" << m_pid << m_flatpakApp << "streams" << streams << loudest;
        m_streams = streams;
        m_volume = loudest;
        Q_EMIT changed();
    }
}

bool StreamVolume::setVolume(double volume)
{
    if (!d || !d->mixer || m_streams.isEmpty()) {
        return false;
    }
    bool all = true;
    for (const uint id : std::as_const(m_streams)) {
        GVariantBuilder b = G_VARIANT_BUILDER_INIT(G_VARIANT_TYPE_VARDICT);
        g_variant_builder_add(&b, "{sv}", "volume", g_variant_new_double(std::clamp(volume, 0.0, 1.0)));
        gboolean ok = FALSE;
        g_signal_emit_by_name(d->mixer, "set-volume", id, g_variant_builder_end(&b), &ok);
        all = all && ok;
    }
    qCDebug(lcStreamVolume) << "set" << volume << "on" << m_streams << (all ? "ok" : "refused");
    return all;
}
