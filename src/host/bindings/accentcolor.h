// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The built-in binding for Plasma's accent color, for the color wheel (rule
// 2.13, plate p. 42; maintainer decision 2026-11-30). It is applied the way
// System Settings' Colors page applies it: plasma-workspace's
// `plasma-apply-colorscheme --accent-color` runs the same applyScheme() over
// kdeglobals as the page, starts KWin's blend and sends KGlobalSettings'
// PaletteChanged, so running apps restyle live. The tool does not store the
// setting itself, so the binding then writes `AccentColor`, as the page does
// after the colors. Using the tool keeps the scheme logic in plasma-workspace
// instead of a copy here. It needs a display (it is a Qt GUI program).
//
// The value is `AccentColor` in kdeglobals' [General] group. With none set
// (the scheme's own accent), the binding shows the scheme's selection color.
// Picking a color turns off "accent color from wallpaper", as choosing a
// custom color on the Colors page does.
//
// The tool runs once at a time: requests that arrive while it runs are
// coalesced, and only the latest is applied next (turning the wheel fast
// would otherwise queue a run per tick).
//
// It follows changes live: through KConfigWatcher and KGlobalSettings'
// PaletteChanged when a writer announces them, and through kdeglobals itself
// when that announcement is lost (`kwriteconfig6 --notify` can exit before
// its signal leaves; tick-tock-table PR 117), so the wheel never opens on a
// stale accent.
//
// Binding id: "accent-color".

#pragma once

#include <KConfigGroup>
#include <KConfigWatcher>
#include <KSharedConfig>
#include <QFileSystemWatcher>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <qqmlregistration.h>

#include <optional>

#include <valuebinding.h>

class AccentColorBinding : public ValueBinding
{
    Q_OBJECT
    QML_NAMED_ELEMENT(AccentColor)

    /// The program that applies a color, given `--accent-color #rrggbb` after
    /// `applyArguments` (tests use a stand-in). Default: plasma-apply-colorscheme.
    Q_PROPERTY(QString applyProgram READ applyProgram WRITE setApplyProgram NOTIFY changed)
    Q_PROPERTY(QStringList applyArguments READ applyArguments WRITE setApplyArguments NOTIFY changed)
    /// True while the program runs.
    Q_PROPERTY(bool applying READ applying NOTIFY changed)

public:
    explicit AccentColorBinding(QObject *parent = nullptr);
    ~AccentColorBinding() override;

    QString applyProgram() const;
    void setApplyProgram(const QString &program);
    QStringList applyArguments() const;
    void setApplyArguments(const QStringList &arguments);
    bool applying() const;

    /// KConfig's color format, without KConfigGui.
    static QColor readColor(const KConfigGroup &group, const char *key);
    static QString colorEntry(const QColor &color);

public Q_SLOTS:
    /// Read kdeglobals again.
    void reload();

protected:
    void doRequestValue(double value) override;
    void doRequestColor(const ticktock::controls::Hsv &color) override;

private Q_SLOTS:
    void onGlobalSettingsChanged(int type, int arg);

private:
    void runNext();
    void watchFile();
    QString resolvedProgram() const;

    KSharedConfigPtr m_config;
    KConfigWatcher::Ptr m_watcher;
    QFileSystemWatcher m_files; ///< kdeglobals and its folder: a write replaces the file.
    QTimer m_settle; ///< One reload for a burst of file events.
    QString m_path;
    QString m_program;
    QStringList m_arguments;
    QPointer<QProcess> m_process;
    std::optional<ticktock::controls::Hsv> m_pending; ///< Waiting for the running tool.
    std::optional<ticktock::controls::Hsv> m_requested; ///< The last color asked for.
};
