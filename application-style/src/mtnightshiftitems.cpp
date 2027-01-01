/*
 * © Mayanktaker Computers & Web Development | https://mayanktaker.com
 * SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development <https://mayanktaker.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 *
 * Original work drawn from scratch with QPainter; Breeze is only the proxy base.
 */

// Item views: selection and hover pills, content and frames.
#include "mtnightshiftstyle.h"
#include "stylepainting.h"
#include "stylerecognition.h"

#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QApplication>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDir>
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
#include <QStandardPaths>
#include <QStyleFactory>
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <QStyleOptionFrame>
#include <QStyleOptionSpinBox>

#include <cmath>
#include <QStyleOptionViewItem>

using namespace mtstyle;

// Paints an item-view selection or hover highlight as an inset rounded pill:
// Highlight while the window is active, muted grey when inactive, faint tone
// on hover. Returns false for unselected idle items so views keep painting
// their own backgrounds.
bool MTNightshiftStyle::paintItemPill(const QStyleOption *option, QPainter *painter) const
{
    const auto *item = qstyleoption_cast<const QStyleOptionViewItem *>(option);
    if (!item || !painter) {
        return false;
    }
    const bool selected = option->state.testFlag(QStyle::State_Selected);
    // A disabled row keeps the base style's treatment: our hover pill would
    // claim an interaction the widget rejects. A disabled selection still takes
    // the muted tone from stateFill(), which reads the Disabled group.
    const bool hovered = option->state.testFlag(QStyle::State_MouseOver)
        && option->state.testFlag(QStyle::State_Enabled);
    if (!selected && !hovered) {
        return false;
    }
    const QColor fill = selectionFill(item);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(Qt::NoPen);
    painter->setBrush(fill);
    const QRectF pill = QRectF(option->rect).adjusted(kItemInsetX, kItemInsetY,
                                                      -kItemInsetX, -kItemInsetY);
    painter->drawRoundedRect(pill, qMin(kControlRadius, pill.height() / 2.0),
                             qMin(kControlRadius, pill.height() / 2.0));
    painter->restore();
    return true;
}

// Selection fill for an item row. A selected odd row takes the scheme's
// Selection.BackgroundAlternate where the scheme defines one (all five do; the
// step is darker on Nightshift, Dayshift and Nord Day, lighter on Nord Night and
// One Dark Pro); every other state is stateFill(), so hover stays faint, an
// inactive window's selection stays grey and a disabled row stays muted.
QColor MTNightshiftStyle::selectionFill(const QStyleOptionViewItem *item) const
{
    if (item->state.testFlag(QStyle::State_Selected) && usesAccentFill(item)
        && (item->features & QStyleOptionViewItem::Alternate)) {
        const QColor alternate = schemeAlternateSelection();
        if (alternate.isValid()) {
            return alternate;
        }
    }
    return stateFill(item);
}

// Resolves the alternate selection tone for the scheme in use. The probe names the
// file; a live session reads the scheme name from kdeglobals and finds the file on
// the standard colour-scheme paths, with KDE's legacy ~/.colors as the last resort.
QColor MTNightshiftStyle::schemeAlternateSelection() const
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QString path = m_colorSchemeFile;
    if (path.isEmpty()) {
        // KConfig cascades kdeglobals: the user's copy carries the expanded colour
        // groups and a hash, while the active scheme name sits in the kdedefaults
        // layer plasma-apply-lookandfeel writes to. That layer is read explicitly
        // after the search path rather than relied on through XDG_CONFIG_DIRS, which
        // only a Plasma-launched process has (systemd user units and SSH-launched
        // apps do not) — without this tier they fell back to the plain highlight.
        QStringList candidates;
        const QStringList configDirs = QStandardPaths::standardLocations(QStandardPaths::GenericConfigLocation);
        for (const QString &dir : configDirs) {
            candidates << dir + QStringLiteral("/kdeglobals");
        }
        candidates << QStandardPaths::locateAll(QStandardPaths::GenericConfigLocation, QStringLiteral("kdedefaults/kdeglobals"));
        const QString name = firstSchemeName(candidates);
        if (name.isEmpty()) {
            return QColor();
        }
        const QStringList found = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation,
                                                              QStringLiteral("color-schemes/") + name + QStringLiteral(".colors"));
        path = found.isEmpty() ? QDir::home().filePath(QStringLiteral(".colors/") + name + QStringLiteral(".colors"))
                               : found.first();
    }
    if (path != m_alternateSchemeName || now - m_alternateResolvedAt > 2000) {
        m_alternateSchemeName = path;
        m_alternateSelection = schemeColor(path, QStringLiteral("Colors:Selection"), QStringLiteral("BackgroundAlternate"));
        m_alternateResolvedAt = now;
    }
    return m_alternateSelection;
}

// Paints the item-view keyboard-focus indicator as a pill ring that follows the
// selection pill's geometry; suppressed while the item is selected, which
// already announces it. Returns true so Breeze's squarish outline never draws.
bool MTNightshiftStyle::paintFocusPill(const QStyleOption *option, QPainter *painter,
                                       const QWidget *widget) const
{
    const auto *focus = qstyleoption_cast<const QStyleOptionFocusRect *>(option);
    if (!focus || !painter) {
        return false;
    }
    // The pill follows an item's selection geometry. Every other focused widget
    // (a check box label, a push button) keeps its own focus indication, or the
    // ring would wrap text in a rounded capsule that matches nothing.
    const bool itemView = qobject_cast<const QAbstractItemView *>(widget)
        || (widget && qobject_cast<const QAbstractItemView *>(widget->parentWidget()));
    if (!itemView) {
        return false;
    }
    if (option->state.testFlag(QStyle::State_Selected)) {
        return true;
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    const QColor accent = quietAccent(option->palette.color(QPalette::Active, QPalette::Highlight),
                                      option->palette.color(QPalette::Window));
    painter->setPen(QPen(accent, kOutlineWidth));
    painter->setBrush(Qt::NoBrush);
    const QRectF ring = QRectF(option->rect).adjusted(kItemInsetX, kItemInsetY,
                                                      -kItemInsetX, -kItemInsetY);
    painter->drawRoundedRect(ring, qMin(kControlRadius, ring.height() / 2.0),
                             qMin(kControlRadius, ring.height() / 2.0));
    painter->restore();
    return true;
}

// Paints CE_ItemViewItem content on top of our selection pill: strips the
// selected/hovered band from Breeze's rendering so only its icon and text
// remain, with the text recoloured for contrast on the accent fill.
void MTNightshiftStyle::paintItemViewContent(const QStyleOptionViewItem *option, QPainter *painter,
                                             const QWidget *widget) const
{
    QStyleOptionViewItem stripped(*option);
    stripped.state &= ~(QStyle::State_Selected | QStyle::State_MouseOver | QStyle::State_HasFocus);
    // The pill owns the row while it is selected or hovered. Left in place, the
    // Alternate feature makes the base style repaint its AlternateBase band over
    // the pill — which is how a selected alternate row lost its selection entirely.
    if (option->state.testFlag(QStyle::State_Selected) || option->state.testFlag(QStyle::State_MouseOver)) {
        stripped.features &= ~QStyleOptionViewItem::Alternate;
    }
    if (option->state.testFlag(QStyle::State_Selected)) {
        const auto group = colorGroup(option);
        const QColor onPill = option->palette.color(group, QPalette::HighlightedText);
        stripped.palette.setColor(QPalette::Active, QPalette::Text, onPill);
        stripped.palette.setColor(QPalette::Inactive, QPalette::Text, onPill);
    }
    baseStyle()->drawControl(QStyle::CE_ItemViewItem, &stripped, painter, widget);
}

// Paints item-view panel frames (boxed lists like Kate's sessions view) as
// dimmed rounded hairlines; Breeze frames them square and switches to a loud
// Highlight outline when focused.
bool MTNightshiftStyle::paintItemViewFrame(const QStyleOption *option, QPainter *painter) const
{
    const auto *frame = qstyleoption_cast<const QStyleOptionFrame *>(option);
    if (!frame || !painter) {
        return false;
    }
    if (frame->frameShape != QFrame::StyledPanel && frame->frameShape != QFrame::Panel) {
        return false;
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    const QColor windowTone = option->palette.color(QPalette::Window);
    const QColor line = blend(windowTone, option->palette.color(QPalette::WindowText), kFrameContrast);
    painter->setPen(QPen(line, kOutlineWidth));
    painter->setBrush(Qt::NoBrush);
    painter->drawRoundedRect(hairlineRect(painter, option->rect), kTipRadius, kTipRadius);
    painter->restore();
    return true;
}
