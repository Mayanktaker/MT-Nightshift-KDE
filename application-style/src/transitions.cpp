/*
 * © Mayanktaker Computers & Web Development | https://mayanktaker.com
 * SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development <https://mayanktaker.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 *
 * State transitions: a small clock the style's colour cues read, so a hover or
 * focus change fades over 120 ms instead of snapping.
 */
#include "transitions.h"

#include <QElapsedTimer>
#include <QMetaProperty>
#include <QtGlobal>
#include <QGuiApplication>
#include <QHash>
#include <QWidget>
#include <QStyleHints>
#include <cmath>

namespace mtstyle
{
namespace
{
// A cue's fade length. 120 ms is long enough to read as motion and short enough
// to never feel like lag on a fast pointer.
constexpr int kTransitionMs = 120;

struct Track
{
    QElapsedTimer clock;
    QColor shown;      // colour painted on the previous frame
    QColor fromShown;  // colour the current fade started from
    QColor target;     // colour this cue is heading for
    bool started = false;
};

QHash<const QWidget *, QHash<int, Track>> &tracks()
{
    static QHash<const QWidget *, QHash<int, Track>> store;
    return store;
}

// Time the fade has run, in ms. Separate so a test can start the clock at an
// arbitrary point instead of sleeping and hoping.
int elapsedFor(const Track &track)
{
    // Read on every frame: a test steps the clock between calls, so caching the
    // first reading would freeze it at zero.
    bool ok = false;
    const int forced = qEnvironmentVariableIntValue("MTNS_TRANSITION_ELAPSED", &ok);
    if (forced >= 0) {
        return forced;
    }
    return int(track.clock.elapsed());
}

// Fade length in ms; zero when the platform asks for no animation.
int durationMs()
{
    const QStyleHints *hints = QGuiApplication::styleHints();
    if (!hints) {
        return kTransitionMs;
    }
    // The probe forces the fade length so a render is deterministic; a real
    // session reads the platform's widget-animation duration, 0 meaning "off".
    bool forced = false;
    const int override = qEnvironmentVariableIntValue("MTNS_TRANSITION_MS", &forced);
    if (forced) {
        return qMax(0, override);
    }
    // Qt has no public getter for this hint, so it is read once and cached.
    const int platform = hints->property("widgetAnimationDuration").toInt();
    return platform;
}

// Ease-out: fast at the start, settling at the end, so the cue arrives promptly.
qreal progress(const Track &track, int duration)
{
    const qreal raw = qBound<qreal>(0.0, elapsedFor(track) / qreal(duration), 1.0);
    return 1.0 - (1.0 - raw) * (1.0 - raw);
}
} // namespace

QColor easedColour(QWidget *widget, Cue cue, const QColor &to)
{
    const int duration = durationMs();
    if (!widget || duration == 0) {
        // No animation: copy the settled value forward so a later fade starts
        // from what is actually on screen.
        Track &settled = tracks()[widget][static_cast<int>(cue)];
        settled.shown = to;
        settled.target = to;
        settled.started = true;
        settled.clock.restart();
        return to;
    }
    Track &track = tracks()[widget][static_cast<int>(cue)];
    // A new target starts a fade from the colour painted last, so a hover
    // cancelled mid-fade reverses smoothly instead of jumping to rest first.
    if (!track.started || track.target != to) {
        if (!track.started) {
            track.shown = to;
            track.started = true;
            track.target = to;
            track.clock.restart();
            return to;
        }
        track.fromShown = track.shown;
        track.target = to;
        track.clock.restart();
    }
    const qreal t = progress(track, duration);
    // Always blend from where the fade started: blending an already-blended
    // value compounds rounding and can settle well before the fade ends. A
    // settled fade paints the target verbatim rather than a rounded blend.
    track.shown = t >= 1.0 ? to : blend(track.fromShown, to, t);
    if (t < 1.0) {
        // Ask for the next frame; the style has no clock of its own.
        widget->update();
    }
    return track.shown;
}

void forgetTransitions(const QWidget *widget)
{
    tracks().remove(widget);
}

void clearTransitions()
{
    tracks().clear();
}

} // namespace mtstyle
