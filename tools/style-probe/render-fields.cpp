/*
 * © Mayanktaker Computers & Web Development | https://mayanktaker.com
 * SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development <https://mayanktaker.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 *
 * Offscreen style probe: renders one widget of every field-like control under a
 * chosen QStyle with the MT Nightshift palette and saves a PNG, so corner
 * radius and frame ownership can be verified without a live session.
 *
 * Usage: render-fields <StyleKey> <outdir> [scheme.colors] [plugin.so]
 */
#include <QApplication>
#include <QAbstractSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QIcon>
#include <QImage>
#include <QPainter>
#include <QPainterPath>

#include "status-card-widget.h"
#include <QLineEdit>
#include <QMenu>
#include <QTabBar>
#include <QStatusBar>
#include <QListView>
#include <QStandardItemModel>
#include <QTreeView>
#include <QStringListModel>
#include <QPalette>
#include <QPixmap>
#include <QPluginLoader>
#include <QProxyStyle>
#include <QKeyEvent>
#include <QMetaObject>
#include <QMouseEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QString>
#include <QStringList>
#include <QStyleFactory>
#include <QStyleOptionButton>
#include <QStylePlugin>
#include <cstdio>

namespace
{
// Reads every "Group/Role=value" pair of a KDE .colors file. QSettings cannot
// be used here: its INI parser stops at the "[Colors:Header][Inactive]"
// subgroup header, which silently drops every group stored after it.
QHash<QString, QString> readScheme(const QString &path)
{
    QHash<QString, QString> entries;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return entries;
    }
    QString group;
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.startsWith(u'[')) {
            group = line.mid(1, line.lastIndexOf(u']') - 1);
        } else if (!group.isEmpty() && line.contains(u'=')) {
            const int equals = line.indexOf(u'=');
            entries.insert(QStringLiteral("%1/%2").arg(group, line.left(equals)),
                           line.mid(equals + 1));
        }
    }
    return entries;
}

// Reads one KDE colour role ("BackgroundNormal") from one scheme group.
QColor schemeColor(const QHash<QString, QString> &scheme, const QString &group, const QString &role)
{
    const QStringList parts = scheme.value(QStringLiteral("%1/%2").arg(group, role)).split(u',');
    return parts.size() == 3 ? QColor(parts.at(0).toInt(), parts.at(1).toInt(), parts.at(2).toInt())
                             : QColor();
}

// Builds a QPalette from a KDE .colors file; missing roles keep Qt's defaults.
QPalette loadPalette(const QString &path)
{
    QPalette palette;
    const QHash<QString, QString> scheme = readScheme(path);
    const auto assign = [&scheme, &palette](const QString &group, QPalette::ColorRole background,
                                            QPalette::ColorRole foreground) {
        const QColor bg = schemeColor(scheme, group, QStringLiteral("BackgroundNormal"));
        const QColor fg = schemeColor(scheme, group, QStringLiteral("ForegroundNormal"));
        if (bg.isValid()) {
            palette.setColor(background, bg);
        }
        if (fg.isValid()) {
            palette.setColor(foreground, fg);
        }
    };
    assign(QStringLiteral("Colors:Window"), QPalette::Window, QPalette::WindowText);
    assign(QStringLiteral("Colors:Button"), QPalette::Button, QPalette::ButtonText);
    assign(QStringLiteral("Colors:View"), QPalette::Base, QPalette::Text);
    palette.setColor(QPalette::AlternateBase,
                     schemeColor(scheme, QStringLiteral("Colors:View"), QStringLiteral("BackgroundAlternate")));
    assign(QStringLiteral("Colors:Selection"), QPalette::Highlight, QPalette::HighlightedText);
    assign(QStringLiteral("Colors:Tooltip"), QPalette::ToolTipBase, QPalette::ToolTipText);
    palette.setColor(QPalette::Link,
                     schemeColor(scheme, QStringLiteral("Colors:View"), QStringLiteral("ForegroundLink")));
    // KDE derives its disabled tones from the scheme's colour effects; an
    // approximation keeps muted glyphs distinct, as the real session shows them.
    const auto assignDisabled = [&scheme, &palette](QPalette::ColorRole role, const QString &group) {
        const QColor fg = schemeColor(scheme, group, QStringLiteral("ForegroundNormal"));
        const QColor bg = schemeColor(scheme, group, QStringLiteral("BackgroundNormal"));
        if (!fg.isValid() || !bg.isValid()) {
            return;
        }
        const QColor muted(fg.red() + qRound((bg.red() - fg.red()) * 0.55),
                           fg.green() + qRound((bg.green() - fg.green()) * 0.55),
                           fg.blue() + qRound((bg.blue() - fg.blue()) * 0.55));
        palette.setBrush(QPalette::Disabled, role, muted);
    };
    assignDisabled(QPalette::WindowText, QStringLiteral("Colors:Window"));
    assignDisabled(QPalette::ButtonText, QStringLiteral("Colors:Button"));
    assignDisabled(QPalette::Text, QStringLiteral("Colors:View"));
    return palette;
}
} // namespace

// Renders one widget into <outdir>/<name>.png on a transparent background,
// forcing a minimum width so single-line content never scrolls inside the grab.
// grab() itself is avoided: it renders the widget as a window root and fills the
// whole rect with the background role first, which would square off any rounded
// corners the style paints.
static void grab(QWidget &widget, const QString &name, const QString &outdir)
{
    const QSize hint = widget.sizeHint();
    widget.resize(QSize(qMax(hint.width(), 260), hint.height() ? hint.height() : 32));
    QImage image(widget.size(), QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    widget.render(&painter, QPoint(0, 0), QRegion(), QWidget::DrawChildren);
    painter.end();
    image.save(QStringLiteral("%1/%2.png").arg(outdir, name));
    // Report the background attributes a live session would also see.
    std::fprintf(stderr, "%s: autofill=%d styledBg=%d focused=%d Base=%s size=%dx%d\n", qPrintable(name),
                 int(widget.autoFillBackground()), int(widget.testAttribute(Qt::WA_StyledBackground)),
                 int(widget.hasFocus()), qPrintable(widget.palette().color(QPalette::Base).name()),
                 image.width(), image.height());
    std::fflush(stderr);
}

// Saves one transparent canvas rendered by a caller-supplied style call; focus
// states that offscreen widgets cannot reach through real events are forced by
// the caller through the style option state.
template<typename Render>
static void saveRendered(const QSize &size, const QString &name, const QString &outdir,
                         const QString &label, Render render)
{
    QImage canvas(size, QImage::Format_ARGB32);
    canvas.fill(Qt::transparent);
    QPainter painter(&canvas);
    render(&painter);
    painter.end();
    canvas.save(QStringLiteral("%1/%2.png").arg(outdir, name));
    std::fprintf(stderr, "%s: forced-state render saved\n", qPrintable(label));
    std::fflush(stderr);
}

// Sets the device the style will attribute the next forced focus ring to. The
// style's event filter cannot see events on this probe's standalone widgets, so
// the probe drives the documented `focusSource` property through the meta-object
// (which also records the write) instead of posting an event.
static void setFocusSource(QStyle *style, int source)
{
    style->metaObject()->invokeMethod(style, "setFocusSource", Q_ARG(int, source));
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        qWarning("usage: render-fields <StyleKey> <outdir> [scheme.colors]");
        return 2;
    }
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    const QString styleKey = QString::fromLocal8Bit(argv[1]);
    if (argc > 4) {
        // Load an explicit plugin build so the probe can never silently fall back
        // to the system copy when testing a fresh compile.
        QPluginLoader loader(QString::fromLocal8Bit(argv[4]));
        if (!loader.load()) {
            std::fprintf(stderr, "plugin load failed: %s\n", qPrintable(loader.errorString()));
            return 1;
        }
        auto *plugin = qobject_cast<QStylePlugin *>(loader.instance());
        if (!plugin) {
            std::fprintf(stderr, "not a QStylePlugin\n");
            return 1;
        }
        QStyle *style = plugin->create(styleKey);
        if (!style) {
            std::fprintf(stderr, "plugin does not provide %s\n", qPrintable(styleKey));
            return 1;
        }
        app.setStyle(style);
    } else if (!QStyleFactory::keys().contains(styleKey, Qt::CaseInsensitive)) {
        qWarning("style %s not found; keys: %s", qPrintable(styleKey), qPrintable(QStyleFactory::keys().join(u", ")));
        return 1;
    } else {
        app.setStyle(QStyleFactory::create(styleKey));
    }
    if (argc > 3) {
        const QPalette loaded = loadPalette(QString::fromLocal8Bit(argv[3]));
        app.setPalette(loaded);
        // Selection.BackgroundAlternate is a KDE scheme token QPalette does not carry;
        // hand the style the scheme the way a live session's kdeglobals would.
        app.style()->setProperty("colorSchemeFile", QString::fromLocal8Bit(argv[3]));
        std::fprintf(stderr, "palette Window=%s Base=%s Button=%s\n",
                     qPrintable(loaded.color(QPalette::Window).name()),
                     qPrintable(loaded.color(QPalette::Base).name()),
                     qPrintable(loaded.color(QPalette::Button).name()));
    }
    const QString outdir = QString::fromLocal8Bit(argv[2]);
    QDir().mkpath(outdir);

    // Standalone framed line edit: the plain input-field case.
    QLineEdit framed;
    framed.setText(QStringLiteral("framed line edit"));
    grab(framed, QStringLiteral("framed-lineedit"), outdir);

    // Forced-focus line edit: the panel gains the accent ring, and the frame
    // primitive must draw nothing on top of it.
    saveRendered(framed.size(), QStringLiteral("framed-lineedit-focused"), outdir,
                 QStringLiteral("framed-lineedit-focused"), [&](QPainter *p) {
        QStyleOptionFrame option;
        option.initFrom(&framed);
        option.rect = framed.rect();
        option.state |= QStyle::State_Enabled | QStyle::State_HasFocus | QStyle::State_Active;
        app.style()->drawPrimitive(QStyle::PE_PanelLineEdit, &option, p, &framed);
    });
    saveRendered(framed.size(), QStringLiteral("framed-lineedit-hover"), outdir,
                 QStringLiteral("framed-lineedit-hover"), [&](QPainter *p) {
        QStyleOptionFrame option;
        option.initFrom(&framed);
        option.rect = framed.rect();
        option.state |= QStyle::State_Enabled | QStyle::State_MouseOver | QStyle::State_Active;
        app.style()->drawPrimitive(QStyle::PE_PanelLineEdit, &option, p, &framed);
    });
    saveRendered(framed.size(), QStringLiteral("framed-lineedit-framecheck"), outdir,
                 QStringLiteral("framed-lineedit-framecheck"), [&](QPainter *p) {
        QStyleOptionFrame option;
        option.initFrom(&framed);
        option.rect = framed.rect();
        option.state |= QStyle::State_Enabled | QStyle::State_HasFocus | QStyle::State_Active;
        app.style()->drawPrimitive(QStyle::PE_FrameLineEdit, &option, p, &framed);
    });

    // Frameless line edit: what a plain frameless edit must keep from Breeze.
    QLineEdit frameless;
    frameless.setText(QStringLiteral("frameless line edit"));
    frameless.setFrame(false);
    grab(frameless, QStringLiteral("frameless-lineedit"), outdir);

    // Editable combo: the file dialog location bar is one of these.
    QComboBox editable;
    editable.setEditable(true);
    editable.addItems({QStringLiteral("/editable/combo/path")});
    editable.setCurrentText(QStringLiteral("/editable/combo/path"));
    grab(editable, QStringLiteral("editable-combo"), outdir);
    saveRendered(editable.size(), QStringLiteral("editable-combo-focused"), outdir,
                 QStringLiteral("editable-combo-focused"), [&](QPainter *p) {
        QStyleOptionComboBox option;
        option.initFrom(&editable);
        option.rect = editable.rect();
        option.editable = true;
        option.subControls = QStyle::SC_All;
        option.state |= QStyle::State_Enabled | QStyle::State_HasFocus | QStyle::State_Active;
        app.style()->drawComplexControl(QStyle::CC_ComboBox, &option, p, &editable);
    });

    // Non-editable combo: the file-type selector.
    QComboBox selector;
    selector.addItems({QStringLiteral("Folder")});
    grab(selector, QStringLiteral("selector-combo"), outdir);
    saveRendered(selector.size(), QStringLiteral("selector-combo-focused"), outdir,
                 QStringLiteral("selector-combo-focused"), [&](QPainter *p) {
        QStyleOptionComboBox option;
        option.initFrom(&selector);
        option.rect = selector.rect();
        option.subControls = QStyle::SC_All;
        option.state |= QStyle::State_Enabled | QStyle::State_HasFocus | QStyle::State_Active;
        app.style()->drawComplexControl(QStyle::CC_ComboBox, &option, p, &selector);
    });
    saveRendered(selector.size(), QStringLiteral("selector-combo-hover"), outdir,
                 QStringLiteral("selector-combo-hover"), [&](QPainter *p) {
        QStyleOptionComboBox option;
        option.initFrom(&selector);
        option.rect = selector.rect();
        option.subControls = QStyle::SC_All;
        option.state |= QStyle::State_Enabled | QStyle::State_MouseOver | QStyle::State_Active;
        app.style()->drawComplexControl(QStyle::CC_ComboBox, &option, p, &selector);
    });

    // Spin box: another field container in the same family.
    QSpinBox spinner;
    spinner.setValue(42);
    grab(spinner, QStringLiteral("spinbox"), outdir);
    saveRendered(spinner.size(), QStringLiteral("spinbox-focused"), outdir,
                 QStringLiteral("spinbox-focused"), [&](QPainter *p) {
        QStyleOptionSpinBox option;
        option.initFrom(&spinner);
        option.rect = spinner.rect();
        option.frame = true;
        option.subControls = QStyle::SC_All;
        option.state |= QStyle::State_Enabled | QStyle::State_HasFocus | QStyle::State_Active;
        app.style()->drawComplexControl(QStyle::CC_SpinBox, &option, p, &spinner);
    });
    // Focus follows intent: the same focused field clicked with the mouse draws
    // no ring, because a ring there tells a mouse user nothing they did not do.
    // Flipped with a mouse press on the probe's own widget, the same signal a
    // real click sends through the style's application-wide filter.
    setFocusSource(app.style(), 1);
    saveRendered(spinner.size(), QStringLiteral("focus-mouse"), outdir,
                 QStringLiteral("focus-mouse"), [&](QPainter *p) {
        QStyleOptionSpinBox option;
        option.initFrom(&spinner);
        option.rect = spinner.rect();
        option.frame = true;
        option.subControls = QStyle::SC_All;
        option.state |= QStyle::State_Enabled | QStyle::State_HasFocus | QStyle::State_Active;
        app.style()->drawComplexControl(QStyle::CC_SpinBox, &option, p, &spinner);
    });
    setFocusSource(app.style(), 0);
    saveRendered(spinner.size(), QStringLiteral("focus-keyboard"), outdir,
                 QStringLiteral("focus-keyboard"), [&](QPainter *p) {
        QStyleOptionSpinBox option;
        option.initFrom(&spinner);
        option.rect = spinner.rect();
        option.frame = true;
        option.subControls = QStyle::SC_All;
        option.state |= QStyle::State_Enabled | QStyle::State_HasFocus | QStyle::State_Active;
        app.style()->drawComplexControl(QStyle::CC_SpinBox, &option, p, &spinner);
    });
    saveRendered(spinner.size(), QStringLiteral("spinbox-hover"), outdir,
                 QStringLiteral("spinbox-hover"), [&](QPainter *p) {
        QStyleOptionSpinBox option;
        option.initFrom(&spinner);
        option.rect = spinner.rect();
        option.frame = true;
        option.subControls = QStyle::SC_All;
        option.state |= QStyle::State_Enabled | QStyle::State_MouseOver | QStyle::State_Active;
        app.style()->drawComplexControl(QStyle::CC_SpinBox, &option, p, &spinner);
    });

    // Spin button modes and step limits: arrows must honour both.
    QSpinBox capped;
    capped.setRange(0, 99);
    grab(capped, QStringLiteral("spinbox-at-min"), outdir);
    QSpinBox silent;
    silent.setButtonSymbols(QAbstractSpinBox::NoButtons);
    grab(silent, QStringLiteral("spinbox-nobuttons"), outdir);
    QSpinBox plus;
    plus.setButtonSymbols(QAbstractSpinBox::PlusMinus);
    plus.setValue(3);
    grab(plus, QStringLiteral("spinbox-plusminus"), outdir);

    // Step limits under otherwise identical options: a hit limit must dim its
    // own arrow and leave the other one alone.
    const auto spinRender = [&](QAbstractSpinBox::StepEnabled steps, const QString &name) {
        saveRendered(spinner.size(), name, outdir, name, [&](QPainter *p) {
            QStyleOptionSpinBox option;
            option.initFrom(&spinner);
            option.rect = spinner.rect();
            option.subControls = QStyle::SC_SpinBoxUp | QStyle::SC_SpinBoxDown;
            option.buttonSymbols = QAbstractSpinBox::UpDownArrows;
            option.stepEnabled = steps;
            option.state |= QStyle::State_Enabled | QStyle::State_Active;
            app.style()->drawComplexControl(QStyle::CC_SpinBox, &option, p, &spinner);
        });
    };
    spinRender(QAbstractSpinBox::StepUpEnabled | QAbstractSpinBox::StepDownEnabled, QStringLiteral("spinbox-steps-both"));
    spinRender(QAbstractSpinBox::StepUpEnabled, QStringLiteral("spinbox-steps-uponly"));

    // Dolphin's compact status card: rounded fill drawn by Dolphin, then the
    // frame primitive — which our style must answer with a matching hairline.
    DolphinStatusBar statusCard;
    statusCard.resize(120, 28);
    saveRendered(statusCard.size(), QStringLiteral("status-card"), outdir,
                 QStringLiteral("status-card"), [&](QPainter *p) {
        // Reproduce Dolphin's clip: left and bottom border cut off.
        QPainterPath clip;
        clip.addRect(4, 0, 116, 24);
        p->setClipPath(clip);
        QStyleOption option;
        option.initFrom(&statusCard);
        // Dolphin expands the rect left and down only; the right edge stays put,
        // which is where the rounding and its hairline remain visible.
        option.rect = QRect(-4, 0, 124, 32);
        option.state |= QStyle::State_Enabled | QStyle::State_Sunken;
        p->setPen(Qt::NoPen);
        p->setBrush(statusCard.palette().color(QPalette::Window));
        p->drawRoundedRect(option.rect, 5, 5);
        app.style()->drawPrimitive(QStyle::PE_Frame, &option, p, &statusCard);
    });

    // Capacity meters and progress bars take the CE_ProgressBar path (KCapacityBar
    // falls back to it under styles without KDE custom elements): 30% meter with
    // and without inline text.
    const auto meterRender = [&](int progress, bool textVisible, const QString &name) {
        saveRendered(QSize(160, 12), name, outdir, name, [&](QPainter *p) {
            QStyleOptionProgressBar option;
            option.initFrom(&statusCard);
            option.rect = QRect(0, 0, 160, 12);
            option.minimum = 0;
            option.maximum = 100;
            option.progress = progress;
            option.text = textVisible ? QStringLiteral("%1%").arg(progress) : QString();
            option.textVisible = textVisible;
            option.state |= QStyle::State_Enabled | QStyle::State_Horizontal;
            app.style()->drawControl(QStyle::CE_ProgressBar, &option, p, &statusCard);
        });
    };
    meterRender(30, false, QStringLiteral("capacity-meter"));
    meterRender(8, false, QStringLiteral("capacity-meter-small-fill"));
    meterRender(55, true, QStringLiteral("progress-text"));
    meterRender(0, true, QStringLiteral("progress-text-zero"));

    // Right-to-left meter: the fill must grow from the right edge, so a 30% bar
    // shows its accent on the right third and the groove on the left.
    saveRendered(QSize(160, 12), QStringLiteral("capacity-meter-rtl"), outdir,
                 QStringLiteral("capacity-meter-rtl"), [&](QPainter *p) {
        QStyleOptionProgressBar option;
        option.initFrom(&statusCard);
        option.rect = QRect(0, 0, 160, 12);
        option.minimum = 0;
        option.maximum = 100;
        option.progress = 30;
        option.textVisible = false;
        option.direction = Qt::RightToLeft;
        option.state |= QStyle::State_Enabled | QStyle::State_Horizontal;
        app.style()->drawControl(QStyle::CE_ProgressBar, &option, p, &statusCard);
    });

    // Boxed item-view frame (Kate's sessions list): must render as a dimmed
    // rounded hairline, not Breeze's blue square outline.
    QListView framedList;
    framedList.setFrameShape(QFrame::StyledPanel);
    framedList.resize(220, 200);
    framedList.grab().save(QStringLiteral("%1/itemview-frame.png").arg(outdir));
    std::fprintf(stderr, "framedList frameWidth=%d PM_DefaultFrameWidth=%d\n", framedList.frameWidth(),
                 framedList.style()->pixelMetric(QStyle::PM_DefaultFrameWidth, nullptr, &framedList));
    // Forced primitive: isolates our frame painting from viewport stacking.
    saveRendered(framedList.size(), QStringLiteral("frame-primitive"), outdir,
                 QStringLiteral("frame-primitive"), [&](QPainter *p) {
        QStyleOptionFrame option;
        option.initFrom(&framedList);
        option.rect = framedList.rect();
        option.frameShape = QFrame::StyledPanel;
        option.lineWidth = 1;
        option.state |= QStyle::State_Enabled;
        app.style()->drawControl(QStyle::CE_ShapedFrame, &option, p, &framedList);
    });

    // Device-pixel-ratio probe: the same frame hairline on a 2x canvas. A
    // crisp stroke covers exactly one device pixel per side; an unsnapped
    // half-logical offset would spread it over two and read as 0.5 alpha.
    {
        QImage canvas(QSize(220, 200) * 2, QImage::Format_ARGB32);
        canvas.setDevicePixelRatio(2.0);
        canvas.fill(Qt::transparent);
        QPainter painter(&canvas);
        QStyleOptionFrame option;
        option.initFrom(&framedList);
        option.rect = framedList.rect();
        option.frameShape = QFrame::StyledPanel;
        option.lineWidth = 1;
        option.state |= QStyle::State_Enabled;
        app.style()->drawControl(QStyle::CE_ShapedFrame, &option, &painter, &framedList);
        painter.end();
        canvas.save(QStringLiteral("%1/frame-dpr2.png").arg(outdir));
    }

    // Item-view pills: a real list with a selection, plus the primitive with
    // forced hover and inactive-selection states.
    QListView listView;
    QStringListModel listModel(QStringList() << QStringLiteral("Mouse & Touchpad")
                                             << QStringLiteral("Accessibility")
                                             << QStringLiteral("Sound")
                                             << QStringLiteral("Display & Monitor"));
    listView.setModel(&listModel);
    listView.setCurrentIndex(listModel.index(1, 0));
    listView.resize(220, 130);
    grab(listView, QStringLiteral("itemview-selected"), outdir);

    const auto pillRender = [&](QStyle::State state, const QString &name,
                                QPalette::ColorGroup group = QPalette::Active) {
        saveRendered(QSize(220, 30), name, outdir, name, [&](QPainter *p) {
            QStyleOptionViewItem option;
            option.initFrom(&listView);
            option.rect = QRect(0, 0, 220, 30);
            option.state |= QStyle::State_Enabled | state;
            option.palette.setCurrentColorGroup(group);
            app.style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &option, p, &listView);
        });
    };
    pillRender(QStyle::State_MouseOver, QStringLiteral("item-hover"));
    pillRender(QStyle::State_Selected | QStyle::State_Active, QStringLiteral("item-selected"));
    pillRender(QStyle::State_Selected, QStringLiteral("item-selected-palette-active"));
    pillRender(QStyle::State_Selected, QStringLiteral("item-selected-inactive"), QPalette::Inactive);

    // Disabled rows: a disabled hover keeps the base treatment (no pill), and a
    // disabled selection must take the muted fill, never the accent one.
    saveRendered(QSize(220, 30), QStringLiteral("item-disabled-hover"), outdir,
                 QStringLiteral("item-disabled-hover"), [&](QPainter *p) {
        QStyleOptionViewItem option;
        option.initFrom(&listView);
        option.rect = QRect(0, 0, 220, 30);
        option.state = QStyle::State_MouseOver | QStyle::State_Active;
        option.palette.setCurrentColorGroup(QPalette::Disabled);
        app.style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &option, p, &listView);
    });
    saveRendered(QSize(220, 30), QStringLiteral("item-disabled-selected"), outdir,
                 QStringLiteral("item-disabled-selected"), [&](QPainter *p) {
        QStyleOptionViewItem option;
        option.initFrom(&listView);
        option.rect = QRect(0, 0, 220, 30);
        option.state = QStyle::State_Selected | QStyle::State_Active;
        option.palette.setCurrentColorGroup(QPalette::Disabled);
        app.style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &option, p, &listView);
    });

    // QQC2 Desktop Style routes QML rows through PE_PanelItemViewRow.
    const auto rowRender = [&](QStyle::State state, const QString &name) {
        saveRendered(QSize(220, 30), name, outdir, name, [&](QPainter *p) {
            QStyleOptionViewItem option;
            option.initFrom(&listView);
            option.rect = QRect(0, 0, 220, 30);
            option.state |= QStyle::State_Enabled | state;
            option.palette.setCurrentColorGroup(QPalette::Active);
            app.style()->drawPrimitive(QStyle::PE_PanelItemViewRow, &option, p, &listView);
        });
    };
    rowRender(QStyle::State_MouseOver, QStringLiteral("itemrow-hover"));
    rowRender(QStyle::State_None, QStringLiteral("itemrow-idle"));

    // Alternate rows: a selected odd row wears the scheme's Selection.BackgroundAlternate
    // where it defines one. Both routes must paint it: the primitive, and the content
    // route a real view uses, where the base style's AlternateBase band used to cover
    // the pill because the stripped option still carried the Alternate feature.
    const auto alternateRender = [&](bool content, const QString &name) {
        saveRendered(QSize(220, 30), name, outdir, name, [&](QPainter *p) {
            QStyleOptionViewItem option;
            option.initFrom(&listView);
            option.rect = QRect(0, 0, 220, 30);
            option.state |= QStyle::State_Enabled | QStyle::State_Active | QStyle::State_Selected;
            option.features |= QStyleOptionViewItem::Alternate;
            option.palette.setCurrentColorGroup(QPalette::Active);
            if (content) {
                app.style()->drawControl(QStyle::CE_ItemViewItem, &option, p, &listView);
            } else {
                app.style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &option, p, &listView);
            }
        });
    };
    alternateRender(false, QStringLiteral("item-selected-alternate"));
    alternateRender(true, QStringLiteral("item-ce-selected-alternate"));

    // A real tree with alternating rows: the view itself decides which options carry
    // the Alternate feature, so these grabs are the path users actually see.
    QTreeView tree;
    QStandardItemModel treeModel(4, 2);
    for (int r = 0; r < 4; ++r) {
        treeModel.setData(treeModel.index(r, 0), QStringLiteral("row %1").arg(r));
        treeModel.setData(treeModel.index(r, 1), QStringLiteral("value %1").arg(r));
    }
    tree.setModel(&treeModel);
    tree.setAlternatingRowColors(true);
    tree.setRootIsDecorated(false);
    tree.setSelectionBehavior(QAbstractItemView::SelectRows);
    tree.resize(260, 130);
    // An inactive window paints its selection in the muted tone; the alternate
    // step only exists on an active selection, so the tree must be the active window.
    tree.show();
    QApplication::setActiveWindow(&tree);
    tree.setFocus();
    tree.setCurrentIndex(treeModel.index(1, 0));
    grab(tree, QStringLiteral("itemview-alternate-selected"), outdir);
    tree.setCurrentIndex(treeModel.index(0, 0));
    grab(tree, QStringLiteral("itemview-even-selected"), outdir);

    // QQC2 Desktop Style routes QML item content through CE_ItemViewItem.
    saveRendered(QSize(220, 30), QStringLiteral("item-ce-hover"), outdir,
                 QStringLiteral("item-ce-hover"), [&](QPainter *p) {
        QStyleOptionViewItem option;
        option.initFrom(&listView);
        option.rect = QRect(0, 0, 220, 30);
        option.state |= QStyle::State_Enabled | QStyle::State_MouseOver;
        option.palette.setCurrentColorGroup(QPalette::Active);
        app.style()->drawControl(QStyle::CE_ItemViewItem, &option, p, &listView);
    });

    // Disabled item content: a disabled selection must draw its ink on the
    // muted fill, not the accent pill's on-pill colour.
    saveRendered(QSize(220, 30), QStringLiteral("item-ce-disabled-selected"), outdir,
                 QStringLiteral("item-ce-disabled-selected"), [&](QPainter *p) {
        QStyleOptionViewItem option;
        option.initFrom(&listView);
        option.rect = QRect(0, 0, 220, 30);
        option.state |= QStyle::State_Enabled | QStyle::State_Selected;
        option.state &= ~QStyle::State_Enabled;
        option.palette.setCurrentColorGroup(QPalette::Disabled);
        app.style()->drawControl(QStyle::CE_ItemViewItem, &option, p, &listView);
    });

    // Keyboard-focus pill: replaces the squarish focus outline; suppressed
    // while the item is selected.
    const auto focusRender = [&](bool selected, const QString &name) {
        saveRendered(QSize(220, 30), name, outdir, name, [&](QPainter *p) {
            QStyleOptionFocusRect option;
            option.initFrom(&listView);
            option.rect = QRect(0, 0, 220, 30);
            option.state |= QStyle::State_Enabled | QStyle::State_Active | QStyle::State_HasFocus;
            if (selected) {
                option.state |= QStyle::State_Selected;
            }
            app.style()->drawPrimitive(QStyle::PE_FrameFocusRect, &option, p, &listView);
        });
    };
    focusRender(false, QStringLiteral("focus-pill"));
    focusRender(true, QStringLiteral("focus-pill-selected"));

    // Non-item-view focus: a check box label keeps the base style's own cue
    // instead of the item pill, which would wrap the text in a capsule.
    QCheckBox focusHost(QStringLiteral("Automatically log in:"));
    saveRendered(QSize(200, 24), QStringLiteral("focus-widget"), outdir,
                 QStringLiteral("focus-widget"), [&](QPainter *p) {
        QStyleOptionFocusRect option;
        option.initFrom(&focusHost);
        option.rect = QRect(0, 0, 200, 24);
        option.state |= QStyle::State_Enabled | QStyle::State_Active | QStyle::State_HasFocus;
        app.style()->drawPrimitive(QStyle::PE_FrameFocusRect, &option, p, &focusHost);
    });

    // App tooltip: painted by PE_PanelTipLabel, previously square-cornered with
    // no probe coverage at all.
    QWidget tipHost;
    saveRendered(QSize(180, 40), QStringLiteral("tooltip"), outdir,
                 QStringLiteral("tooltip"), [&](QPainter *p) {
        QStyleOption option;
        option.initFrom(&tipHost);
        option.rect = QRect(0, 0, 180, 40);
        option.state |= QStyle::State_Enabled | QStyle::State_Active;
        app.style()->drawPrimitive(QStyle::PE_PanelTipLabel, &option, p, &tipHost);
    });

    // Context menu: does the frame language reach QMenu corners?
    QMenu menu;
    menu.addAction(QStringLiteral("Open"));
    menu.addAction(QStringLiteral("Save"));
    menu.addSeparator();
    menu.addAction(QStringLiteral("Quit"));
    menu.resize(menu.sizeHint());
    menu.grab().save(QStringLiteral("%1/menu.png").arg(outdir));

    // Forced hover state: draw one menu item with MouseOver on a transparent surface.
    QPixmap hover(240, 40);
    hover.fill(Qt::transparent);
    {
        QPainter p(&hover);
        QStyleOptionMenuItem item;
        item.initFrom(&menu);
        item.rect = hover.rect();
        item.text = QStringLiteral("Hover me");
        item.menuItemType = QStyleOptionMenuItem::Normal;
        item.checkType = QStyleOptionMenuItem::NotCheckable;
        item.state |= QStyle::State_Enabled | QStyle::State_Active | QStyle::State_Selected;
        QApplication::style()->drawControl(QStyle::CE_MenuItem, &item, &p, &menu);
    }
    hover.save(QStringLiteral("%1/menu-hover.png").arg(outdir));

    // Separator: forced onto a known canvas so the inset can be measured exactly
    // (the real QMenu render is only used for the outer corner language).
    saveRendered(QSize(120, 14), QStringLiteral("menu-separator"), outdir,
                 QStringLiteral("menu-separator"), [&](QPainter *p) {
        QStyleOptionMenuItem sep;
        sep.initFrom(&menu);
        sep.rect = QRect(0, 0, 120, 14);
        sep.menuItemType = QStyleOptionMenuItem::Separator;
        sep.state |= QStyle::State_Enabled | QStyle::State_Active;
        app.style()->drawControl(QStyle::CE_MenuItem, &sep, p, &menu);
    });

    // Tab bar shapes: active and inactive tabs drawn by the style.
    QTabBar tabBar;
    tabBar.addTab(QStringLiteral("Welcome"));
    tabBar.addTab(QStringLiteral("Sessions"));
    tabBar.resize(220, 30);
    auto tabRender = [&](QStyle::State state, const char *name,
                         QPalette::ColorGroup paletteGroup = QPalette::Active) {
        for (int withLabel = 0; withLabel < 2; ++withLabel) {
            QPixmap pm(120, 30);
            pm.fill(Qt::transparent);
            QPainter p(&pm);
            QStyleOptionTab tab;
            tab.initFrom(&tabBar);
            // An inactive window reports Inactive through the palette, not only
            // through State_Active, which is what the muted fill keys off.
            tab.palette.setCurrentColorGroup(paletteGroup);
            tab.rect = pm.rect();
            tab.text = QStringLiteral("Welcome");
            tab.position = QStyleOptionTab::OnlyOneTab;
            tab.state |= QStyle::State_Enabled | state;
            QApplication::style()->drawControl(QStyle::CE_TabBarTabShape, &tab, &p, &tabBar);
            if (withLabel) {
                QApplication::style()->drawControl(QStyle::CE_TabBarTabLabel, &tab, &p, &tabBar);
            }
            const QString suffix = withLabel ? QString() : QStringLiteral("-shape");
            pm.save(QStringLiteral("%1/%2%3.png").arg(outdir, QString::fromLatin1(name), suffix));
        }
    };
    tabRender(QStyle::State_Selected | QStyle::State_Active, "tab-active");
    tabRender(QStyle::State_None, "tab-idle");
    tabRender(QStyle::State_MouseOver, "tab-hover");
    tabRender(QStyle::State_None, "tab-inactive", QPalette::Inactive);
    // An inactive window's selected tab uses the muted grey fill, so its label
    // must keep the normal ink rather than the on-pill colour.
    tabRender(QStyle::State_Selected, "tab-selected-muted", QPalette::Inactive);

    // Multi-tab seam: three positions as a connected bar of separate shapes.
    QTabBar multiBar;
    multiBar.addTab(QStringLiteral("One"));
    multiBar.addTab(QStringLiteral("Two"));
    multiBar.addTab(QStringLiteral("Three"));
    multiBar.resize(360, 30);
    QPixmap multiPm(360, 30);
    multiPm.fill(Qt::transparent);
    {
        QPainter p(&multiPm);
        const QStyleOptionTab::TabPosition positions[] = {
            QStyleOptionTab::Beginning, QStyleOptionTab::Middle, QStyleOptionTab::End
        };
        for (int i = 0; i < 3; ++i) {
            QStyleOptionTab tab;
            tab.initFrom(&multiBar);
            tab.rect = QRect(i * 120, 0, 120, 30);
            tab.text = multiBar.tabText(i);
            tab.position = positions[i];
            tab.state |= QStyle::State_Enabled;
            if (i == 1) {
                tab.state |= QStyle::State_Selected | QStyle::State_Active;
            }
            QApplication::style()->drawControl(QStyle::CE_TabBarTabShape, &tab, &p, &multiBar);
            QApplication::style()->drawControl(QStyle::CE_TabBarTabLabel, &tab, &p, &multiBar);
        }
    }
    multiPm.save(QStringLiteral("%1/tab-multi.png").arg(outdir));

    // Status bar surface: Dolphin's strip asks PE_PanelStatusBar.
    QStatusBar statusBar;
    statusBar.resize(260, 28);
    QPixmap statusPm(260, 28);
    statusPm.fill(Qt::transparent);
    {
        QPainter p(&statusPm);
        QStyleOption statusOption;
        statusOption.initFrom(&statusBar);
        statusOption.rect = statusPm.rect();
        QApplication::style()->drawPrimitive(QStyle::PE_PanelStatusBar, &statusOption, &p, &statusBar);
    }
    statusPm.save(QStringLiteral("%1/statusbar.png").arg(outdir));

    // Tool button states: one transparent render per state, drawn by the style.
    QWidget toolHost;
    auto drawToolState = [&](QStyle::State state, const char *name) {
        QPixmap pm(120, 36);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        QStyleOptionToolButton tb;
        tb.initFrom(&toolHost);
        tb.rect = pm.rect();
        tb.text = QStringLiteral("Tool");
        tb.toolButtonStyle = Qt::ToolButtonTextOnly;
        tb.features = QStyleOptionToolButton::None;
        tb.state |= QStyle::State_Enabled | state;
        QApplication::style()->drawPrimitive(QStyle::PE_PanelButtonTool, &tb, &p, &toolHost);
        pm.save(QStringLiteral("%1/%2.png").arg(outdir, QString::fromLatin1(name)));
    };
    drawToolState(QStyle::State_None, "tool-idle");
    drawToolState(QStyle::State_MouseOver, "tool-hover");
    // Keyboard focus is its own state: a focused tool button used to take the
    // hover branch and lose every focus cue, because Breeze never drew the panel.
    drawToolState(QStyle::State_HasFocus, "tool-focused");
    drawToolState(QStyle::State_HasFocus | QStyle::State_MouseOver, "tool-focused-hover");
    drawToolState(QStyle::State_HasFocus | QStyle::State_On, "tool-checked-focused");
    drawToolState(QStyle::State_Sunken, "tool-pressed");
    drawToolState(QStyle::State_On, "tool-checked");
    saveRendered(QSize(120, 36), QStringLiteral("tool-checked-disabled"), outdir,
                 QStringLiteral("tool-checked-disabled"), [&](QPainter *p) {
        QStyleOptionToolButton tb;
        tb.initFrom(&toolHost);
        tb.rect = QRect(0, 0, 120, 36);
        tb.features = QStyleOptionToolButton::None;
        tb.state = QStyle::State_On | QStyle::State_Active;
        app.style()->drawPrimitive(QStyle::PE_PanelButtonTool, &tb, p, &toolHost);
    });

    // Checked tool button with a label: the ink must move to on-pill, the same
    // rule the selected tab and the menu row follow.
    const auto toolLabel = [&](QStyle::State state, const QString &name) {
        saveRendered(QSize(120, 36), name, outdir, name, [&](QPainter *p) {
            QStyleOptionToolButton tb;
            tb.initFrom(&toolHost);
            tb.rect = QRect(0, 0, 120, 36);
            tb.text = QStringLiteral("Bold");
            tb.toolButtonStyle = Qt::ToolButtonTextOnly;
            tb.features = QStyleOptionToolButton::None;
            tb.state |= QStyle::State_Enabled | QStyle::State_Active | state;
            app.style()->drawPrimitive(QStyle::PE_PanelButtonTool, &tb, p, &toolHost);
            app.style()->drawControl(QStyle::CE_ToolButtonLabel, &tb, p, &toolHost);
        });
    };
    toolLabel(QStyle::State_None, QStringLiteral("tool-label-idle"));
    toolLabel(QStyle::State_On, QStringLiteral("tool-label-checked"));

    // The icon counterpart. A dark icon on the accent fill is the failure mode
    // this render exists to measure; the style cannot recolour a QIcon pixmap.
    QPixmap themeIcon(16, 16);
    themeIcon.fill(app.palette().color(QPalette::WindowText));
    const auto toolIcon = [&](QStyle::State state, const QString &name) {
        saveRendered(QSize(120, 36), name, outdir, name, [&](QPainter *p) {
            QStyleOptionToolButton tb;
            tb.initFrom(&toolHost);
            tb.rect = QRect(0, 0, 120, 36);
            tb.icon = QIcon(themeIcon);
            tb.iconSize = QSize(16, 16);
            tb.toolButtonStyle = Qt::ToolButtonIconOnly;
            tb.features = QStyleOptionToolButton::None;
            tb.state |= QStyle::State_Enabled | QStyle::State_Active | state;
            app.style()->drawPrimitive(QStyle::PE_PanelButtonTool, &tb, p, &toolHost);
            app.style()->drawControl(QStyle::CE_ToolButtonLabel, &tb, p, &toolHost);
        });
    };
    toolIcon(QStyle::State_None, QStringLiteral("tool-icon-idle"));
    toolIcon(QStyle::State_On, QStringLiteral("tool-icon-checked"));

    // Tool button with a popup indicator: CC_ToolButton draws the arrow.
    QPixmap menuArrow(120, 36);
    menuArrow.fill(Qt::transparent);
    {
        QPainter p(&menuArrow);
        QStyleOptionToolButton tb;
        tb.initFrom(&toolHost);
        tb.rect = menuArrow.rect();
        tb.text = QStringLiteral("Tool");
        tb.toolButtonStyle = Qt::ToolButtonTextOnly;
        tb.features = QStyleOptionToolButton::HasMenu;
        tb.state |= QStyle::State_Enabled;
        QApplication::style()->drawComplexControl(QStyle::CC_ToolButton, &tb, &p, &toolHost);
    }
    menuArrow.save(QStringLiteral("%1/tool-menu.png").arg(outdir));

    // Check and radio indicators: 20px control chips as the Login Screen KCM
    // draws them. They must carry the field family's tone and quiet hairline,
    // not the bright Base slab that clashed with the fields beside it.
    const auto drawIndicator = [&](QStyle::State state, bool radio, const char *name) {
        saveRendered(QSize(20, 20), QString::fromLatin1(name), outdir, QString::fromLatin1(name),
                     [&](QPainter *p) {
            QStyleOptionButton option;
            option.initFrom(&toolHost);
            option.rect = QRect(0, 0, 20, 20);
            option.state = QStyle::State_Enabled | QStyle::State_Active | state;
            app.style()->drawPrimitive(radio ? QStyle::PE_IndicatorRadioButton
                                             : QStyle::PE_IndicatorCheckBox,
                                       &option, p, &toolHost);
        });
    };
    drawIndicator(QStyle::State_None, false, "indicator-unchecked");
    drawIndicator(QStyle::State_HasFocus, false, "indicator-focused");
    drawIndicator(QStyle::State_MouseOver, false, "indicator-hover");
    drawIndicator(QStyle::State_On, false, "indicator-checked");
    drawIndicator(QStyle::State_NoChange, false, "indicator-partial");
    drawIndicator(QStyle::State_On, true, "indicator-radio-checked");
    saveRendered(QSize(20, 20), QStringLiteral("indicator-disabled"), outdir,
                 QStringLiteral("indicator-disabled"), [&](QPainter *p) {
        QStyleOptionButton option;
        option.initFrom(&toolHost);
        option.rect = QRect(0, 0, 20, 20);
        option.state = QStyle::State_Active;
        app.style()->drawPrimitive(QStyle::PE_IndicatorCheckBox, &option, p, &toolHost);
    });

    // Disabled field family: the Login Screen settings page greys out whole
    // groups of combos and edits, so their surface must stay legible.
    QComboBox disabledCombo;
    disabledCombo.setEnabled(false);
    disabledCombo.addItems({QStringLiteral("as user:")});
    grab(disabledCombo, QStringLiteral("disabled-combo"), outdir);

    QComboBox disabledEditable;
    disabledEditable.setEditable(true);
    disabledEditable.setEnabled(false);
    disabledEditable.addItems({QStringLiteral("with session:")});
    grab(disabledEditable, QStringLiteral("disabled-editable-combo"), outdir);
    if (auto *child = disabledEditable.findChild<QLineEdit *>()) {
        std::fprintf(stderr, "disabled editable child: autofill=%d Base=%s\n",
                     int(child->autoFillBackground()),
                     qPrintable(child->palette().color(QPalette::Disabled, QPalette::Base).name()));
    }

    QLineEdit disabledEdit;
    disabledEdit.setEnabled(false);
    disabledEdit.setText(QStringLiteral("disabled edit"));
    grab(disabledEdit, QStringLiteral("disabled-lineedit"), outdir);

    // Scroll bar gutter: the 12px clamp is asserted against Breeze's 21px base.
    {
        QScrollBar scrollbar(Qt::Vertical);
        scrollbar.setRange(0, 100);
        scrollbar.setPageStep(10);
        scrollbar.resize(scrollbar.sizeHint());
        scrollbar.grab().save(QStringLiteral("%1/scrollbar.png").arg(outdir));
        // Hovered: the handle widens 2px and recentres; the gutter stays 12px.
        const auto barRender = [&](QStyle::State extra, const QString &name) {
            saveRendered(QSize(12, 120), name, outdir, name, [&](QPainter *p) {
                QStyleOptionSlider option;
                option.initFrom(&scrollbar);
                option.styleObject = &scrollbar;
                option.rect = QRect(0, 0, 12, 120);
                option.orientation = Qt::Vertical;
                option.minimum = 0;
                option.maximum = 100;
                option.pageStep = 20;
                option.sliderPosition = 0;
                option.subControls = QStyle::SC_ScrollBarSlider;
                option.state |= QStyle::State_Enabled | extra;
                app.style()->drawComplexControl(QStyle::CC_ScrollBar, &option, p, &scrollbar);
            });
        };
        barRender(QStyle::State_None, QStringLiteral("scrollbar-rest"));
        barRender(QStyle::State_MouseOver, QStringLiteral("scrollbar-hover"));
        const auto *proxy = qobject_cast<const QProxyStyle *>(app.style());
        std::fprintf(stderr, "base style: %s\n",
                     proxy && proxy->baseStyle() ? proxy->baseStyle()->metaObject()->className() : "(none)");
    }

    // Simulate KDE's custom-element protocol exactly as KCapacityBar runs it:
    // the widget temporarily carries the element name in its objectName.
    statusCard.setObjectName(QStringLiteral("CE_CapacityBar"));
    const int classInfoIndex = statusCard.style()->metaObject()->indexOfClassInfo("X-KDE-CustomElements");
    const int customId = statusCard.style()->styleHint(static_cast<QStyle::StyleHint>(0xff000001),
                                                      nullptr, &statusCard);
    std::fprintf(stderr, "protocol: classInfo=%d customId=%d\n", classInfoIndex, customId);
    if (customId) {
        saveRendered(QSize(160, 12), QStringLiteral("capacity-meter-custom"), outdir,
                     QStringLiteral("capacity-meter-custom"), [&](QPainter *p) {
            QStyleOptionProgressBar option;
            option.initFrom(&statusCard);
            option.rect = QRect(0, 0, 160, 12);
            option.minimum = 0;
            option.maximum = 100;
            option.progress = 30;
            option.state |= QStyle::State_Enabled | QStyle::State_Horizontal;
            app.style()->drawControl(static_cast<QStyle::ControlElement>(customId), &option, p, &statusCard);
        });
    }
    statusCard.setObjectName(QString());

    return 0;
}
