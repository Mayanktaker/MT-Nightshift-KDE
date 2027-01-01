/*
 * © Mayanktaker Computers & Web Development | https://mayanktaker.com
 * SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development <https://mayanktaker.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 *
 * Unit checks for the shared colour maths. The image probe proves what the
 * plugin paints; this proves the helpers behave at the edges the probe never
 * renders (equal tones, extreme targets, inactive palettes).
 */
#include "stylepainting.h"
#include "transitions.h"

#include <QLineEdit>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QPalette>
#include <QStyle>

#include <cmath>
#include <cstdio>

namespace
{
int failures = 0;

void check(const char *name, bool ok, const QString &detail = {})
{
    std::printf("  %-42s %s %s\n", name, ok ? "OK" : "FAIL", qPrintable(detail));
    if (!ok) {
        ++failures;
    }
}

qreal ratio(const QColor &first, const QColor &second)
{
    return mtstyle::contrastRatio(first, second);
}
} // namespace

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    const QColor black(0, 0, 0);
    const QColor white(255, 255, 255);
    const QColor surface(16, 18, 22);

    const QColor start = mtstyle::blend(black, white, 0.0);
    const QColor middle = mtstyle::blend(black, white, 0.5);
    const QColor end = mtstyle::blend(black, white, 1.0);
    check("blend keeps the first endpoint", start == black, start.name());
    check("blend keeps the second endpoint", end == white, end.name());
    check("blend is linear at the midpoint",
          std::abs(middle.red() - 128) <= 1 && middle.green() == middle.red() && middle.blue() == middle.red(),
          middle.name());
    check("blend clamps below zero", mtstyle::blend(black, white, -1.0) == black);
    check("blend clamps above one", mtstyle::blend(black, white, 2.0) == white);

    // The transition's endpoints are the contract every render depends on: a
    // settled cue paints its target, and a cue that has not advanced paints the
    // colour it started from.
    const QColor rest(20, 30, 40);
    const QColor active(60, 120, 180);
    check("transition settles on its target", mtstyle::blend(rest, active, 1.0) == active);
    check("transition starts where it was", mtstyle::blend(rest, active, 0.0) == rest);
    check("transition mid-fade is between the two",
          std::abs(mtstyle::blend(rest, active, 0.5).green() - 75) <= 2,
          mtstyle::blend(rest, active, 0.5).name());

    // The transition clock, read through the style's own cue path. A forced
    // elapsed time stands in for sleeping, so the frame is deterministic: at
    // zero the cue is not shown yet, at the fade length it is settled.
    qputenv("MTNS_TRANSITION_MS", "120");
    qputenv("MTNS_TRANSITION_ELAPSED", "0");
    QLineEdit field;
    // First sight of a cue snaps rather than fading in from a colour nobody saw.
    check("a new cue snaps to its target",
          mtstyle::easedColour(&field, mtstyle::Cue::Focus, active) == active);
    // A move back to the colour it started from has nothing to fade, so the
    // fade below targets a third colour; two endpoints that differ prove the
    // midpoint is a real blend rather than a snap to either end.
    const QColor third(240, 200, 60);
    qputenv("MTNS_TRANSITION_ELAPSED", "60");
    const QColor midline = mtstyle::easedColour(&field, mtstyle::Cue::Focus, third);
    check("a changed cue is mid-fade halfway through",
          midline != active && midline != third, midline.name());
    qputenv("MTNS_TRANSITION_ELAPSED", "400");
    check("a changed cue settles once the fade ends",
          mtstyle::easedColour(&field, mtstyle::Cue::Focus, third) == third,
          mtstyle::easedColour(&field, mtstyle::Cue::Focus, third).name());
    qputenv("MTNS_TRANSITION_MS", "0");
    qunsetenv("MTNS_TRANSITION_ELAPSED");
    check("no animation paints the target at once",
          mtstyle::easedColour(&field, mtstyle::Cue::Hover, active) == active);
    mtstyle::forgetTransitions(&field);
    qunsetenv("MTNS_TRANSITION_MS");

    check("contrast is symmetric", std::abs(ratio(black, white) - ratio(white, black)) < 0.001);
    check("contrast of a tone with itself is 1", std::abs(ratio(surface, surface) - 1.0) < 0.001);
    check("black on white clears 21:1", ratio(black, white) >= 21.0 - 0.001,
          QString::number(ratio(black, white), 'f', 2));

    const QColor quiet(20, 22, 26);
    const QColor lifted = mtstyle::readableAccent(quiet, surface, 5.0);
    check("readableAccent reaches a 5:1 target", ratio(lifted, surface) >= 5.0 - 0.01,
          QStringLiteral("%1 %2:1").arg(lifted.name(), QString::number(ratio(lifted, surface), 'f', 2)));
    const QColor already(240, 240, 240);
    check("readableAccent leaves a sufficient accent alone",
          mtstyle::readableAccent(already, surface, 3.0) == already);
    // The climb must keep the accent's character: a blue lifted to 3.5:1 on a dark
    // surface stays blue-dominant instead of washing out to grey.
    const QColor liftedBlue = mtstyle::readableAccent(QColor(93, 114, 138), QColor(46, 52, 64), 3.5);
    check("readableAccent keeps the accent's blue margin", liftedBlue.blue() - liftedBlue.red() >= 40,
          QStringLiteral("%1 margin %2").arg(liftedBlue.name()).arg(liftedBlue.blue() - liftedBlue.red()));
    const QColor impossible = mtstyle::readableAccent(surface, surface, 21.0);
    check("readableAccent stays finite when the target is unreachable",
          impossible.isValid() && ratio(impossible, surface) > 1.0,
          QString::number(ratio(impossible, surface), 'f', 2));

    QStyleOption option;
    option.state = QStyle::State_Enabled;
    check("enabled option reads as active", mtstyle::colorGroup(&option) == QPalette::Active);
    option.state |= QStyle::State_Active;
    check("explicit active state reads as active", mtstyle::colorGroup(&option) == QPalette::Active);
    option.state = QStyle::State_Enabled;
    option.palette.setCurrentColorGroup(QPalette::Inactive);
    check("inactive palette reads as inactive", mtstyle::colorGroup(&option) == QPalette::Inactive);
    option.state = QStyle::State_None;
    option.palette.setCurrentColorGroup(QPalette::Active);
    check("missing enabled flag wins over the palette group",
          mtstyle::colorGroup(&option) == QPalette::Disabled);

    // KDE INI reading: a .colors role, a kdeglobals key, and the two ways an
    // entry can be absent. The alternate-row pill depends on this parser.
    QTemporaryFile scheme;
    check("scheme file opens", scheme.open());
    scheme.write("[General]\nName=Probe\n\n[Colors:Selection]\nBackgroundNormal=132, 165, 198\n"
                 "BackgroundAlternate=147,179,209\n");
    scheme.flush();
    const QColor alternate = mtstyle::schemeColor(scheme.fileName(), "Colors:Selection", "BackgroundAlternate");
    check("schemeColor reads an r,g,b role", alternate == QColor(147, 179, 209), alternate.name());
    const QColor spaced = mtstyle::schemeColor(scheme.fileName(), "Colors:Selection", "BackgroundNormal");
    check("schemeColor tolerates spaces", spaced == QColor(132, 165, 198), spaced.name());
    check("schemeColor ignores a missing role",
          !mtstyle::schemeColor(scheme.fileName(), "Colors:Selection", "ForegroundLink").isValid());
    check("schemeColor ignores a missing file",
          !mtstyle::schemeColor(QStringLiteral("/nonexistent/x.colors"), "Colors:Selection", "BackgroundAlternate").isValid());
    check("schemeEntry reads a kdeglobals key",
          mtstyle::schemeEntry(scheme.fileName(), "General", "Name") == QStringLiteral("Probe"));
    scheme.write("Bad=1,x,3\n");
    scheme.flush();
    check("schemeColor rejects a malformed role",
          !mtstyle::schemeColor(scheme.fileName(), "General", "Bad").isValid());

    // Scheme resolution: the name comes from the first kdeglobals that carries it,
    // with KConfig's kdedefaults layer fed explicitly — a process without Plasma's
    // XDG_CONFIG_DIRS injection (a systemd user timer, an SSH-launched app) must
    // still find the scheme the session applied.
    QTemporaryDir config;
    check("config scratch directory opens", config.isValid());
    QDir().mkpath(config.path() + "/kdedefaults");
    QFile user(config.path() + "/kdeglobals");
    QFile defaults(config.path() + "/kdedefaults/kdeglobals");
    user.open(QIODevice::WriteOnly | QIODevice::Text);
    user.write("[General]\nColorSchemeHash=abc\n");
    user.close();
    defaults.open(QIODevice::WriteOnly | QIODevice::Text);
    defaults.write("[General]\nColorScheme=MT-Probe\n");
    defaults.close();
    check("firstSchemeName skips a kdeglobals without the key",
          mtstyle::firstSchemeName({user.fileName()}).isEmpty());
    check("firstSchemeName reads the kdedefaults layer",
          mtstyle::firstSchemeName({user.fileName(), defaults.fileName()}) == QStringLiteral("MT-Probe"));

    // A mid-luminance surface is where a luminance threshold picks the wrong
    // direction: white tops out near 2:1 there while black clears 9:1.
    const QColor midSurface(168, 168, 168);
    const QColor midAccent(120, 120, 120);
    const QColor liftedMid = mtstyle::readableAccent(midAccent, midSurface, 4.5);
    check("readableAccent reaches a target on a mid-luminance surface",
          ratio(liftedMid, midSurface) >= 4.5 - 0.01,
          QStringLiteral("%1 %2:1").arg(liftedMid.name(), QString::number(ratio(liftedMid, midSurface), 'f', 2)));

    if (failures) {
        std::printf("%d colour-math check(s) failed\n", failures);
        return 1;
    }
    std::printf("all colour-math checks passed\n");
    return 0;
}
