/*
 * © Mayanktaker Computers & Web Development | https://mayanktaker.com
 * SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development <https://mayanktaker.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 *
 * Original work drawn from scratch with QPainter; Breeze is only the proxy base.
 */

// Control surfaces: tool buttons, tabs, menus, push buttons and meters.
#include "mtnightshiftstyle.h"
#include "stylepainting.h"
#include "stylerecognition.h"

#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QApplication>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDockWidget>
#include <QLatin1StringView>
#include <QMetaObject>
#include <QLineEdit>
#include <QListView>
#include <QTableView>
#include <QTreeView>
#include <QMainWindow>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QStyleFactory>
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <QStyleOptionFrame>
#include <QStyleOptionSlider>
#include <QStyleOptionSpinBox>

#include <cmath>
#include <QMenu>
#include <QStyleOptionMenuItem>
#include <QStyleOptionProgressBar>
#include <QStyleOptionTab>

using namespace mtstyle;

// Paints a rounded surface for tool-button interaction states; idle delegates.
bool MTNightshiftStyle::paintToolButton(const QStyleOption *option, QPainter *painter) const
{
    if (!option || !painter || option->rect.isEmpty()) {
        return false;
    }
    const bool enabled = option->state.testFlag(QStyle::State_Enabled);
    const bool hovered = enabled && option->state.testFlag(QStyle::State_MouseOver);
    const bool pressed = option->state.testFlag(QStyle::State_Sunken);
    const bool checked = option->state.testFlag(QStyle::State_On);
    // Keyboard focus is a state in its own right, not a modifier of hover: a
    // focused button under the pointer used to take this branch and lose its
    // focus cue entirely, because Breeze never gets to draw the panel.
    const bool focused = enabled && keyboardFocus(option);
    // Idle buttons stay with Breeze, and a disabled button draws no hover
    // surface at all; only a real state gets our pill.
    if (!pressed && !checked && !focused && !(enabled && hovered)) {
        return false;
    }
    const QPalette &palette = option->palette;
    const QPalette::ColorGroup group = colorGroup(option);
    const QColor windowTone = palette.color(group, QPalette::Window);
    QColor fill;
    if (pressed || checked) {
        // Tonal, not saturated: the button's symbolic icon is drawn from a pixmap
        // this style cannot recolour, so the surface has to keep the theme ink
        // legible. Disabled buttons step further towards the page on top of that.
        const QColor tonal = blend(palette.color(group, QPalette::Highlight),
                                   palette.color(group, QPalette::Window), kToolStateTint);
        fill = enabled ? tonal
                       : blend(tonal, palette.color(QPalette::Active, QPalette::Window),
                               kDisabledMute);
    } else {
        fill = blend(windowTone, palette.color(group, QPalette::WindowText), kItemHoverContrast);
    }
    const QRectF rect = hairlineRect(painter, option->rect);
    const qreal radius = qMin(kControlRadius, qMin(rect.width(), rect.height()) / 2.0);
    if (focused) {
        // The same 1px accent ring every other control gets, so keyboard focus is
        // visible regardless of pointer position or input device.
        const QColor ring = readableAccent(palette.color(group, QPalette::Highlight),
                                           fill, kFocusContrast);
        paintSurface(painter, rect, radius, kFocusOutlineWidth, fill, ring);
    } else {
        fillSurface(painter, rect, radius, fill);
    }
    return true;
}

// Rounds a tab surface while leaving its label and icon to Breeze.
bool MTNightshiftStyle::paintTabShape(const QStyleOption *option, QPainter *painter) const
{
    const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option);
    if (!tab || !painter || tab->rect.isEmpty()) {
        return false;
    }
    const QPalette &palette = option->palette;
    const bool enabled = option->state.testFlag(QStyle::State_Enabled);
    const bool hovered = enabled && option->state.testFlag(QStyle::State_MouseOver);
    // Idle tabs still get a fill of their own: delegating would bring Breeze's
    // tighter corner back. The three steps must stay visually distinct, or hover
    // is invisible — which is exactly what the flat 7% tone used to do.
    QColor fill;
    if (option->state.testFlag(QStyle::State_Selected)) {
        fill = stateFill(option);
    } else {
        fill = blend(palette.color(QPalette::Window), palette.color(QPalette::WindowText),
                     hovered ? kTabHoverContrast : kTabIdleContrast);
    }
    const QRectF rect = hairlineRect(painter, tab->rect);
    const qreal radius = qMin(kControlRadius, rect.height() / 2.0);
    fillSurface(painter, rect, radius, fill);
    return true;
}

// Paints the hover/selection pill for one menu item, in the item-view tone.
bool MTNightshiftStyle::paintMenuPill(const QStyleOption *option, QPainter *painter) const
{
    const auto *item = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
    if (!item || !painter || item->rect.isEmpty()) {
        return false;
    }
    const QColor fill = stateFill(option);
    const QRectF rect = QRectF(item->rect).adjusted(kItemInsetX, kItemInsetY,
                                                   -kItemInsetX, -kItemInsetY);
    if (rect.isEmpty()) {
        return false;
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(Qt::NoPen);
    painter->setBrush(fill);
    const qreal radius = qMin(kControlRadius, rect.height() / 2.0);
    painter->drawRoundedRect(rect, radius, radius);
    painter->restore();
    return true;
}

// Paints a menu separator inset from both edges: a full-width rule cuts the
// 15px menu corner and reads as a stray border rather than a group break.
bool MTNightshiftStyle::paintMenuSeparator(const QStyleOptionMenuItem *item, QPainter *painter) const
{
    if (!item || !painter || item->rect.isEmpty()) {
        return false;
    }
    const QPalette &palette = item->palette;
    const QPalette::ColorGroup group = colorGroup(item);
    const QColor line = blend(palette.color(group, QPalette::Window),
                              palette.color(group, QPalette::WindowText), kMenuSeparatorContrast);
    const int inset = qMin(qRound(kMenuSeparatorInset), item->rect.width() / 3);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setPen(QPen(line, 1.0));
    const qreal dpr = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
    const qreal y = (qFloor(item->rect.center().y() * dpr) + 0.5) / (dpr > 0.0 ? dpr : 1.0);
    painter->drawLine(QPointF(item->rect.left() + inset, y),
                      QPointF(item->rect.right() - inset, y));
    painter->restore();
    return true;
}

// Owns the QMenu surface; Window fill and hairline follow the control language.
bool MTNightshiftStyle::paintMenuPanel(const QStyleOption *option, QPainter *painter) const
{
    if (!option || !painter || option->rect.isEmpty()) {
        return false;
    }
    const QPalette &palette = option->palette;
    const QPalette::ColorGroup group = colorGroup(option);
    const QColor fill = palette.color(group, QPalette::Window);
    const QColor outline = blend(fill, palette.color(group, QPalette::WindowText), kFrameContrast);
    const QRectF rect = hairlineRect(painter, option->rect);
    paintSurface(painter, rect, kPopupRadius, kOutlineWidth, fill, outline);
    return true;
}

// The panel's hairline is the menu edge; Breeze's square frame would undo its corners.
bool MTNightshiftStyle::paintMenuFrame(const QStyleOption *option, QPainter *painter) const
{
    Q_UNUSED(option)
    Q_UNUSED(painter)
    return true;
}

// Draws our own line edit and check indicators, delegating all other primitives.

// Paints a rounded push button and lets Breeze draw its label, icon and focus state.
bool MTNightshiftStyle::paintPushButton(const QStyleOption *option, QPainter *painter, const QWidget *widget) const
{
    const auto *button = qstyleoption_cast<const QStyleOptionButton *>(option);
    // Command links keep Breeze's multi-line layout.
    if (!button || !painter || button->features.testFlag(QStyleOptionButton::CommandLinkButton)) {
        return false;
    }
    const QPalette &palette = button->palette;
    const QPalette::ColorGroup group = colorGroup(button);
    const bool enabled = button->state.testFlag(State_Enabled);
    const bool active = button->state.testFlag(State_Sunken) || button->state.testFlag(State_On);
    const bool hovered = button->state.testFlag(State_MouseOver) && enabled && !active;
    const bool focused = keyboardFocus(button) && enabled;
    const bool flat = button->features.testFlag(QStyleOptionButton::Flat);
    const QRectF rect = QRectF(button->rect);
    const qreal radius = qMin(kControlRadius, qMin(rect.width(), rect.height()) / 2.0);
    QColor fill = palette.color(group, QPalette::Button);
    QColor outline = blend(fill, palette.color(group, QPalette::WindowText), kFrameContrast);
    if (enabled && active) {
        fill = palette.color(group, QPalette::Highlight);
        // A pressed or checked button still needs a visible focus ring.
        outline = focused ? palette.color(group, QPalette::HighlightedText) : fill;
    } else if (focused) {
        outline = readableAccent(palette.color(group, QPalette::Highlight), fill, kFocusContrast);
    } else if (hovered) {
        outline = quietAccent(palette.color(group, QPalette::Highlight), fill);
    } else if (enabled && button->features.testFlag(QStyleOptionButton::DefaultButton)) {
        // A default button is not a hovered one. It shares the accent family but
        // stays a whisper, and the `enabled` guard keeps a disabled default from
        // taking a ring at all.
        outline = blend(fill, palette.color(group, QPalette::Highlight), kDefaultButtonTint);
    }
    if (!flat || active || hovered || focused) {
        paintSurface(painter, rect, radius, focused ? kFocusOutlineWidth : kOutlineWidth, fill, outline);
    }
    // Keep labels, icons and menu arrows clear of the rounded corners.
    QStyleOptionButton label(*button);
    label.rect = button->rect.adjusted(pushButtonLabelInset(button), 0,
                                       -pushButtonLabelInset(button), 0);
    if (enabled && active) {
        label.palette.setColor(QPalette::ButtonText,
                               palette.color(group, QPalette::HighlightedText));
    }
    baseStyle()->drawControl(CE_PushButtonLabel, &label, painter, widget);
    return true;
}

// Paints a scroll-bar handle as a rounded slug. The gutter stays one width so
// layout never moves; only the handle widens on hover, which is the feedback the
// slim 12px gutter otherwise lacks.
bool MTNightshiftStyle::paintScrollBarHandle(const QStyleOptionSlider *option, QPainter *painter,
                                             const QWidget *widget) const
{
    if (!option || !painter || !widget) {
        return false;
    }
    // Layout always comes from the base style, so the trough, sub-line buttons
    // and the handle's travel length are Breeze's; only the slug is ours, inset
    // a little further at rest and widened on hover.
    const QRect handle = subControlRect(CC_ScrollBar, option, SC_ScrollBarSlider, widget);
    if (handle.isEmpty()) {
        return false;
    }
    const QPalette &palette = option->palette;
    const QPalette::ColorGroup group = colorGroup(option);
    const bool hovered = option->state.testFlag(State_MouseOver)
        || option->state.testFlag(State_Sunken);
    const bool vertical = option->orientation == Qt::Vertical;
    // Two pixels of margin each side at rest, one on hover: the handle widens by
    // exactly 2px and stays centred, while the 12px gutter never moves.
    const qreal inset = hovered ? kScrollBarHoverInset : kScrollBarRestInset;
    const QRectF rect = vertical
        ? QRectF(handle).adjusted(inset, 0, -inset, 0)
        : QRectF(handle).adjusted(0, inset, 0, -inset);
    const qreal thickness = vertical ? rect.width() : rect.height();
    const QColor fill = blend(palette.color(group, QPalette::Window),
                              palette.color(group, QPalette::WindowText),
                              hovered ? kScrollBarHoverContrast : kScrollBarContrast);
    fillSurface(painter, rect, thickness / 2.0, fill);
    return true;
}

// Paints a borderless rounded text field and lets the widget draw its own text and cursor.

// Paints a determinate progress meter as a rounded pill; false for busy or
// vertical bars, whose animation and layout stay with Breeze.
bool MTNightshiftStyle::paintProgressBar(const QStyleOptionProgressBar *option, QPainter *painter,
                                         const QWidget * /*widget*/) const
{
    // Qt's own busy test, not `maximum == 0`: a legitimate min=max=0 bar is
    // determinate and must keep the pill, while a busy bar (0..0) is left alone.
    if (!option || !painter
        || (option->minimum == 0 && option->maximum == 0)
        || !option->state.testFlag(QStyle::State_Horizontal)) {
        return false;
    }
    const QPalette &palette = option->palette;
    const QPalette::ColorGroup group = colorGroup(option);
    const QRectF rect = QRectF(option->rect);
    const qreal radius = qMin(kControlRadius, rect.height() / 2.0);
    // The groove is one tone step below the surroundings — Base against Window —
    // so a capacity meter reads as a soft inset instead of a black slab.
    const QColor groove = blend(palette.color(group, QPalette::Window),
                                palette.color(group, QPalette::Base), 0.5);
    fillSurface(painter, rect, radius, groove);
    const qreal span = option->maximum - option->minimum;
    const qreal done = span > 0.0
        ? qBound<qreal>((option->progress - option->minimum) / span, 0.0, 1.0) : 1.0;
    QRectF fillRect;
    if (done > 0.0) {
        // The fill grows from the reading edge: left in LTR, right in RTL.
        const qreal grown = rect.width() * (1.0 - done);
        fillRect = option->direction == Qt::RightToLeft
            ? rect.adjusted(grown, 0, 0, 0)
            : rect.adjusted(0, 0, -grown, 0);
        const qreal fillRadius = qMin(qMin(kControlRadius, fillRect.height() / 4.0),
                                      fillRect.width() / 2.0);
        fillSurface(painter, fillRect, fillRadius, palette.color(group, QPalette::Highlight));
    }
    if (option->textVisible && !option->text.isEmpty()) {
        // The label can straddle the fill boundary; one ink cannot clear the
        // contrast floor on both the accent fill and the groove, so each side
        // gets the ink that belongs to it.
        const QColor onFill = palette.color(group, QPalette::HighlightedText);
        painter->save();
        painter->setPen(onFill);
        painter->setClipRect(fillRect, Qt::IntersectClip);
        painter->drawText(rect, Qt::AlignCenter, option->text);
        painter->restore();
        painter->save();
        painter->setPen(palette.color(group, QPalette::Text));
        if (!fillRect.isEmpty()) {
            // A null fillRect's aligned rect is not guaranteed empty, so the
            // hole is only punched when there is a fill to exclude.
            painter->setClipRegion(QRegion(rect.toAlignedRect()) - QRegion(fillRect.toAlignedRect()));
        }
        painter->drawText(rect, Qt::AlignCenter, option->text);
        painter->restore();
    }
    return true;
}
