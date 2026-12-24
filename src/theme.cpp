#include "theme.h"
#include <QApplication>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QStyleHints>
#include <QtGlobal>
#include <libssh/sftp.h>

namespace Theme {
namespace {

bool isSystemDark(const QPalette &palette) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (auto *hints = QGuiApplication::styleHints()) {
        if (hints->colorScheme() == Qt::ColorScheme::Dark)
            return true;
        if (hints->colorScheme() == Qt::ColorScheme::Light)
            return false;
    }
#endif
    return palette.color(QPalette::Window).lightness() < 128;
}

QColor pickAccent(const QPalette &palette, bool dark) {
    QColor hl = palette.color(QPalette::Highlight);
    if (hl.isValid() && hl.saturation() >= 60 && hl.lightness() >= 40 && hl.lightness() <= 215) {
        if (dark && hl.lightness() < 110)
            return hl.lighter(135);
        if (!dark && hl.lightness() > 165)
            return hl.darker(125);
        return hl;
    }
    return dark ? QColor("#3b82f6") : QColor("#2563eb");
}

QColor withAlpha(QColor c, int alpha) {
    c.setAlpha(alpha);
    return c;
}

QString rgba(const QColor &c) {
    return QString("rgba(%1, %2, %3, %4)")
        .arg(c.red())
        .arg(c.green())
        .arg(c.blue())
        .arg(QString::number(c.alphaF(), 'f', 3));
}

QPixmap renderIcon(Icon kind, const QColor &color, int size, qreal dpr) {
    QPixmap pixmap(int(size * dpr), int(size * dpr));
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);

    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(size / 24.0, size / 24.0);

    QPen pen(color, 1.85, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    switch (kind) {
    case Icon::App: {
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawRoundedRect(QRectF(1.5, 1.5, 21.0, 21.0), 6.0, 6.0);
        QPen arrowPen(Qt::white, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(arrowPen);
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(6.5, 9.0), QPointF(17.5, 9.0));
        p.drawLine(QPointF(14.0, 5.8), QPointF(17.5, 9.0));
        p.drawLine(QPointF(14.0, 12.2), QPointF(17.5, 9.0));
        arrowPen.setColor(QColor(255, 255, 255, 190));
        p.setPen(arrowPen);
        p.drawLine(QPointF(17.5, 15.2), QPointF(6.5, 15.2));
        p.drawLine(QPointF(10.0, 12.0), QPointF(6.5, 15.2));
        p.drawLine(QPointF(10.0, 18.4), QPointF(6.5, 15.2));
        break;
    }
    case Icon::Folder: {
        QPainterPath path;
        path.moveTo(3.0, 7.2);
        path.quadTo(3.0, 5.2, 5.0, 5.2);
        path.lineTo(9.4, 5.2);
        path.lineTo(11.3, 7.4);
        path.lineTo(19.0, 7.4);
        path.quadTo(21.0, 7.4, 21.0, 9.4);
        path.lineTo(21.0, 17.4);
        path.quadTo(21.0, 19.4, 19.0, 19.4);
        path.lineTo(5.0, 19.4);
        path.quadTo(3.0, 19.4, 3.0, 17.4);
        path.closeSubpath();
        p.setBrush(withAlpha(color, 55));
        p.setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(path);
        break;
    }
    case Icon::File: {
        QPainterPath doc;
        doc.moveTo(6.0, 3.5);
        doc.lineTo(14.2, 3.5);
        doc.lineTo(18.5, 7.8);
        doc.lineTo(18.5, 19.0);
        doc.quadTo(18.5, 20.5, 17.0, 20.5);
        doc.lineTo(7.5, 20.5);
        doc.quadTo(6.0, 20.5, 6.0, 19.0);
        doc.closeSubpath();
        p.setBrush(withAlpha(color, 26));
        p.setPen(QPen(color, 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(doc);
        p.drawLine(QPointF(14.0, 3.8), QPointF(14.0, 8.0));
        p.drawLine(QPointF(14.0, 8.0), QPointF(18.2, 8.0));
        break;
    }
    case Icon::Symlink: {
        QPainterPath doc;
        doc.moveTo(6.0, 3.5);
        doc.lineTo(14.2, 3.5);
        doc.lineTo(18.5, 7.8);
        doc.lineTo(18.5, 19.0);
        doc.quadTo(18.5, 20.5, 17.0, 20.5);
        doc.lineTo(7.5, 20.5);
        doc.quadTo(6.0, 20.5, 6.0, 19.0);
        doc.closeSubpath();
        p.setBrush(withAlpha(color, 22));
        p.setPen(QPen(color, 1.6, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(doc);
        p.setPen(QPen(color, 1.75, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(QPointF(9.5, 15.5), QPointF(14.5, 10.5));
        p.drawLine(QPointF(11.0, 10.5), QPointF(14.5, 10.5));
        p.drawLine(QPointF(14.5, 10.5), QPointF(14.5, 14.0));
        break;
    }
    case Icon::Up:
        p.drawLine(QPointF(12.0, 18.5), QPointF(12.0, 5.5));
        p.drawLine(QPointF(6.5, 11.0), QPointF(12.0, 5.5));
        p.drawLine(QPointF(17.5, 11.0), QPointF(12.0, 5.5));
        break;
    case Icon::Browse: {
        QPainterPath path;
        path.moveTo(3.5, 7.5);
        path.quadTo(3.5, 5.5, 5.5, 5.5);
        path.lineTo(9.5, 5.5);
        path.lineTo(11.3, 7.5);
        path.lineTo(18.5, 7.5);
        path.quadTo(20.5, 7.5, 20.5, 9.5);
        path.lineTo(20.5, 17.0);
        path.quadTo(20.5, 19.0, 18.5, 19.0);
        path.lineTo(5.5, 19.0);
        path.quadTo(3.5, 19.0, 3.5, 17.0);
        path.closeSubpath();
        p.drawPath(path);
        break;
    }
    case Icon::Refresh: {
        QRectF arcRect(4.8, 4.8, 14.4, 14.4);
        p.drawArc(arcRect, 35 * 16, 290 * 16);
        p.drawLine(QPointF(16.2, 4.5), QPointF(18.6, 8.2));
        p.drawLine(QPointF(18.6, 8.2), QPointF(14.5, 8.6));
        break;
    }
    case Icon::Compare:
        p.drawRoundedRect(QRectF(3.5, 5.0, 6.8, 14.0), 2.0, 2.0);
        p.drawRoundedRect(QRectF(13.7, 5.0, 6.8, 14.0), 2.0, 2.0);
        p.drawLine(QPointF(6.0, 9.5), QPointF(8.0, 9.5));
        p.drawLine(QPointF(6.0, 13.0), QPointF(8.0, 13.0));
        p.drawLine(QPointF(16.0, 9.5), QPointF(18.0, 9.5));
        p.drawLine(QPointF(16.0, 13.0), QPointF(18.0, 13.0));
        break;
    case Icon::Connections:
        p.drawRoundedRect(QRectF(4.0, 4.2, 16.0, 6.2), 2.0, 2.0);
        p.drawRoundedRect(QRectF(4.0, 13.6, 16.0, 6.2), 2.0, 2.0);
        p.drawPoint(QPointF(7.6, 7.3));
        p.drawPoint(QPointF(7.6, 16.7));
        p.drawLine(QPointF(11.0, 7.3), QPointF(16.5, 7.3));
        p.drawLine(QPointF(11.0, 16.7), QPointF(16.5, 16.7));
        break;
    case Icon::QueueAdd:
        p.drawLine(QPointF(4.5, 8.0), QPointF(14.5, 8.0));
        p.drawLine(QPointF(4.5, 12.5), QPointF(11.5, 12.5));
        p.drawLine(QPointF(4.5, 17.0), QPointF(11.5, 17.0));
        p.drawLine(QPointF(14.5, 14.5), QPointF(20.0, 14.5));
        p.drawLine(QPointF(17.3, 11.8), QPointF(20.0, 14.5));
        p.drawLine(QPointF(17.3, 17.2), QPointF(20.0, 14.5));
        break;
    case Icon::Play: {
        QPainterPath tri;
        tri.moveTo(7.5, 5.5);
        tri.lineTo(18.5, 12.0);
        tri.lineTo(7.5, 18.5);
        tri.closeSubpath();
        p.setBrush(color);
        p.drawPath(tri);
        break;
    }
    case Icon::Remove:
        p.drawLine(QPointF(6.0, 12.0), QPointF(18.0, 12.0));
        p.drawRoundedRect(QRectF(3.5, 4.5, 17.0, 15.0), 3.0, 3.0);
        break;
    case Icon::Retry: {
        QRectF arcRect(4.8, 4.8, 14.4, 14.4);
        p.drawArc(arcRect, -45 * 16, 290 * 16);
        p.drawLine(QPointF(7.8, 4.5), QPointF(5.4, 8.2));
        p.drawLine(QPointF(5.4, 8.2), QPointF(9.5, 8.6));
        break;
    }
    case Icon::Cancel:
        p.drawEllipse(QRectF(4.0, 4.0, 16.0, 16.0));
        p.drawLine(QPointF(9.0, 9.0), QPointF(15.0, 15.0));
        p.drawLine(QPointF(15.0, 9.0), QPointF(9.0, 15.0));
        break;
    case Icon::Clear:
        p.drawLine(QPointF(5.0, 12.5), QPointF(9.8, 17.3));
        p.drawLine(QPointF(9.8, 17.3), QPointF(19.0, 7.2));
        break;
    case Icon::Connect:
        p.drawLine(QPointF(5.0, 12.0), QPointF(18.5, 12.0));
        p.drawLine(QPointF(13.5, 7.0), QPointF(18.5, 12.0));
        p.drawLine(QPointF(13.5, 17.0), QPointF(18.5, 12.0));
        break;
    case Icon::Sun:
        p.drawEllipse(QRectF(8.2, 8.2, 7.6, 7.6));
        p.drawLine(QPointF(12.0, 3.2), QPointF(12.0, 5.4));
        p.drawLine(QPointF(12.0, 18.6), QPointF(12.0, 20.8));
        p.drawLine(QPointF(3.2, 12.0), QPointF(5.4, 12.0));
        p.drawLine(QPointF(18.6, 12.0), QPointF(20.8, 12.0));
        p.drawLine(QPointF(5.8, 5.8), QPointF(7.4, 7.4));
        p.drawLine(QPointF(16.6, 16.6), QPointF(18.2, 18.2));
        p.drawLine(QPointF(18.2, 5.8), QPointF(16.6, 7.4));
        p.drawLine(QPointF(7.4, 16.6), QPointF(5.8, 18.2));
        break;
    case Icon::Moon: {
        QPainterPath moon;
        moon.moveTo(19.2, 14.5);
        moon.arcTo(QRectF(4.5, 4.5, 15.0, 15.0), -20, -250);
        moon.arcTo(QRectF(9.0, 3.2, 12.5, 12.5), 110, 155);
        moon.closeSubpath();
        p.drawPath(moon);
        break;
    }
    case Icon::AutoTheme: {
        p.drawEllipse(QRectF(4.2, 4.2, 15.6, 15.6));
        QPainterPath half;
        half.moveTo(12.0, 4.2);
        half.arcTo(QRectF(4.2, 4.2, 15.6, 15.6), 90, 180);
        half.closeSubpath();
        p.setBrush(color);
        p.drawPath(half);
        break;
    }
    }
    return pixmap;
}

} // namespace

Mode modeFromString(const QString &value) {
    if (value == "dark")
        return Mode::Dark;
    if (value == "light")
        return Mode::Light;
    return Mode::System;
}

QString modeToString(Mode mode) {
    if (mode == Mode::Dark)
        return "dark";
    if (mode == Mode::Light)
        return "light";
    return "system";
}

Colors colors(const QPalette &palette, Mode mode) {
    Colors c;
    c.dark = mode == Mode::Dark || (mode == Mode::System && isSystemDark(palette));
    c.accent = pickAccent(palette, c.dark);
    c.accentText = QColor("#ffffff");

    if (c.dark) {
        c.canvas = QColor("#12151b");
        c.card = QColor("#1a1e27");
        c.cardBorder = QColor("#2a3140");
        c.surface = QColor("#151820");
        c.surfaceAlt = QColor("#191d26");
        c.surfaceHover = QColor("#242b38");
        c.inputBg = QColor("#13161d");
        c.inputBorder = QColor("#31394a");
        c.text = QColor("#e6ebf3");
        c.textMuted = QColor("#8e99ad");
        c.accentHover = c.accent.lighter(112);
        c.accentPressed = c.accent.darker(115);
        c.accentSoft = withAlpha(c.accent, 48);
        c.success = QColor("#34d399");
        c.successSoft = QColor(52, 211, 153, 38);
        c.warning = QColor("#fbbf24");
        c.warningSoft = QColor(251, 191, 36, 38);
        c.danger = QColor("#f87171");
        c.dangerSoft = QColor(248, 113, 113, 38);
        c.neutralSoft = QColor(142, 153, 173, 34);
        c.selectionBg = withAlpha(c.accent, 82);
        c.selectionText = QColor("#ffffff");
        c.compareBg = QColor(145, 102, 22, 115);
        c.compareText = QColor("#fef08a");
    } else {
        c.canvas = QColor("#f1f4f9");
        c.card = QColor("#ffffff");
        c.cardBorder = QColor("#dce2ec");
        c.surface = QColor("#ffffff");
        c.surfaceAlt = QColor("#f7f9fc");
        c.surfaceHover = QColor("#edf2f9");
        c.inputBg = QColor("#ffffff");
        c.inputBorder = QColor("#cbd5e1");
        c.text = QColor("#18202c");
        c.textMuted = QColor("#5d6a7e");
        c.accentHover = c.accent.darker(110);
        c.accentPressed = c.accent.darker(122);
        c.accentSoft = withAlpha(c.accent, 28);
        c.success = QColor("#059669");
        c.successSoft = QColor(5, 150, 105, 28);
        c.warning = QColor("#b45309");
        c.warningSoft = QColor(217, 119, 6, 28);
        c.danger = QColor("#dc2626");
        c.dangerSoft = QColor(220, 38, 38, 26);
        c.neutralSoft = QColor(93, 106, 126, 24);
        c.selectionBg = withAlpha(c.accent, 36);
        c.selectionText = QColor("#0f172a");
        c.compareBg = QColor("#fef3c7");
        c.compareText = QColor("#78350f");
    }
    return c;
}

QIcon icon(Icon kind, const QColor &color, int size) {
    QIcon result;
    result.addPixmap(renderIcon(kind, color, size, 1.0), QIcon::Normal);
    result.addPixmap(renderIcon(kind, color, size, 2.0), QIcon::Normal);
    QColor disabled = withAlpha(color, 95);
    result.addPixmap(renderIcon(kind, disabled, size, 1.0), QIcon::Disabled);
    result.addPixmap(renderIcon(kind, disabled, size, 2.0), QIcon::Disabled);
    return result;
}

QIcon entryIcon(int sftpType, const Colors &c) {
    if (sftpType == SSH_FILEXFER_TYPE_DIRECTORY)
        return icon(Icon::Folder, c.dark ? QColor("#60a5fa") : QColor("#2563eb"), 16);
    if (sftpType == SSH_FILEXFER_TYPE_SYMLINK)
        return icon(Icon::Symlink, c.textMuted, 16);
    return icon(Icon::File, c.textMuted, 16);
}

QString stylesheet(const Colors &c) {
    QColor btnBg = c.dark ? QColor("#242a36") : QColor("#f8fafc");
    QColor btnHover = c.dark ? QColor("#2d3544") : QColor("#eef2f8");
    QColor btnPressed = c.dark ? QColor("#1f242f") : QColor("#e2e8f0");
    QColor btnBorder = c.dark ? QColor("#353e4f") : QColor("#d0d7e3");
    QColor btnDisabledBg = c.dark ? QColor("#181c24") : QColor("#f4f6fa");
    QColor btnDisabledBorder = c.dark ? QColor("#252b37") : QColor("#e2e8f0");
    QColor headerBg = c.dark ? QColor("#181c24") : QColor("#f8fafc");
    QColor scrollHandle = c.dark ? QColor("#363e4f") : QColor("#cbd5e1");
    QColor scrollHover = c.dark ? QColor("#4b556b") : QColor("#94a3b8");

    return QString(R"(
QMainWindow, QDialog {
    background-color: %1;
    color: %2;
}
QWidget#centralSurface {
    background-color: %1;
}
QFrame#paneCard, QFrame#queueCard {
    background-color: %3;
    border: 1px solid %4;
    border-radius: 10px;
}
QLabel {
    color: %2;
    background: transparent;
}
QLabel#appTitle {
    color: %2;
    font-size: 18pt;
    font-weight: 700;
}
QLabel#appSubtitle {
    color: %5;
    font-size: 9.5pt;
}
QLabel#sectionTitle {
    color: %5;
    font-size: 8.5pt;
    font-weight: 700;
    letter-spacing: 0.8px;
}
QLabel#mutedInfo {
    color: %5;
    font-size: 9pt;
}
QPushButton {
    background-color: %6;
    color: %2;
    border: 1px solid %7;
    border-radius: 6px;
    padding: 5px 12px;
    min-height: 20px;
    font-weight: 500;
}
QPushButton:hover {
    background-color: %8;
    border-color: %9;
}
QPushButton:pressed {
    background-color: %10;
}
QPushButton:disabled {
    background-color: %28;
    border-color: %29;
    color: %5;
}
QPushButton[variant="primary"] {
    background-color: %11;
    color: %12;
    border: 1px solid %11;
    font-weight: 600;
}
QPushButton[variant="primary"]:hover {
    background-color: %13;
    border-color: %13;
}
QPushButton[variant="primary"]:pressed {
    background-color: %14;
    border-color: %14;
}
QPushButton[variant="subtle"] {
    background-color: transparent;
    border: 1px solid %4;
}
QPushButton[variant="subtle"]:hover {
    background-color: %8;
    border-color: %9;
}
QPushButton[variant="danger"]:hover {
    background-color: %15;
    border-color: %16;
    color: %16;
}
QToolButton {
    background-color: %6;
    color: %2;
    border: 1px solid %7;
    border-radius: 6px;
    padding: 4px;
}
QToolButton:hover {
    background-color: %8;
    border-color: %9;
}
QToolButton:pressed {
    background-color: %10;
}
QToolButton:disabled {
    background-color: %28;
    border-color: %29;
    color: %5;
}
QLineEdit, QComboBox, QSpinBox {
    background-color: %17;
    color: %2;
    border: 1px solid %18;
    border-radius: 6px;
    padding: 5px 9px;
    min-height: 20px;
    selection-background-color: %11;
    selection-color: %12;
}
QComboBox {
    padding-right: 28px;
}
QLineEdit:hover, QComboBox:hover, QSpinBox:hover {
    border-color: %9;
}
QLineEdit:focus, QComboBox:focus, QSpinBox:focus {
    border: 1px solid %11;
}
QComboBox::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: top right;
    width: 26px;
    border: none;
    background: transparent;
}
QComboBox::down-arrow {
    image: none;
    width: 0px;
    height: 0px;
}
QComboBox QAbstractItemView {
    background-color: %3;
    color: %2;
    border: 1px solid %4;
    border-radius: 6px;
    selection-background-color: %19;
    selection-color: %20;
    padding: 3px;
    outline: 0;
}
QTreeWidget, QListWidget {
    background-color: %21;
    alternate-background-color: %22;
    color: %2;
    border: 1px solid %4;
    border-radius: 7px;
    outline: 0;
    show-decoration-selected: 1;
}
QTreeWidget::item, QListWidget::item {
    padding: 4px 6px;
    border: none;
}
QTreeWidget::item:hover, QListWidget::item:hover {
    background-color: %23;
}
QTreeWidget::item:selected, QListWidget::item:selected {
    background-color: %19;
    color: %20;
}
QHeaderView {
    background-color: %24;
    border: none;
}
QHeaderView::section {
    background-color: %24;
    color: %5;
    border: none;
    border-bottom: 1px solid %4;
    border-right: 1px solid %4;
    padding: 6px 8px;
    font-weight: 600;
    font-size: 8.5pt;
}
QHeaderView::section:last {
    border-right: none;
}
QHeaderView::section:hover {
    color: %2;
    background-color: %23;
}
QSplitter::handle {
    background: transparent;
}
QSplitter::handle:horizontal {
    width: 10px;
}
QSplitter::handle:vertical {
    height: 10px;
}
QSplitter::handle:hover {
    background-color: %25;
    border-radius: 3px;
}
QMenu {
    background-color: %3;
    color: %2;
    border: 1px solid %4;
    border-radius: 8px;
    padding: 4px;
}
QMenu::item {
    padding: 6px 24px 6px 12px;
    border-radius: 5px;
}
QMenu::item:selected {
    background-color: %19;
    color: %20;
}
QMenu::item:disabled {
    color: %5;
}
QMenu::separator {
    height: 1px;
    background-color: %4;
    margin: 4px 6px;
}
QStatusBar {
    background-color: %1;
    color: %5;
    border-top: 1px solid %4;
    padding: 2px 10px;
    font-size: 9pt;
}
QStatusBar::item {
    border: none;
}
QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: %26;
    border-radius: 4px;
    min-height: 28px;
}
QScrollBar::handle:vertical:hover {
    background: %27;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    background: none;
    height: 0px;
}
QScrollBar:horizontal {
    background: transparent;
    height: 10px;
    margin: 2px;
}
QScrollBar::handle:horizontal {
    background: %26;
    border-radius: 4px;
    min-width: 28px;
}
QScrollBar::handle:horizontal:hover {
    background: %27;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal,
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
    background: none;
    width: 0px;
}
QCheckBox {
    spacing: 8px;
    color: %2;
}
)")
        .arg(c.canvas.name(),            // %1
             c.text.name(),              // %2
             c.card.name(),              // %3
             c.cardBorder.name(),        // %4
             c.textMuted.name(),         // %5
             btnBg.name(),               // %6
             btnBorder.name(),           // %7
             btnHover.name(),            // %8
             c.accent.name(),            // %9
             btnPressed.name(),          // %10
             c.accent.name(),            // %11
             c.accentText.name(),        // %12
             c.accentHover.name(),       // %13
             c.accentPressed.name(),     // %14
             rgba(c.dangerSoft),         // %15
             c.danger.name(),            // %16
             c.inputBg.name(),           // %17
             c.inputBorder.name(),       // %18
             rgba(c.selectionBg),        // %19
             c.selectionText.name(),     // %20
             c.surface.name(),           // %21
             c.surfaceAlt.name(),        // %22
             c.surfaceHover.name(),      // %23
             headerBg.name(),            // %24
             rgba(c.accentSoft),         // %25
             scrollHandle.name(),        // %26
             scrollHover.name(),         // %27
             btnDisabledBg.name(),       // %28
             btnDisabledBorder.name());  // %29
}

void apply(QWidget *window, Mode mode) {
    auto c = colors(QApplication::palette(), mode);
    QPalette pal = window->palette();
    pal.setColor(QPalette::Window, c.canvas);
    pal.setColor(QPalette::WindowText, c.text);
    pal.setColor(QPalette::Base, c.surface);
    pal.setColor(QPalette::AlternateBase, c.surfaceAlt);
    pal.setColor(QPalette::Text, c.text);
    pal.setColor(QPalette::Button, c.card);
    pal.setColor(QPalette::ButtonText, c.textMuted);
    pal.setColor(QPalette::Highlight, c.accent);
    pal.setColor(QPalette::HighlightedText, c.accentText);
    pal.setColor(QPalette::PlaceholderText, c.textMuted);
    window->setPalette(pal);
    window->setStyleSheet(stylesheet(c));
}

void ComboBox::setChevronColor(const QColor &color) {
    chevronColor = color;
    update();
}

void ComboBox::paintEvent(QPaintEvent *event) {
    QComboBox::paintEvent(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    QColor color = chevronColor.isValid() ? chevronColor : palette().color(QPalette::PlaceholderText);
    if (!isEnabled())
        color.setAlpha(100);
    p.setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const qreal cx = width() - 14.0;
    const qreal cy = height() / 2.0;
    p.drawLine(QPointF(cx - 4.0, cy - 2.0), QPointF(cx, cy + 2.2));
    p.drawLine(QPointF(cx, cy + 2.2), QPointF(cx + 4.0, cy - 2.0));
}

} // namespace Theme
