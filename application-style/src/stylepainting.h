/*
 * © Mayanktaker Computers & Web Development | https://mayanktaker.com
 * SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development <https://mayanktaker.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 *
 * Original work drawn from scratch with QPainter; Breeze is only the proxy base.
 */
#pragma once

#include <QColor>
#include <QPalette>
#include <QString>
#include <QPainter>
#include <QRect>
#include <QRectF>
#include <QStyle>
#include <QStyleOption>
#include <QWidget>

namespace mtstyle
{
// Shared maximum radius for Qt control surfaces and their interaction states.
constexpr qreal kControlRadius = 10.0;
// Popup containers keep their existing outside corner radius.
constexpr qreal kPopupRadius = 15.0;
// Tooltips sit in the control tier, not the small-chip tier: 6px left them the
// sharpest rectangle on screen once the controls moved to 10px.
constexpr qreal kTipRadius = 10.0;
// WCAG non-text contrast is 3:1 for state outlines; hover sits at 3.5:1 because a
// 1px antialiased hairline loses contrast on HiDPI (One Dark Pro and Nord Day
// measured 3.05 and 3.31 against their button surface). Focus must read brighter still.
constexpr qreal kOutlineContrast = 3.5;
constexpr qreal kFocusContrast = 5.0;
// How far a hover outline is pulled toward its surface before the floor is applied.
// A bare contrast target cannot separate hover from focus: when the accent already
// clears both, readableAccent() returns it unchanged and the two rings become the
// same colour, which is exactly what happened on four of the five schemes.
constexpr qreal kHoverMute = 0.45;
// A default button is marked with a hint of the accent, not the hover ring. They
// used to share one branch, so the default state was pixel-identical to hover.
constexpr qreal kDefaultButtonTint = 0.25;
// Share of the surface tone mixed in when a disabled control must look muted.
constexpr qreal kDisabledMute = 0.65;
// Frame-line strength: the [KDE] frameContrast the suite actually ships (design.md
// section 6). This was 0.2 - the stock Breeze default - which drew every interior
// hairline three times stronger than Plasma's own seams and contradicted the
// documented "whispers rather than borders" intent.
constexpr qreal kFrameContrast = 0.05;
// How far a disabled field steps off the page tone. Mixed from the *enabled*
// Window/WindowText pair so the step points away from the surface on both
// variants: a lift on Nightshift, a recess on Dayshift. Blending the two muted
// disabled tones instead collapsed on light (Window and Button differ by only
// 5/255 there), leaving the field indistinguishable from the page.
constexpr qreal kDisabledLift = 0.075;
// Hairline contrast for disabled fields: dimmer than the resting outline so a
// greyed-out group stays quiet, but present enough to keep the shapes legible.
constexpr qreal kDisabledOutlineContrast = 0.25;
// Indicator corners scale with their size; the quiet hairline matches a field edge.
constexpr qreal kIndicatorOutlineContrast = 0.07;
// State outline thickness in logical pixels; the focus ring stays 1px and reads
// crisp, with its visibility carried by the contrast token instead of weight.
constexpr qreal kOutlineWidth = 1.0;
constexpr qreal kFocusOutlineWidth = 1.0;
// Item-view pills are inset from the row edges so selections read as cards
// rather than full-width bands, and hover stays fainter than selection.
constexpr qreal kItemInsetX = 4.0;
constexpr qreal kItemInsetY = 1.0;
// On item rows and tool buttons a fill is the *only* hover cue, so it has to be
// measurable on its own: at 7% the step was 1.13:1 on Nord Day, which is not a
// state change a user can see. 18% puts the worst case at 1.38:1 across every
// surface and palette, independently of the tab tone it used to share.
constexpr qreal kItemHoverContrast = 0.18;
constexpr qreal kItemInactiveContrast = 0.12;
// Tab strips need three distinguishable steps: an idle surface Breeze's own tab
// shape never provides, a hover step, and the selected accent fill. Idle keeps
// the 7% the flat single tone used, so tabs stay readable as tabs; hover rises
// to 13%, which is a visible step without competing with the selected accent.
// Deliberately its own constant rather than kItemHoverContrast: a tab's idle
// surface and an item's hover fill are different roles and must retune apart.
constexpr qreal kTabIdleContrast = 0.07;
constexpr qreal kTabHoverContrast = 0.13;
// Tool buttons carry monochrome symbolic icons whose colour follows the theme
// ink, and a QIcon pixmap cannot be recoloured from a style option. Their active
// state is therefore a tint of the accent towards the window tone, deep enough
// to read as "on" and light enough that the theme's own ink — text and icon
// alike — keeps its contrast. A saturated accent fill puts those icons at
// 2.23-2.31:1 on Nord Night, Nord Day and One Dark Pro.
constexpr qreal kToolStateTint = 0.55;
// Menu separators are inset so they do not cut the 15px menu corner; the line
// is quieter than the panel hairline because it sits inside the surface.
constexpr qreal kMenuSeparatorContrast = 0.14;
constexpr qreal kMenuSeparatorInset = 8.0;
// Scroll bar gutter in logical pixels. Breeze spends 21px on a gutter its 8px
// handle never fills, so a 12px gutter keeps the same handle, hover states and
// drag length while reading considerably slimmer.
constexpr int kSlimScrollBarExtent = 12;
// Handle margins inside the 12px gutter: 2px each side at rest, 1px on hover,
// so the handle widens by exactly 2px and stays centred as it does.
constexpr qreal kScrollBarRestInset = 2.0;
constexpr qreal kScrollBarHoverInset = 1.0;
// Handle tone at rest and under the pointer, as a share of the ink-ward mix.
constexpr qreal kScrollBarContrast = 0.22;
constexpr qreal kScrollBarHoverContrast = 0.34;
// Corner radius Dolphin hardcodes for its compact status card
// ("drawRoundedRect(opt.rect, 5, 5)" in DolphinStatusBar::paintEvent); the card
// frame must follow it or the border squares off the rounded fill.
constexpr qreal kStatusCardRadius = 5.0;
qreal relativeLuminance(const QColor &color);
qreal contrastRatio(const QColor &first, const QColor &second);
QColor blend(const QColor &first, const QColor &second, qreal t);
QColor readableAccent(const QColor &accent, const QColor &surface, qreal target);
// Quiet variant of the accent for hover cues, guaranteed dimmer than a focus ring.
QColor quietAccent(const QColor &accent, const QColor &surface);
QPalette::ColorGroup colorGroup(const QStyleOption *option);
// Label inset a push button must reserve on each side; sizeHint and the label
// rect both call this so a long label never clips against the rounded corner.
int pushButtonLabelInset(const QStyleOption *option);
// Rect inset to a device-snapped 1px hairline, crisp at any device pixel ratio.
QRectF hairlineRect(QPainter *painter, const QRect &rect);
void paintSurface(QPainter *painter, const QRectF &rect, qreal radius, qreal outlineWidth,
                  const QColor &fill, const QColor &outline);
void fillSurface(QPainter *painter, const QRectF &rect, qreal radius, const QColor &fill);
void paintFieldSurface(QPainter *painter, const QRectF &rect, const QColor &fill, bool focused,
                       bool hovered, const QPalette &palette, QPalette::ColorGroup group,
                       const QWidget *widget = nullptr);
void paintStatusCardFrame(const QStyleOption *option, QPainter *painter);
void paintChevron(QPainter *painter, const QRectF &rect, const QColor &color, bool up);
void paintPlusGlyph(QPainter *painter, const QRectF &rect, const QColor &color, bool plus);
void paintMark(QPainter *painter, const QRectF &rect, const QColor &color, bool radio, bool partial);
QColor stateFill(const QStyleOption *option);
bool usesAccentFill(const QStyleOption *option);
// Reads one entry of a KDE INI file such as a .colors scheme or kdeglobals
// ("Colors:Selection", "BackgroundAlternate" -> "147,179,209"); empty when the
// file or the entry is missing. Pure, so the colour-math checks can pin it.
QString schemeEntry(const QString &path, const QString &group, const QString &key);
// The same entry parsed as an "r,g,b" colour; invalid when absent or malformed.
QColor schemeColor(const QString &path, const QString &group, const QString &role);
// The first kdeglobals on the list that names a colour scheme; empty when none does.
QString firstSchemeName(const QStringList &kdeglobalsPaths);
} // namespace mtstyle
