// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "outputvolume.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QLoggingCategory>
#include <QTimerEvent>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include <wp/wp.h>

Q_LOGGING_CATEGORY(lcVolume, "org.ticktock.controls.volume", QtWarningMsg)

namespace
{
constexpr guint32 noNode = 0xffffffff; // SPA_ID_INVALID
constexpr int retryMs = 2000;
constexpr int cubicScale = 1; // WpMixerApiVolumeScale: WP_MIXER_API_VOLUME_SCALE_CUBIC
} // namespace

struct OutputVolumeBinding::Private {
    OutputVolumeBinding *q = nullptr;
    WpCore *core = nullptr;
    WpObjectManager *om = nullptr;
    WpPlugin *mixer = nullptr;
    WpPlugin *defaults = nullptr;
    int loading = 0;
    bool installed = false;
    guint32 node = noNode;

    // The loads finish later, maybe after this Private is gone (the binding
    // destroyed, or a retry while PipeWire is not up): each holds a weak
    // reference of its own (audit CT-06).
    static void onLoaded(GObject *source, GAsyncResult *res, gpointer data)
    {
        const std::unique_ptr<std::weak_ptr<Private>> token(static_cast<std::weak_ptr<Private> *>(data));
        GError *error = nullptr;
        const bool loaded = wp_core_load_component_finish(WP_CORE(source), res, &error);
        const std::shared_ptr<Private> self = token->lock();
        if (!loaded) {
            if (self) {
                qCWarning(lcVolume) << "WirePlumber component did not load:" << (error ? error->message : "?");
            }
            g_clear_error(&error);
        }
        if (self && --self->loading == 0) {
            self->pluginsReady();
        }
    }
    static gpointer token(const std::shared_ptr<Private> &d)
    {
        return new std::weak_ptr<Private>(d);
    }
    static void onChanged(gpointer, guint, gpointer data)
    {
        static_cast<Private *>(data)->q->refresh();
    }
    static void onDefaultsChanged(gpointer, gpointer data)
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
        qCDebug(lcVolume) << "PipeWire went away";
        // Leave the GLib callback before tearing down; retry later.
        QMetaObject::invokeMethod(self->q, [q = self->q] {
            q->disconnectFromPipeWire();
            q->refresh();
            q->m_retry.start(retryMs, q);
        }, Qt::QueuedConnection);
    }

    void pluginsReady()
    {
        mixer = wp_plugin_find(core, "mixer-api");
        defaults = wp_plugin_find(core, "default-nodes-api");
        if (!mixer || !defaults) {
            qCWarning(lcVolume) << "WirePlumber's mixer or default-nodes API is missing";
            return;
        }
        // The scale Plasma and wpctl show (0 to 100%, cubic).
        g_object_set(mixer, "scale", cubicScale, nullptr);
        g_signal_connect(mixer, "changed", G_CALLBACK(onChanged), this);
        g_signal_connect(defaults, "changed", G_CALLBACK(onDefaultsChanged), this);
        wp_core_install_object_manager(core, om);
    }
};

OutputVolumeBinding::OutputVolumeBinding(QObject *parent)
    : OutputVolumeBinding(Device::Output, parent)
{
}

InputVolumeBinding::InputVolumeBinding(QObject *parent)
    : OutputVolumeBinding(Device::Input, parent)
{
}

const char *OutputVolumeBinding::mediaClass() const
{
    return m_device == Device::Output ? "Audio/Sink" : "Audio/Source";
}

void OutputVolumeBinding::readCeiling()
{
    // Plasma's "Raise maximum volume" (plasma-pa's sliders go to 150%).
    KSharedConfig::Ptr pa = KSharedConfig::openConfig(QStringLiteral("plasmaparc"), KConfig::NoGlobals);
    pa->reparseConfiguration();
    const double ceiling = pa->group(QStringLiteral("General")).readEntry("RaiseMaximumVolume", false) ? 1.5 : 1.0;
    if (ceiling != m_ceiling) {
        m_ceiling = ceiling;
        qCDebug(lcVolume) << "maximum volume" << ceiling;
        refresh();
    }
}

OutputVolumeBinding::OutputVolumeBinding(Device device, QObject *parent)
    : ValueBinding(parent)
    , m_device(device)
{
    ticktock::controls::BindingDescription desc;
    desc.id = device == Device::Output ? "output-volume" : "input-volume";
    desc.minimum = 0;
    desc.maximum = 1; // Plasma's "raise maximum volume" makes it 1.5 (readCeiling); refresh() also raises it to a volume set higher elsewhere.
    desc.fullScale = 1;
    desc.step = 0.02; // rule 2.10: "2% or 10 seconds"
    desc.page = 0.1; // GUESS: Page Up and Page Down jump 10%, the bumpers' old jump (decision log, "Volume dial")
    desc.unit = "%";
    desc.hasToggle = true;
    desc.toggleLabel = "Mute"; // PLACEHOLDER wording
    setDescription(desc);
    setToggleBindingId(device == Device::Output ? QStringLiteral("output-mute") : QStringLiteral("input-mute"));
    {
        KSharedConfig::Ptr pa = KSharedConfig::openConfig(QStringLiteral("plasmaparc"), KConfig::NoGlobals);
        m_ceiling = pa->group(QStringLiteral("General")).readEntry("RaiseMaximumVolume", false) ? 1.5 : 1.0;
        m_paWatcher = KConfigWatcher::create(pa);
        connect(m_paWatcher.data(), &KConfigWatcher::configChanged, this, [this] {
            readCeiling();
        });
    }
    static const bool initialised = [] {
        // Not WP_INIT_SET_GLIB_LOG: GLib aborts when its log writer is set
        // twice, as when another WirePlumber user in the same process (the
        // Timepiece's MicrophoneStatus) also calls wp_init().
        wp_init(WpInitFlags(WP_INIT_ALL & ~WP_INIT_SET_GLIB_LOG));
        return true;
    }();
    (void)initialised;
    connectToPipeWire();
}

OutputVolumeBinding::~OutputVolumeBinding()
{
    disconnectFromPipeWire();
}

void OutputVolumeBinding::connectToPipeWire()
{
    d = std::make_shared<Private>();
    d->q = this;
    // GLib's default main context is the one Qt's event loop runs on Linux.
    d->core = wp_core_new(nullptr, nullptr, nullptr);
    d->om = wp_object_manager_new();
    // The device's nodes (a virtual source, as a null one, too).
    wp_object_manager_add_interest(d->om, WP_TYPE_NODE, WP_CONSTRAINT_TYPE_PW_PROPERTY, "media.class", "#s",
                                   m_device == Device::Output ? "Audio/Sink" : "Audio/Source*", nullptr);
    wp_object_manager_request_object_features(d->om, WP_TYPE_GLOBAL_PROXY, WP_PIPEWIRE_OBJECT_FEATURES_MINIMAL);
    g_signal_connect(d->om, "installed", G_CALLBACK(Private::onInstalled), d.get());
    g_signal_connect(d->om, "objects-changed", G_CALLBACK(Private::onObjectsChanged), d.get());
    g_signal_connect(d->core, "disconnected", G_CALLBACK(Private::onDisconnected), d.get());
    d->loading = 2;
    wp_core_load_component(d->core, "libwireplumber-module-default-nodes-api", "module", nullptr, nullptr, nullptr, Private::onLoaded, Private::token(d));
    wp_core_load_component(d->core, "libwireplumber-module-mixer-api", "module", nullptr, nullptr, nullptr, Private::onLoaded, Private::token(d));
    if (!wp_core_connect(d->core)) {
        qCDebug(lcVolume) << "no PipeWire to connect to; retrying";
        m_retry.start(retryMs, this);
    }
}

void OutputVolumeBinding::disconnectFromPipeWire()
{
    if (!d) {
        return;
    }
    if (d->mixer) {
        g_signal_handlers_disconnect_by_data(d->mixer, d.get());
        g_clear_object(&d->mixer);
    }
    if (d->defaults) {
        g_signal_handlers_disconnect_by_data(d->defaults, d.get());
        g_clear_object(&d->defaults);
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
    d->node = noNode;
    d.reset();
}

void OutputVolumeBinding::timerEvent(QTimerEvent *event)
{
    if (event->timerId() == m_retry.timerId()) {
        m_retry.stop();
        disconnectFromPipeWire();
        connectToPipeWire();
        return;
    }
    ValueBinding::timerEvent(event);
}

namespace
{
/// Each channel's level from mixer-api's get-volume, by channel index. Its
/// "volume" is the first channel's alone, so a balance would read as the left.
std::vector<double> channelLevels(GVariant *v)
{
    std::vector<double> levels;
    GVariant *channels = g_variant_lookup_value(v, "channelVolumes", G_VARIANT_TYPE_VARDICT);
    if (!channels) {
        return levels;
    }
    GVariantIter iter;
    g_variant_iter_init(&iter, channels);
    const gchar *index = nullptr;
    GVariant *channel = nullptr;
    while (g_variant_iter_loop(&iter, "{&sv}", &index, &channel)) {
        const std::size_t i = std::strtoul(index, nullptr, 10);
        double level = 0;
        if (i < 64 && g_variant_lookup(channel, "volume", "d", &level)) {
            if (levels.size() <= i) {
                levels.resize(i + 1, 0);
            }
            levels[i] = level;
        }
    }
    g_variant_unref(channels);
    return levels;
}
} // namespace

void OutputVolumeBinding::refresh()
{
    if (!d || !d->mixer || !d->defaults || !d->installed) {
        setCurrentAvailable(false);
        setCurrentLabel(QString());
        return;
    }
    guint32 id = noNode;
    g_signal_emit_by_name(d->defaults, "get-default-node", mediaClass(), &id);
    if (id != noNode && m_device == Device::Input) {
        // With no microphone, WirePlumber's default source is the output's
        // own monitor: the same node as the default output, so its volume is
        // the speakers'. Only a real source (the manager holds those alone)
        // is an input; else there is none.
        auto *source = static_cast<GObject *>(
            wp_object_manager_lookup(d->om, WP_TYPE_NODE, WP_CONSTRAINT_TYPE_G_PROPERTY, "bound-id", "=u", id, nullptr));
        if (source) {
            g_object_unref(source);
        } else {
            id = noNode;
        }
    }
    d->node = id;
    GVariant *v = nullptr;
    if (id != noNode) {
        g_signal_emit_by_name(d->mixer, "get-volume", id, &v);
    }
    if (!v) {
        setCurrentAvailable(false);
        setCurrentLabel(QString()); // PLACEHOLDER: no words for "no output" yet
        return;
    }
    double volume = 0;
    gboolean mute = FALSE;
    g_variant_lookup(v, "volume", "d", &volume);
    g_variant_lookup(v, "mute", "b", &mute);
    // The loudest channel, as Plasma shows it (audit CT-29).
    if (const std::vector<double> levels = channelLevels(v); !levels.empty()) {
        volume = *std::max_element(levels.begin(), levels.end());
    }
    g_variant_unref(v);

    QString label;
    if (auto *node = static_cast<WpPipewireObject *>(
            wp_object_manager_lookup(d->om, WP_TYPE_NODE, WP_CONSTRAINT_TYPE_G_PROPERTY, "bound-id", "=u", id, nullptr))) {
        for (const char *key : {"node.description", "node.nick", "node.name"}) {
            if (const gchar *s = wp_pipewire_object_get_property(node, key); s && *s) {
                label = QString::fromUtf8(s);
                break;
            }
        }
        g_object_unref(node);
    }
    qCDebug(lcVolume) << "output" << id << label << volume << (mute ? "muted" : "");
    // Up to 150% with Plasma's "raise maximum volume" on (readCeiling). A
    // volume raised higher elsewhere: the dial's range reaches it, so a turn
    // down steps down from it (audit CT-05). It never turns higher than that.
    ticktock::controls::BindingDescription desc = description();
    const double top = std::max(m_ceiling, volume);
    if (desc.maximum != top) {
        desc.maximum = top;
        setDescription(desc);
    }
    setCurrentLabel(label);
    setCurrentToggled(mute);
    setCurrentValue(volume);
    setCurrentAvailable(true);
}

void OutputVolumeBinding::doRequestValue(double value)
{
    if (!d || !d->mixer || d->node == noNode) {
        rejectRequest(); // no output to set (audit CT-08)
        return;
    }
    // mixer-api's "volume" sets every channel alike, which would flatten a
    // balance set in Plasma. With channels apart, each is scaled by the same
    // ratio, so the loudest lands on the value (audit CT-29).
    std::vector<double> levels;
    GVariant *now = nullptr;
    g_signal_emit_by_name(d->mixer, "get-volume", d->node, &now);
    if (now) {
        levels = channelLevels(now);
        g_variant_unref(now);
    }
    const double loudest = levels.empty() ? 0 : *std::max_element(levels.begin(), levels.end());
    const bool balanced = loudest > 0 && std::any_of(levels.begin(), levels.end(), [loudest](double l) {
        return std::abs(l - loudest) > 1e-6;
    });
    GVariantBuilder b = G_VARIANT_BUILDER_INIT(G_VARIANT_TYPE_VARDICT);
    if (balanced) {
        GVariantBuilder channels = G_VARIANT_BUILDER_INIT(G_VARIANT_TYPE_VARDICT);
        for (std::size_t i = 0; i < levels.size(); ++i) {
            GVariantBuilder channel = G_VARIANT_BUILDER_INIT(G_VARIANT_TYPE_VARDICT);
            g_variant_builder_add(&channel, "{sv}", "volume", g_variant_new_double(levels[i] * value / loudest));
            g_variant_builder_add(&channels, "{sv}", std::to_string(i).c_str(), g_variant_builder_end(&channel));
        }
        g_variant_builder_add(&b, "{sv}", "channelVolumes", g_variant_builder_end(&channels));
    } else {
        g_variant_builder_add(&b, "{sv}", "volume", g_variant_new_double(value));
    }
    gboolean ok = FALSE;
    g_signal_emit_by_name(d->mixer, "set-volume", d->node, g_variant_builder_end(&b), &ok);
    qCDebug(lcVolume) << "set volume" << value << (balanced ? "per channel" : "") << (ok ? "ok" : "refused");
    if (!ok) {
        rejectRequest(); // the control shows the output's volume again (audit CT-08)
    }
}

void OutputVolumeBinding::doRequestToggled(bool on)
{
    if (!d || !d->mixer || d->node == noNode) {
        return;
    }
    GVariantBuilder b = G_VARIANT_BUILDER_INIT(G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&b, "{sv}", "mute", g_variant_new_boolean(on));
    gboolean ok = FALSE;
    g_signal_emit_by_name(d->mixer, "set-volume", d->node, g_variant_builder_end(&b), &ok);
}
