/*
 * © Mayanktaker Computers & Web Development | https://mayanktaker.com
 * SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development <https://mayanktaker.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 *
 * Original work drawn from scratch with QPainter; Breeze is only the proxy base.
 */
#include "stylepainting.h"

#include <QFile>

#include "transitions.h"

#include <QAbstractSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPainterPath>

#include <cmath>

namespace mtstyle
{
// WCAG 2.1 relative luminance of an opaque colour.
qreal relativeLuminance(const QColor &color)
{
    const auto linear = [](qreal channel) {
        return channel <= 0.03928 ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF())
        + 0.0722 * linear(color.blueF());
}

// WCAG 2.1 contrast ratio between two opaque colours.
qreal contrastRatio(const QColor &first, const QColor &second)
{
    const qreal a = relativeLuminance(first), b = relativeLuminance(second);
    return (qMax(a, b) + 0.05) / (qMin(a, b) + 0.05);
}

// Blends two colours; t = 0 keeps the first, t = 1 returns the second.
QColor blend(const QColor &first, const QColor &second, qreal t)
{
    // Clamp before mixing: QColor::fromRgbF rejects channels outside [0, 1] and
    // an invalid colour would silently paint nothing.
    const qreal weight = qBound<qreal>(0.0, t, 1.0);
    const auto mix = [weight](qreal a, qreal b) { return a + (b - a) * weight; };
    return QColor::fromRgbF(mix(first.redF(), second.redF()), mix(first.greenF(), second.greenF()),
                            mix(first.blueF(), second.blueF()));
}

// Moves an accent towards white or black until it clears the contrast target, in
// HSV so hue and saturation survive the climb: a plain RGB blend towards white
// bleeds chroma, and the muted Nord accents turned grey (#7E8EA1, blue margin 35)
// instead of reading as accent rings. Dark surfaces raise value, light ones lower
// it; when value is pinned the climb falls back to the blend, and a grey accent
// simply lightens or darkens, which keeps the function finite.
QColor readableAccent(const QColor &accent, const QColor &surface, qreal target)
{
    QColor current = accent;
    // The direction is the one that can reach the higher contrast at its endpoint,
    // not the nearer half of the luminance range: on a mid-luminance surface white
    // tops out near 2:1 while black clears 9:1, and a threshold at 0.5 would pick white.
    bool lighten = contrastRatio(QColor(Qt::white), surface) >= contrastRatio(QColor(Qt::black), surface);
    for (int step = 0; step < 8 && contrastRatio(current, surface) < target; ++step) {
        QColor next = current.toHsv();
        int h = 0, s = 0, v = 0;
        next.getHsv(&h, &s, &v);
        const int moved = lighten ? qMin(255, int(v * 1.25) + 1) : qMax(0, int(v * 0.8) - 1);
        if (moved == v) {
            // Value is pinned at white or black (One Dark Pro's accent already sits at
            // V=255): only a blend that gives up some chroma can still move it.
            current = lighten ? blend(current, Qt::white, 0.2) : blend(current, Qt::black, 0.2);
            continue;
        }
        next.setHsv(h, s, moved);
        current = next;
    }
    return current;
}

QColor quietAccent(const QColor &accent, const QColor &surface)
{
    return readableAccent(blend(accent, surface, kHoverMute), surface, kOutlineContrast);
}

// Returns the palette group a control state should read its colours from.
QPalette::ColorGroup colorGroup(const QStyleOption *option)
{
    if (!option->state.testFlag(QStyle::State_Enabled)) {
        return QPalette::Disabled;
    }
    // KDE delegates (e.g. Dolphin's Places view) often omit State_Active on
    // selected items even in an active window; the palette's current group is
    // the reliable signal in that case.
    return option->state.testFlag(QStyle::State_Active)
        || option->palette.currentColorGroup() == QPalette::Active
        ? QPalette::Active : QPalette::Inactive;
}

// Device pixel ratio of the painter's target, defaulting to 1 when unknown.
qreal deviceScale(QPainter *painter)
{
    const qreal dpr = painter && painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
    return dpr > 0.0 ? dpr : 1.0;
}

// Rect inset to the centre line of a 1px hairline. At 1x this is the classic
// half-pixel inset. Above 1x a 1-logical-pixel pen is thicker than one device
// pixel, so the centre is placed half a *device* pixel in from the edge; the
// stroke then covers whole device pixels and stays crisp instead of smearing.
QRectF hairlineRect(QPainter *painter, const QRect &rect)
{
    const qreal dpr = deviceScale(painter);
    const qreal offset = 0.5 / dpr;
    return QRectF(rect).adjusted(offset, offset, -offset, -offset);
}

// Fills a rounded Sculpted surface and keeps its state outline inside the rect.
void paintSurface(QPainter *painter, const QRectF &rect, qreal radius, qreal outlineWidth,
                  const QColor &fill, const QColor &outline)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(Qt::NoPen);
    QPainterPath shape;
    shape.addRoundedRect(rect, radius, radius);
    painter->fillPath(shape, outline);
    const QRectF inner = rect.adjusted(outlineWidth, outlineWidth, -outlineWidth, -outlineWidth);
    shape.clear();
    const qreal innerRadius = qMax<qreal>(0.0, radius - outlineWidth);
    shape.addRoundedRect(inner, innerRadius, innerRadius);
    painter->fillPath(shape, fill);
    painter->restore();
}

// Fills a rounded Sculpted surface with no outline, the resting input look.
void fillSurface(QPainter *painter, const QRectF &rect, qreal radius, const QColor &fill)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(Qt::NoPen);
    QPainterPath shape;
    shape.addRoundedRect(rect, radius, radius);
    painter->fillPath(shape, fill);
    painter->restore();
}

// Horizontal inset reserved inside a push button for its label, icons and menu
// arrow. It scales with the control radius and is clamped so a small button keeps
// a usable label area; sizeHint reserves the same value or long text clips.
int pushButtonLabelInset(const QStyleOption *option)
{
    if (!option) {
        return 0;
    }
    const qreal radius = qMin(kControlRadius, qMin(option->rect.width(), option->rect.height()) / 2.0);
    return qMin(qRound(radius / 2.0), qMin(option->rect.width(), option->rect.height()) / 4);
}


// Fills a field at rest, with a quiet hover outline or a stronger focus ring.
void paintFieldSurface(QPainter *painter, const QRectF &rect, const QColor &fill, bool focused,
                       bool hovered, const QPalette &palette, QPalette::ColorGroup group,
                       const QWidget *widget)
{
    const qreal radius = qMin(kControlRadius, qMin(rect.width(), rect.height()) / 2.0);
    // Disabled wins over every interaction cue: a cached `underMouse()` or a
    // stale focus flag on a disabled field must not draw a hover ring it cannot
    // honour. This branch therefore comes before focused/hovered, matching the
    // order the indicator and tool button already use.
    if (group == QPalette::Disabled) {
        // A disabled field keeps its shape: one tone step for the whole family
        // (Base-tone and Button-tone disabled fields otherwise vanish or go
        // near-black on settings pages) plus a dimmed hairline. The step comes
        // from the enabled tones so it keeps its direction on a light scheme.
        const QColor lifted = blend(palette.color(QPalette::Active, QPalette::Window),
                                    palette.color(QPalette::Active, QPalette::WindowText),
                                    kDisabledLift);
        const QColor outline = blend(lifted, palette.color(QPalette::Disabled, QPalette::WindowText),
                                     kDisabledOutlineContrast);
        paintSurface(painter, rect, radius, kOutlineWidth, lifted, outline);
        return;
    }
    const QColor accent = palette.color(group, QPalette::Highlight);
    if (focused) {
        const QColor ring = readableAccent(accent, fill, kFocusContrast);
        const QColor shown = widget ? easedColour(const_cast<QWidget *>(widget), Cue::Focus, ring)
                                    : quietAccent(accent, fill);
        paintSurface(painter, rect, radius, kFocusOutlineWidth, fill, shown);
        return;
    }
    if (hovered) {
        const QColor outline = quietAccent(accent, fill);
        const QColor shown = widget ? easedColour(const_cast<QWidget *>(widget), Cue::Hover, outline) : fill;
        paintSurface(painter, rect, radius, kOutlineWidth, fill, shown);
        return;
    }
    fillSurface(painter, rect, radius, fill);
}

// Draws the compact status card's border as a hairline that follows its own
// rounding; Dolphin's clip path keeps the left and bottom border off exactly as
// it clips the card fill, so the border can never square the corners off again.
void paintStatusCardFrame(const QStyleOption *option, QPainter *painter)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    const QColor fill = option->palette.color(QPalette::Window);
    const QColor line = blend(fill, option->palette.color(QPalette::WindowText), kFrameContrast);
    painter->setPen(QPen(line, kOutlineWidth));
    painter->setBrush(Qt::NoBrush);
    painter->drawRoundedRect(hairlineRect(painter, option->rect), kStatusCardRadius,
                             kStatusCardRadius);
    painter->restore();
}

// Draws a chevron arrow centred in the given rect, pointing up or down; used for
// spin buttons so a hit step limit can mute its glyph, which the base style's
// generic arrow primitives cannot express.
void paintChevron(QPainter *painter, const QRectF &rect, const QColor &color, bool up)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    const QPointF centre = rect.center();
    const qreal reach = qMin(rect.width(), rect.height()) * 0.26;
    const qreal apex = up ? -reach * 0.7 : reach * 0.7;
    painter->setPen(QPen(color, qMax(1.5, rect.height() / 7.0), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath chevron;
    chevron.moveTo(centre.x() - reach, centre.y() - apex);
    chevron.lineTo(centre.x(), centre.y() + apex);
    chevron.lineTo(centre.x() + reach, centre.y() - apex);
    painter->drawPath(chevron);
    painter->restore();
}

// Draws a plus or minus centred in the given rect, the plus/minus spin symbol.
void paintPlusGlyph(QPainter *painter, const QRectF &rect, const QColor &color, bool plus)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    const QPointF centre = rect.center();
    const qreal reach = qMin(rect.width(), rect.height()) * 0.28;
    painter->setPen(QPen(color, qMax<qreal>(1.5, rect.height() / 7.0), Qt::SolidLine, Qt::RoundCap));
    painter->drawLine(centre + QPointF(-reach, 0), centre + QPointF(reach, 0));
    if (plus) {
        painter->drawLine(centre + QPointF(0, -reach), centre + QPointF(0, reach));
    }
    painter->restore();
}

// Draws the check, dash or dot mark inside an indicator rect.
void paintMark(QPainter *painter, const QRectF &rect, const QColor &color, bool radio, bool partial)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    if (radio) {
        const qreal dot = qMin(rect.width(), rect.height()) * 0.22;
        painter->setPen(Qt::NoPen);
        painter->setBrush(color);
        painter->drawEllipse(rect.center(), dot, dot);
    } else if (partial) {
        painter->setPen(QPen(color, qMax(1.5, rect.height() / 8.0), Qt::SolidLine, Qt::RoundCap));
        painter->drawLine(QPointF(rect.left() + rect.width() * 0.34, rect.center().y()),
                          QPointF(rect.right() - rect.width() * 0.34, rect.center().y()));
    } else {
        // The mark keeps clear of the chip edge: at 20px the earlier 0.26-0.76
        // span put the stroke against the corner cut and read as cramped.
        painter->setPen(QPen(color, qMax(1.5, rect.height() / 8.0), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->setBrush(Qt::NoBrush);
        QPainterPath check;
        check.moveTo(rect.left() + rect.width() * 0.32, rect.top() + rect.height() * 0.55);
        check.lineTo(rect.left() + rect.width() * 0.44, rect.top() + rect.height() * 0.70);
        check.lineTo(rect.left() + rect.width() * 0.68, rect.top() + rect.height() * 0.34);
        painter->drawPath(check);
    }
    painter->restore();
}

// Shared hover/selection fill for pill-shaped states in menus and item views.
QColor stateFill(const QStyleOption *option)
{
    const QPalette &palette = option->palette;
    const QPalette::ColorGroup group = colorGroup(option);
    const QColor windowTone = palette.color(group, QPalette::Window);
    // A disabled row must not wear an enabled pill: the same faint step as an
    // inactive selection keeps it legible without claiming it can be acted on.
    if (group == QPalette::Disabled) {
        return blend(windowTone, palette.color(group, QPalette::WindowText), kItemInactiveContrast);
    }
    if (!option->state.testFlag(QStyle::State_Selected)) {
        return blend(windowTone, palette.color(group, QPalette::WindowText), kItemHoverContrast);
    }
    if (usesAccentFill(option)) {
        return palette.color(QPalette::Active, QPalette::Highlight);
    }
    return blend(windowTone, palette.color(group, QPalette::WindowText), kItemInactiveContrast);
}

// True when a selected surface takes the accent fill rather than the muted grey
// one. Callers that recolour ink for a pill must ask this, not State_Selected, or
// the label can end up on a fill it was never chosen for. It is defined through
// colorGroup() so the fill and the ink can never disagree on one option.
bool usesAccentFill(const QStyleOption *option)
{
    return colorGroup(option) == QPalette::Active;
}

// One entry of a KDE INI file. Lines are "key=value" inside "[Group]" headers;
// comments start with '#' and surrounding whitespace is ignored, which is the
// whole format kdeglobals and .colors files use.
QString schemeEntry(const QString &path, const QString &group, const QString &key)
{
    QFile file(path);
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    QString current;
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.startsWith(u'[')) {
            current = line.mid(1, line.lastIndexOf(u']') - 1);
        } else if (current == group && line.startsWith(key + u'=')) {
            return line.mid(key.size() + 1).trimmed();
        }
    }
    return QString();
}

// A "r,g,b" scheme role; anything else reads as invalid so the caller falls back.
QColor schemeColor(const QString &path, const QString &group, const QString &role)
{
    const QStringList parts = schemeEntry(path, group, role).split(u',');
    if (parts.size() != 3) {
        return QColor();
    }
    int channels[3] = {0, 0, 0};
    for (int i = 0; i < 3; ++i) {
        bool ok = false;
        channels[i] = parts.at(i).trimmed().toInt(&ok);
        if (!ok) {
            return QColor();
        }
    }
    return QColor(channels[0], channels[1], channels[2]);
}

// The first kdeglobals on the given list that names a colour scheme. The style
// feeds it the config search path and then KConfig's defaults layer explicitly
// (see activeSchemePaths), so resolution never depends on startplasma having
// injected kdedefaults into XDG_CONFIG_DIRS.
QString firstSchemeName(const QStringList &kdeglobalsPaths)
{
    for (const QString &path : kdeglobalsPaths) {
        const QString name = schemeEntry(path, QStringLiteral("General"), QStringLiteral("ColorScheme"));
        if (!name.isEmpty()) {
            return name;
        }
    }
    return QString();
}
} // namespace mtstyle
