/*
 * © Mayanktaker Computers & Web Development | https://mayanktaker.com
 * SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development <https://mayanktaker.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 *
 * Original work: no upstream Breeze source is copied. Everything not redrawn
 * here is delegated to the installed Breeze style.
 */
#pragma once

#include <QProxyStyle>

class QPainter;
class QStyleOption;
class QStyleOptionComboBox;
class QStyleOptionComplex;
class QStyleOptionMenuItem;
class QStyleOptionProgressBar;
class QStyleOptionViewItem;
class QStyleOptionSlider;
class QStyleOptionSpinBox;
class QStyleHintReturn;

// Sculpted Qt Widgets style layered over Breeze; only rounded control surfaces are redrawn.
class MTNightshiftStyle : public QProxyStyle
{
    Q_OBJECT

    // Opts the proxy into KDE's custom-element protocol so widgets like
    // KCapacityBar ask this style for their element ids (Breeze answers through
    // the delegation) instead of falling back to generic Qt primitives.
    Q_CLASSINFO("X-KDE-CustomElements", "true")

public:
    // Uses the installed Breeze style as the base, falling back to the native style.
    MTNightshiftStyle();

    // Input device that last moved focus: focus rings appear for keyboard focus
    // only, so a mouse click does not leave a ring behind.
    enum class FocusSource { Keyboard, Mouse };
    // True when the option is focused and the focus came from the keyboard.
    bool keyboardFocus(const QStyleOption *option) const;
    // Sets the device the next paint reads; the probe sets the property this backs.
    Q_PROPERTY(int focusSource READ focusSource WRITE setFocusSource)
    int focusSource() const;
    Q_INVOKABLE void setFocusSource(int source);

    // KDE colour scheme whose Selection.BackgroundAlternate paints odd selected
    // rows: the probe sets it per scheme, a live session resolves the active one
    // from kdeglobals. QPalette carries no such role, which is why the plugin
    // reads the file instead of the palette.
    Q_PROPERTY(QString colorSchemeFile READ colorSchemeFile WRITE setColorSchemeFile)
    QString colorSchemeFile() const;
    Q_INVOKABLE void setColorSchemeFile(const QString &path);

    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget = nullptr) const override;

    // Draws rounded push buttons, delegating labels, icons and focus handling.
    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                     const QWidget *widget = nullptr) const override;
    // Draws rounded combo boxes and spin boxes, owning the whole field family.
    void drawComplexControl(ComplexControl control, const QStyleOptionComplex *option,
                            QPainter *painter, const QWidget *widget = nullptr) const override;

    // Narrows scroll bars, and removes the one owned by Dolphin's Places sidebar.
    int pixelMetric(PixelMetric metric, const QStyleOption *option = nullptr,
                    const QWidget *widget = nullptr) const override;

    // Reserves the label inset the rounded push button draws around its content.
    QSize sizeFromContents(ContentsType type, const QStyleOption *option, const QSize &size,
                           const QWidget *widget = nullptr) const override;

private:
    // Paints a rounded tab shape; labels stay with Breeze.
    bool paintTabShape(const QStyleOption *option, QPainter *painter) const;
    // Paints a rounded hover/selection pill inside a QMenu item.
    bool paintMenuPill(const QStyleOption *option, QPainter *painter) const;
    // Paints a rounded hover/pressed/checked surface for a tool button.
    bool paintToolButton(const QStyleOption *option, QPainter *painter) const;
    // Paints a menu separator as an inset hairline; Breeze draws it edge to edge.
    bool paintMenuSeparator(const QStyleOptionMenuItem *item, QPainter *painter) const;
    // Paints a QMenu surface with the 15px control radius.
    bool paintMenuPanel(const QStyleOption *option, QPainter *painter) const;
    // Suppresses Breeze's square menu frame; the panel already carries the edge.
    bool paintMenuFrame(const QStyleOption *option, QPainter *painter) const;
    // Paints a rounded push button; returns false when Breeze should handle it.
    bool paintPushButton(const QStyleOption *option, QPainter *painter, const QWidget *widget) const;
    // Paints a borderless rounded text field; returns false when Breeze should handle it.
    bool paintLineEdit(const QStyleOption *option, QPainter *painter, const QWidget *widget) const;
    // Paints a KIO URL path bar as a borderless rounded field; false for anything else.
    bool paintUrlNavigatorField(const QStyleOption *option, QPainter *painter,
                                const QWidget *widget) const;
    // Paints a borderless rounded combo box in both states; false when options are missing.
    bool paintComboBox(const QStyleOptionComboBox *option, QPainter *painter,
                       const QWidget *widget) const;
    // Paints a borderless rounded spin box and its arrows; false when options are missing.
    bool paintSpinBox(const QStyleOptionSpinBox *option, QPainter *painter,
                      const QWidget *widget) const;
    // Paints a determinate progress meter as a rounded pill; false for busy or vertical bars.
    bool paintProgressBar(const QStyleOptionProgressBar *option, QPainter *painter,
                          const QWidget *widget) const;
    // Paints item-view selection and hover as inset rounded pills; true when the
    // primitive must not fall through to Breeze's square highlight.
    bool paintItemPill(const QStyleOption *option, QPainter *painter) const;
    // Paints CE_ItemViewItem content over our pill with the band stripped from
    // Breeze's rendering; keeps icon and readable text.
    void paintItemViewContent(const QStyleOptionViewItem *option, QPainter *painter,
                              const QWidget *widget) const;
    // Paints item-view panel frames as dimmed rounded hairlines; true when the
    // primitive must not fall through to Breeze's square frame.
    bool paintItemViewFrame(const QStyleOption *option, QPainter *painter) const;
    // Paints the item-view keyboard-focus indicator as a pill ring following the
    // selection pill's geometry; true when the primitive must be suppressed
    // (Breeze's squarish outline) or the selection already marks the item.
    bool paintFocusPill(const QStyleOption *option, QPainter *painter,
                        const QWidget *widget) const;
    // Selection fill for an item row: the scheme's alternate tone on a selected
    // odd row when the scheme defines one, stateFill() everywhere else so hover,
    // inactive and disabled selections keep their own tones.
    QColor selectionFill(const QStyleOptionViewItem *item) const;
    // Resolves Selection.BackgroundAlternate for the scheme in use; invalid when
    // the scheme defines none. Cached per scheme and refreshed every two seconds,
    // so a scheme switch in a running application is picked up without a file
    // read per paint.
    QColor schemeAlternateSelection() const;
    // Explicit scheme path (the probe's); empty means "resolve from kdeglobals".
    QString m_colorSchemeFile;
    mutable QString m_alternateSchemeName;
    mutable QColor m_alternateSelection;
    mutable qint64 m_alternateResolvedAt = 0;

protected:
    // Tracks the last input device that moved focus, for the whole application.
    bool eventFilter(QObject *watched, QEvent *event) override;
    // Answers KDE's custom-element query for CE_CapacityBar with our own element id.
    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget,
                  QStyleHintReturn *hintReturn) const override;
    // Paints a scroll-bar handle; widens it on hover without moving the gutter.
    bool paintScrollBarHandle(const QStyleOptionSlider *option, QPainter *painter,
                              const QWidget *widget) const;
    // Paints a check box or radio indicator in the Sculpted shape.
    void paintIndicator(const QStyleOption *option, QPainter *painter, bool radio) const;

private:
    // Device that last changed focus; keyboard by default so a fresh window's
    // initial focus still rings.
    FocusSource m_focusSource = FocusSource::Keyboard;
};
