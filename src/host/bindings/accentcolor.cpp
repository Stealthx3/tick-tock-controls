// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "accentcolor.h"

#include <KConfigGroup>
#include <QDBusConnection>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QStandardPaths>

Q_LOGGING_CATEGORY(lcAccent, "org.ticktock.controls.accent", QtWarningMsg)

namespace
{
const QString general = QStringLiteral("General");
const QByteArray accentKey = QByteArrayLiteral("AccentColor");
// KGlobalSettings' change types (plasma-workspace, kcms-common_p.h).
constexpr int paletteChanged = 0;
// PLACEHOLDER: shown when neither an accent nor a scheme color is found
// (Breeze's highlight).
const QColor fallbackAccent(0x3d, 0xae, 0xe9);
} // namespace

QColor AccentColorBinding::readColor(const KConfigGroup &group, const char *key)
{
    // KConfig's color format ("r,g,b", "r,g,b,a" or "#rrggbb"), read here so
    // the binding needs no KConfigGui.
    const QString text = group.readEntry(key, QString()).trimmed();
    if (text.startsWith(QLatin1Char('#'))) {
        return QColor::fromString(text);
    }
    const QStringList parts = text.split(QLatin1Char(','));
    if (parts.size() != 3 && parts.size() != 4) {
        return {};
    }
    int c[4] = {0, 0, 0, 255};
    for (int i = 0; i < parts.size(); ++i) {
        bool ok = false;
        c[i] = parts[i].trimmed().toInt(&ok);
        if (!ok || c[i] < 0 || c[i] > 255) {
            return {};
        }
    }
    return QColor(c[0], c[1], c[2], c[3]);
}

QString AccentColorBinding::colorEntry(const QColor &color)
{
    return QStringLiteral("%1,%2,%3").arg(color.red()).arg(color.green()).arg(color.blue());
}

AccentColorBinding::AccentColorBinding(QObject *parent)
    : ValueBinding(parent)
    , m_config(KSharedConfig::openConfig(QStringLiteral("kdeglobals"), KConfig::CascadeConfig))
{
    ticktock::controls::BindingDescription desc;
    desc.id = "accent-color";
    desc.kind = ticktock::controls::BindingKind::Color;
    setDescription(desc);
    setCurrentLabel(QStringLiteral("Accent color")); // PLACEHOLDER: English until the shell has translations

    // Changes from System Settings, the wallpaper's accent or another tool:
    // kdeglobals written with Notify, or KGlobalSettings' PaletteChanged.
    m_watcher = KConfigWatcher::create(m_config);
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group, const QByteArrayList &names) {
        if (group.name() == general && names.contains(accentKey)) {
            reload();
        }
    });
    QDBusConnection::sessionBus().connect(QString(), QStringLiteral("/KGlobalSettings"), QStringLiteral("org.kde.KGlobalSettings"),
                                          QStringLiteral("notifyChange"), this, SLOT(onGlobalSettingsChanged(int, int)));
    // A lost notification: the file itself still brings the change.
    m_path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1String("/kdeglobals");
    m_settle.setSingleShot(true);
    m_settle.setInterval(50);
    connect(&m_settle, &QTimer::timeout, this, [this] {
        watchFile();
        reload();
    });
    connect(&m_files, &QFileSystemWatcher::fileChanged, &m_settle, qOverload<>(&QTimer::start));
    connect(&m_files, &QFileSystemWatcher::directoryChanged, &m_settle, qOverload<>(&QTimer::start));
    m_files.addPath(QFileInfo(m_path).absolutePath());
    watchFile();
    reload();
}

void AccentColorBinding::watchFile()
{
    // A writer replaces the file (a rename), which ends a watch on it.
    if (QFileInfo::exists(m_path) && !m_files.files().contains(m_path)) {
        m_files.addPath(m_path);
    }
}

AccentColorBinding::~AccentColorBinding()
{
    if (m_process) {
        m_process->disconnect(this);
        // Let a running tool finish on its own: killing it could leave
        // kdeglobals half written.
        m_process->setParent(nullptr);
        connect(m_process.data(), &QProcess::finished, m_process.data(), &QObject::deleteLater);
    }
}

QString AccentColorBinding::applyProgram() const
{
    return m_program;
}

void AccentColorBinding::setApplyProgram(const QString &program)
{
    if (program != m_program) {
        m_program = program;
        reload();
        Q_EMIT changed();
    }
}

QStringList AccentColorBinding::applyArguments() const
{
    return m_arguments;
}

void AccentColorBinding::setApplyArguments(const QStringList &arguments)
{
    if (arguments != m_arguments) {
        m_arguments = arguments;
        Q_EMIT changed();
    }
}

bool AccentColorBinding::applying() const
{
    return m_process;
}

QString AccentColorBinding::resolvedProgram() const
{
    const QString name = m_program.isEmpty() ? QStringLiteral("plasma-apply-colorscheme") : m_program;
    if (name.contains(QLatin1Char('/'))) {
        return QFileInfo(name).isExecutable() ? name : QString();
    }
    return QStandardPaths::findExecutable(name);
}

void AccentColorBinding::reload()
{
    m_config->reparseConfiguration();
    QColor color = readColor(m_config->group(general), accentKey.constData());
    if (!color.isValid() || color.alpha() == 0) {
        // No accent of its own: the scheme's selection color stands for it.
        color = readColor(m_config->group(QStringLiteral("Colors:Selection")), "BackgroundNormal");
    }
    if (!color.isValid()) {
        color = fallbackAccent;
    }
    ticktock::controls::Hsv hsv = fromQColor(color);
    // kdeglobals keeps 8 bits a channel: report the color as asked for when
    // that is what was stored, so the wheel's knob does not jump by a rounding.
    if (m_requested && toQColor(*m_requested).rgb() == color.rgb()) {
        hsv = *m_requested;
    }
    setCurrentColor(hsv);
    setCurrentAvailable(!resolvedProgram().isEmpty());
}

void AccentColorBinding::doRequestValue(double)
{
    // A color binding has no number.
}

void AccentColorBinding::doRequestColor(const ticktock::controls::Hsv &color)
{
    m_requested = color;
    m_pending = color;
    if (!m_process) {
        runNext();
    }
}

void AccentColorBinding::runNext()
{
    if (!m_pending) {
        return;
    }
    const QString program = resolvedProgram();
    if (program.isEmpty()) {
        m_pending.reset();
        setCurrentAvailable(false);
        return;
    }
    const QString code = toQColor(*m_pending).name(QColor::HexRgb);
    m_pending.reset();

    // A custom color turns the wallpaper's accent off, as on the Colors page;
    // otherwise Plasma would put the wallpaper's color back.
    KConfigGroup g = m_config->group(general);
    const bool fromWallpaper = g.readEntry("accentColorFromWallpaper", false);
    if (fromWallpaper) {
        g.writeEntry("accentColorFromWallpaper", false, KConfig::Notify);
    }
    m_config->sync();
    // If the tool fails, the wallpaper's accent comes back on (audit CT-19).
    const auto restore = [this, fromWallpaper] {
        if (fromWallpaper) {
            m_config->group(general).writeEntry("accentColorFromWallpaper", true, KConfig::Notify);
            m_config->sync();
        }
    };

    auto *process = new QProcess(this);
    m_process = process;
    process->setProgram(program);
    process->setArguments(m_arguments + QStringList{QStringLiteral("--accent-color"), code});
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QProcess::finished, this, [this, process, code, restore](int exitCode, QProcess::ExitStatus status) {
        bool failed = false;
        if (status != QProcess::NormalExit || exitCode != 0) {
            qCWarning(lcAccent) << "applying" << code << "failed:" << process->readAll().trimmed();
            restore();
            failed = true;
        } else {
            // The tool applies the scheme with the accent but does not store
            // the setting; the Colors page saves it after the colors, so do
            // the same (its ColorsSettings' AccentColor entry).
            m_config->group(general).writeEntry(accentKey.constData(), colorEntry(QColor(code)), KConfig::Notify);
            m_config->sync();
        }
        process->deleteLater();
        m_process = nullptr;
        reload();
        Q_EMIT changed();
        if (failed && !m_pending) {
            rejectRequest(); // nothing newer to apply: the wheel shows the color in use (audit CT-08)
        }
        runNext();
    });
    connect(process, &QProcess::errorOccurred, this, [this, process, restore](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) {
            return; // finished() follows
        }
        qCWarning(lcAccent) << "cannot run" << process->program();
        restore();
        process->deleteLater();
        m_process = nullptr;
        m_pending.reset();
        setCurrentAvailable(false);
        Q_EMIT changed();
        rejectRequest();
    });
    qCDebug(lcAccent) << "applying" << code;
    process->start();
    Q_EMIT changed();
}

void AccentColorBinding::onGlobalSettingsChanged(int type, int)
{
    if (type == paletteChanged) {
        reload();
    }
}
