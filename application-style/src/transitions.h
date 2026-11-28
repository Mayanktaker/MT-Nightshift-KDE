/*
 * © Mayanktaker Computers & Web Development | https://mayanktaker.com
 * SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development <https://mayanktaker.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 *
 * State transitions: a small clock the style's colour cues read, so a hover or
 * focus change fades over 120 ms instead of snapping.
 */
#pragma once

#include "stylepainting.h"

namespace mtstyle
{

// One widget's current cue, keyed by the widget and the cue it belongs to.
enum class Cue { Hover, Focus, Selection };

// Advances one cue toward its target and returns the colour to paint now. The
// first call for a key snaps (no fade on a fresh paint); later calls blend over
// the platform's duration. A nullptr widget or a zero duration returns the target.
QColor easedColour(QWidget *widget, Cue cue, const QColor &to);
// Drops a widget's entries; called when the widget is destroyed.
void forgetTransitions(const QWidget *widget);
// Clears every entry, for tests and for a palette change that invalidates them.
void clearTransitions();

} // namespace mtstyle
