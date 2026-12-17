// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The music control (artbook rule 1.5's Music; the maintainer's version A,
// 2026-12-16, "Planning phase/Music-control-design"): the cover in the middle
// plays and pauses; five slices round it are Volume, Next, Shuffle, Repeat
// and Previous, clockwise from the top; the tick ring round them is the
// song's progress, dragged, scrolled or flung to seek (rule 2.9: every dial
// keeps turning when flung); Back orbits outside the ring (rule 2.7), and
// opposite it, at half past four, a bead that opens the player.
//
// The pills (the maintainer, 2026-12-16): with two players or more, curved
// pills on Back's orbit, from 10 to 2 o'clock, choose one: Automatic first,
// then each player. They share that arc evenly, whatever their number. When
// one comes or goes they ease to their new places, and the pointer hits them
// where they are drawn at that moment. More than fit: the last is More.
//
// The ring. A whole turn is the whole song, so a drag moves the place with
// the pointer. A fling is told from a slow drag as on every dial (Momentum:
// tick marks a second, with its deadzone and pause rule), but coasts in
// seconds of music, coastPerTick for each tick mark's worth of speed: the
// same flick covers the same stretch of time in a short song and in a
// two-hour mix. While it is dragged or coasts, the place shown is the ring's
// own; the player gets a seek now and then (seekEvery) and one exact one at
// the end. It stops at the start and endGap before the end, so it never runs
// into another song; when the song changes meanwhile, it lets go.
//
// The model holds no look and knows no player: it reads a MusicPlayer.

#pragma once

#include "geometry.h"
#include "momentum.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace ticktock::controls
{

/// What the control reads from a player and asks of it. Times in seconds.
class MusicPlayer
{
public:
    enum class Loop { Off, List, Track };
    struct State {
        bool available = false;
        bool playing = false;
        std::string track; ///< Tells one song from the next (and one player from another).
        double length = 0; ///< 0: unknown.
        bool hasPosition = false;
        double rate = 1;
        bool canSeek = false;
        bool canPlay = false; ///< Can start or pause, whichever is next.
        bool canNext = false;
        bool canPrevious = false;
        double volume = 1;
        bool canSetVolume = false;
        bool shuffle = false;
        bool canShuffle = false;
        Loop loop = Loop::Off;
        bool canLoop = false;
        struct Source {
            std::string id; ///< Empty: automatic.
            bool chosen = false;
            bool playing = false;
            bool operator==(const Source &) const = default;
        };
        bool canOpen = false; ///< Its app can be brought to the front.
        std::vector<Source> sources; ///< What can be chosen: automatic first, then the players.
        bool operator==(const State &) const = default;
    };
    virtual ~MusicPlayer() = default;
    virtual State state() const = 0;
    virtual double position() const = 0; ///< Now; asked at any time.
    virtual void playPause() = 0;
    virtual void next() = 0;
    virtual void previous() = 0;
    virtual void seekTo(double seconds) = 0;
    virtual void setVolume(double volume) = 0;
    virtual void setShuffle(bool on) = 0;
    virtual void setLoop(Loop loop) = 0;
    virtual void choose(const std::string &id) = 0;
};

/// Sizes as shares of the radius, angles clockwise from 12 o'clock: the
/// approved drawing's. Times in milliseconds.
struct MusicMetrics {
    double cover = 0.60;
    double sliceInner = 0.64;
    double ringOuter = 1.129; ///< Until the look says (setRingOuter()).
    double ringReach = 0.045; ///< PLACEHOLDER: a press this far outside the ring still takes it.
    // Where the slices meet: Volume from the last to the first.
    double volumeEnd = 52;
    double nextEnd = 128;
    double shuffleEnd = 180;
    double repeatEnd = 232;
    double previousEnd = 308;
    double openAngle = 135; ///< The bead that opens the player, mirroring Back.
    double backAngle = 225;
    double backRadius = 16; ///< PLACEHOLDER: px at zoom 1, as every control's Back.
    double orbitGap = 6; ///< PLACEHOLDER: px at zoom 1 between the ring and Back's edge, as the reel's.
    int ticks = 60; ///< Tick marks round the ring.
    double pillsHalfSpan = 60; ///< The pills' arc: 10 to 2 o'clock.
    double pillGap = 2.4; ///< Degrees between two pills, as drawn.
    /// At most this many pills, and never so many that one would be shorter
    /// than it is thick.
    std::size_t maxPills = 8;
    double pillSlop = 8; ///< PLACEHOLDER: px at zoom 1: a press that moves less is still on the pill it began on.

    double volumeStep = 0.02; ///< Rule 2.10.
    double scrollSeek = 5; ///< PLACEHOLDER: seconds a scroll notch over the ring.
    double keySeek = 10; ///< PLACEHOLDER: seconds for Page Up and Page Down.

    /// PLACEHOLDER: seconds of music a fling covers for each tick mark of its
    /// speed and each second of the momentum's time constant. A calm flick
    /// (20 marks a second) then goes on for about 15 s, a brisk one (60, a
    /// turn a second) for about 45 s.
    double coastPerTick = 1;
    MomentumMetrics momentum; ///< The dials' and the reel's.
    /// PLACEHOLDER: this near its goal, in seconds, a coast is there: the
    /// momentum's tail would creep over the last second of music for seconds.
    double coastRest = 0.5;
    double endGap = 1; ///< PLACEHOLDER: seconds before the end where the ring stops.

    double seekEvery = 300; ///< PLACEHOLDER: at most one seek in this time while it moves,
    double seekLeast = 1; ///< PLACEHOLDER: and none for less than this many seconds' difference.
    double scrollRest = 250; ///< PLACEHOLDER: a scroll this long ago has ended: the exact seek.
    /// PLACEHOLDER: after the exact seek the control's own clock runs this
    /// long, while the player gets there.
    double hold = 1200;
    double pillsEase = 280; ///< PLACEHOLDER: the theme's controlIn, for pills finding their places.
    double volumeHold = 2000; ///< PLACEHOLDER: a volume asked for is shown this long without an answer.
};

enum class MusicPart { None, Cover, Volume, Next, Shuffle, Repeat, Previous, Ring, Back, Pill, Open };

/// One pill, as it is now.
struct MusicPill {
    std::string id; ///< The source's; MusicModel::moreId for More.
    double from = 0; ///< Degrees from 12 o'clock, -60 to 60.
    double to = 0;
    bool more = false;
    bool automatic = false;
    bool chosen = false; ///< More: the chosen one is among the rest.
    bool playing = false; ///< More: one of the rest is.
    bool leaving = false; ///< Its player has gone: it shrinks away and is not hit.
    double grown = 1; ///< 0 to 1: how much of its length it has.
};

class MusicModel
{
public:
    /// What a press, a key or a button asked for that the host has to do.
    enum class Outcome { None, Back, OpenVolume, MorePlayers, OpenPlayer };

    static constexpr const char *moreId = "\nmore"; ///< No bus name.

    explicit MusicModel(MusicPlayer &player, MusicMetrics metrics = {});

    const MusicMetrics &metrics() const { return m_metrics; }
    const MusicPlayer::State &state() const { return m_state; }

    // Where it is.
    void setGeometry(Point center, double radius, double zoom);
    /// How far the look's ring reaches from the centre; negative: not said.
    void setRingOuter(double radius);
    Point center() const { return m_center; }
    double radius() const { return m_radius; }
    double zoom() const { return m_zoom; }
    double coverRadius() const { return m_radius * m_metrics.cover; }
    double ringOuter() const { return m_ringOuter >= 0 ? m_ringOuter : m_radius * m_metrics.ringOuter; }
    Point backCenter() const;
    double backRadius() const { return m_metrics.backRadius * m_zoom; }
    MusicPart partAt(Point p) const;
    /// Where a slice starts and ends (an end past 360 for Volume).
    static bool isSlice(MusicPart part);
    void sliceAngles(MusicPart part, double *from, double *to) const;

    // The pills.
    Point openCenter() const; ///< The bead that opens the player; as large as Back.
    double orbitRadius() const { return ringOuter() + m_metrics.orbitGap * m_zoom + backRadius(); }
    const std::vector<MusicPill> &pills() const { return m_pills; }
    /// How many pills fit the arc.
    std::size_t pillsThatFit() const;
    /// The sources that More stands for.
    std::vector<std::string> moreSources() const;
    /// What it covers round its centre, orbits included, so it can be kept on
    /// screen: distances to the left, top, right and bottom.
    struct Room {
        double left = 0, top = 0, right = 0, bottom = 0;
    };
    Room room() const;

    // What it shows.
    bool enabled(MusicPart part) const; ///< False: drawn dimmed.
    bool on(MusicPart part) const; ///< Shuffle, and Repeat other than off.
    /// The stick points at a slice, or Tab at a stop: select() is for that one.
    bool stickAims() const { return m_stick != MusicPart::None; }
    MusicPart aimed() const; ///< Under the pointer or the stick; None when it can do nothing.
    MusicPart pressed() const; ///< Held, the pointer still on it.
    const std::string &aimedPill() const; ///< The pill's id when aimed() is a pill.
    const std::string &pressedPill() const;
    double position() const; ///< Seconds: the ring's own place while it is moved.
    double fraction() const; ///< Of the length, 0 to 1.
    double volume() const; ///< The one asked for until the player answers.
    bool seekable() const;
    bool dragging() const { return m_pressed == MusicPart::Ring && m_grabbed; }
    bool coasting() const { return m_momentum.active(); }
    /// Frames are needed: it coasts, or a seek or a held place is due.
    bool busy() const;

    // Input; times in milliseconds from one clock.
    void setPointerInput(bool pointer) { m_momentum.setPointer(pointer); }
    /// No coasting: the desktop asks for less motion.
    void setCoasts(bool coasts) { m_coasts = coasts; }
    /// How long the pills take to find new places, in ms; 0: at once.
    void setPillsEase(double ms) { m_pillsEase = ms; }
    void hover(Point p);
    void leave(); ///< No pointer over it.
    void press(Point p, double time);
    void move(Point p, double time);
    Outcome release(Point p, double time);
    void cancel(double time); ///< The press became something else: nothing chosen, the ring stays where it is.
    void scroll(double notches, double time); ///< Where the pointer is: the ring seeks, Volume turns.
    void twist(double degrees, double time); ///< Two fingers turn the ring.
    void aim(double angle, double tilt); ///< A stick.
    /// Tab and Shift+Tab: aims at the next stop, round and round: the pills,
    /// the bead that opens the player, Back. From the chosen pill, when none is
    /// aimed at.
    void stepStop(int direction);
    /// A stop is aimed at by stepStop().
    bool atStop() const { return m_stick == MusicPart::Pill || m_stick == MusicPart::Open || m_stick == MusicPart::Back; }
    Outcome select(); ///< Enter, A: what is aimed at, else play and pause.
    Outcome activatePill(const std::string &id);
    Outcome activate(MusicPart part);
    void stepVolume(int steps, double time);
    void stepSong(int direction);
    void stepSeek(int steps, double time); ///< By keySeek.
    /// It closes: a seek on its way is finished where the ring is.
    void finish(double time);

    /// The time goes on. Returns busy().
    bool advance(double time);
    /// The player changed.
    void playerChanged(double time);
    /// The player did not take a seek or a volume: show its own again.
    void refused(MusicPart part);

    std::function<void()> changed;
    std::function<void(int direction)> ticked; ///< The place passed a tick mark.
    /// The volume moved a step (unset: ticked instead). Its sound is the
    /// volume's, as on the Timepiece (maintainer, 2026-12-17).
    std::function<void(int direction)> volumeTicked;
    /// Shuffle or Repeat was switched: `on`, or off. Every switch in a pie
    /// sounds as it turns (maintainer, 2026-12-17).
    std::function<void(bool on)> flipped;

private:
    double limit() const; ///< The last place the ring goes to, a whole second.
    double angleAt(Point p) const;
    MusicPart partAt(Point p, std::string *pill) const;
    /// Takes the pills to what the player's sources are now.
    void layPills(double time, bool ease);
    void easePills(double time);
    void moveTo(double seconds, double time);
    void seekNow(double time);
    void finalSeek(double time);
    void letGo();
    void notify() const;

    MusicPlayer &m_player;
    MusicMetrics m_metrics;
    MusicPlayer::State m_state;
    Point m_center;
    double m_radius = 150;
    double m_zoom = 1;
    double m_ringOuter = -1;
    bool m_coasts = true;

    MusicPart m_hover = MusicPart::None;
    MusicPart m_stick = MusicPart::None;
    MusicPart m_pressed = MusicPart::None;
    bool m_inside = false; ///< The pointer is still on the pressed part.
    std::string m_hoverPill, m_stickPill, m_pressedPill;
    Point m_pressedAt;

    struct Ease {
        double from0 = 0, to0 = 0, from1 = 0, to1 = 0, grown0 = 1, grown1 = 1;
    };
    std::vector<MusicPill> m_pills;
    std::vector<Ease> m_eases; ///< One for each pill.
    std::optional<double> m_easing; ///< Since when.
    double m_pillsEase = -1; ///< Negative: the metrics'.

    Momentum m_momentum;
    bool m_grabbed = false; ///< The ring is held: the place shown is m_place.
    bool m_turned = false; ///< The held ring has been turned.
    double m_lastAngle = 0;
    double m_raw = 0; ///< Where the pointer has the place, past the ends too.
    double m_marks = 0; ///< Tick marks swept since the press.
    double m_place = 0; ///< Seconds, while it is moved.
    double m_time = 0;
    double m_lastSeek = 0;
    std::optional<double> m_sent; ///< The place of the last seek since the ring was taken.
    bool m_due = false; ///< m_place is far enough from the last seek for another.
    std::optional<double> m_scrolled; ///< When the ring was last scrolled or stepped.
    std::optional<double> m_ignoreScroll; ///< The scroll that stopped a coast, until it ends.
    struct Held {
        double place;
        double since;
    };
    std::optional<Held> m_held; ///< After the exact seek.
    std::optional<double> m_volumeAsked;
    double m_volumeSince = 0;
    double m_notches = 0;
};

} // namespace ticktock::controls
