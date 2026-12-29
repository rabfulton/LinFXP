#include "theme.h"
#include <QApplication>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QStyleHints>
#include <QtGlobal>
#include <cmath>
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

double luminance(const QColor &color) {
    auto linear = [](double value) {
        return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) +
           0.0722 * linear(color.blueF());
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
        const QColor arrow = luminance(color) > 0.18 ? Qt::black : Qt::white;
        QPen arrowPen(arrow, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(arrowPen);
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(6.5, 9.0), QPointF(17.5, 9.0));
        p.drawLine(QPointF(14.0, 5.8), QPointF(17.5, 9.0));
        p.drawLine(QPointF(14.0, 12.2), QPointF(17.5, 9.0));
        arrowPen.setColor(withAlpha(arrow, 200));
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
        p.drawLine(QPointF(4.5, 7.0), QPointF(15.0, 7.0));
        p.drawLine(QPointF(4.5, 12.0), QPointF(10.0, 12.0));
        p.drawLine(QPointF(4.5, 17.0), QPointF(10.0, 17.0));
        p.drawLine(QPointF(13.0, 15.0), QPointF(21.0, 15.0));
        p.drawLine(QPointF(17.0, 11.0), QPointF(17.0, 19.0));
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
    case Icon::Settings: {
        p.translate(12, 12);
        QPainterPath gear;
        gear.moveTo(-2.2, -7.4);
        for (int tooth = 0; tooth < 8; ++tooth) {
            QTransform rotation;
            rotation.rotate(45 * tooth);
            for (QPointF point :
                 {QPointF(-1.5, -10), QPointF(1.5, -10), QPointF(2.2, -7.4), QPointF(3.7, -6.8)})
                gear.lineTo(rotation.map(point));
        }
        gear.closeSubpath();
        p.drawPath(gear);
        p.drawEllipse(QPointF(0, 0), 3.2, 3.2);
        break;
    }
    }
    return pixmap;
}

QColor mix(const QColor &base, const QColor &tint, int percent) {
    auto channel = [percent](int a, int b) { return a + (b - a) * percent / 100; };
    return QColor(channel(base.red(), tint.red()), channel(base.green(), tint.green()),
                  channel(base.blue(), tint.blue()));
}

// In particular the desktop accent may be very close to the surface colour.
QColor readable(QColor color, const QColor &background) {
    const double bg = luminance(background);
    const QColor target = bg < 0.18 ? Qt::white : Qt::black;
    for (int i = 0; i < 20; ++i) {
        const double fg = luminance(color);
        if ((qMax(fg, bg) + 0.05) >= 4.5 * (qMin(fg, bg) + 0.05))
            break;
        color = mix(color, target, 15);
    }
    return color;
}

// Each badge has an opaque background so its contrast is independent of row
// selection. Its foreground is also the fill for the corresponding progress bar.
void setTransferColors(Colors &c, QRgb success, QRgb waiting, QRgb error) {
    auto badge = [&c](QColor ink) {
        const auto bg = mix(c.surface, ink, 12);
        return TransferColors{readable(ink, bg), bg};
    };
    c.running = badge(c.accent);
    c.completed = badge(QColor::fromRgb(success));
    c.pending = badge(QColor::fromRgb(waiting));
    c.failed = badge(QColor::fromRgb(error));
    c.inactive = badge(c.textMuted);
    c.primary = c.running.fg;
    c.accentText = c.dark ? c.inputBg : QColor(Qt::white);
    c.accentHover = mix(c.primary, c.dark ? Qt::white : Qt::black, 10);
    c.accentPressed = mix(c.primary, c.dark ? Qt::white : Qt::black, 20);
    c.selectionBg = mix(c.surface, c.accent, c.dark ? 32 : 20);
    c.selectionText = readable(c.dark ? QColor(Qt::white) : c.text, c.selectionBg);
    c.compareBg = mix(c.surface, c.pending.fg, c.dark ? 23 : 15);
    c.compareText = readable(c.pending.fg, c.compareBg);
    c.textMuted = readable(c.textMuted, c.card);
}

// Map DeskMD's window, editor, sidebar and surface colours to LinFXP's
// canvas, listings, inputs and cards. Derive interaction colours from each palette.
Colors preset(bool dark, QRgb canvas, QRgb surface, QRgb input, QRgb card, QRgb border, QRgb text,
              QRgb accent, QRgb success, QRgb waiting, QRgb urgent) {
    Colors c;
    c.dark = dark;
    c.canvas = QColor::fromRgb(canvas);
    c.surface = QColor::fromRgb(surface);
    c.inputBg = QColor::fromRgb(input);
    c.card = QColor::fromRgb(card);
    c.cardBorder = QColor::fromRgb(border);
    c.text = QColor::fromRgb(text);
    c.accent = QColor::fromRgb(accent);
    c.folder = c.accent;
    c.surfaceAlt = mix(c.surface, c.card, 45);
    c.surfaceHover = mix(c.surface, c.accent, 15);
    c.inputBorder = mix(c.cardBorder, c.text, 12);
    c.textMuted = mix(c.text, c.card, dark ? 22 : 10);
    c.headerBg = mix(c.surface, c.card, 85);
    c.btnBg = mix(c.card, c.surface, 45);
    c.btnHover = mix(c.btnBg, c.accent, 14);
    c.btnPressed = mix(c.btnBg, c.accent, 24);
    c.btnBorder = c.inputBorder;
    c.btnDisabledBg = c.card;
    c.btnDisabledBorder = c.cardBorder;
    c.scrollHandle = mix(c.cardBorder, c.text, 15);
    c.scrollHover = mix(c.cardBorder, c.text, 38);
    c.track = mix(c.surface, c.text, 10);

    c.accentSoft = withAlpha(c.accent, dark ? 36 : 26);
    setTransferColors(c, success, waiting, urgent);
    return c;
}

struct Scheme {
    Mode mode;
    const char *id;
    const char *name;
    Colors presetColors = {};
};

// Keep the original three modes responsive to the desktop accent.
const Scheme schemes[] = {
    {Mode::System, "system", "System"},
    {Mode::Light, "light", "Light"},
    {Mode::Dark, "dark", "Dark"},
    {Mode::Cappuccino, "cappuccino", "Cappuccino",
     preset(true, 0x1c1511, 0x241b16, 0x18110d, 0x31251e, 0x543f32, 0xe9d7c3, 0xe39d5c, 0xb1d297,
            0xf3ca80, 0xe06c58)},
    {Mode::Forest, "forest", "Deep Forest",
     preset(true, 0x111a14, 0x16221b, 0x0e1611, 0x203026, 0x375442, 0xd4e6d8, 0x58c982, 0xa2de86,
            0xe2d275, 0xe06c75)},
    {Mode::TokyoNight, "tokyo-night", "Tokyo Night",
     preset(true, 0x121422, 0x171a2d, 0x0f111d, 0x222742, 0x3f4975, 0xc2ccf5, 0x7aa2f7, 0x9ece6a,
            0xf0b35e, 0xf7768e)},
    {Mode::Nord, "nord", "Nord",
     preset(true, 0x242b36, 0x2b3340, 0x212832, 0x374152, 0x4e5c73, 0xd8e0eb, 0x88c0d0, 0xa3be8c,
            0xebcb8b, 0xe5858c)},
    {Mode::GruvboxDark, "gruvbox-dark", "Gruvbox Dark",
     preset(true, 0x1e1c1a, 0x282623, 0x1a1816, 0x3a3631, 0x595047, 0xe5d5ad, 0xfe8019, 0xb8bb26,
            0xfabd2f, 0xfb4934)},
    {Mode::Dracula, "dracula", "Dracula",
     preset(true, 0x1d1828, 0x262034, 0x191423, 0x352d48, 0x554875, 0xede9f7, 0xbd93f9, 0x50fa7b,
            0xffb86c, 0xff5555)},
    {Mode::SolarizedLight, "solarized-light", "Solarized Light",
     preset(false, 0xeee8d5, 0xfdf6e3, 0xf3ecd8, 0xe6dfc9, 0xcfc6ad, 0x3f535a, 0x1e74b5, 0x156e68,
            0x8c6600, 0xcb2e2b)},
    {Mode::LatteCream, "latte-cream", "Latte Cream",
     preset(false, 0xece2d4, 0xf8f2e8, 0xefe5d8, 0xe4d7c5, 0xcfbda7, 0x453328, 0xb55d2c, 0x3d734b,
            0x7c5a2b, 0xc23b2b)},
};

} // namespace

const TransferColors &Colors::transfer(const QString &state) const {
    if (state == "Completed")
        return completed;
    if (state == "Running" || state == "Dispatching" || state == "Starting")
        return running;
    if (state == "Queued" || state == "Remote queue" || state == "Waiting")
        return pending;
    if (state == "Failed" || state == "Uncertain")
        return failed;
    return inactive;
}

Mode modeFromString(const QString &value) {
    for (const auto &scheme : schemes)
        if (value == scheme.id)
            return scheme.mode;
    return Mode::System;
}

QString modeToString(Mode mode) {
    for (const auto &scheme : schemes)
        if (mode == scheme.mode)
            return scheme.id;
    return "system";
}

void populateSelector(QComboBox *selector, Mode current) {
    selector->setIconSize(QSize(32, 16));
    selector->setMaxVisibleItems(int(std::size(schemes)));
    for (const auto &scheme : schemes) {
        const auto c = colors(QApplication::palette(), scheme.mode);
        QPixmap swatch(64, 32);
        swatch.setDevicePixelRatio(2);
        swatch.fill(Qt::transparent);
        QPainter painter(&swatch);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(c.inputBorder);
        painter.setBrush(c.surface);
        painter.drawRoundedRect(QRectF(0.5, 0.5, 31, 15), 4, 4);
        painter.setPen(Qt::NoPen);
        painter.setBrush(c.accent);
        painter.drawEllipse(QPointF(9, 8), 4, 4);
        painter.setBrush(c.text);
        painter.drawRoundedRect(QRectF(16, 7, 10, 2), 1, 1);
        painter.end();
        selector->addItem(QIcon(swatch), scheme.name, QString::fromLatin1(scheme.id));
    }
    selector->setCurrentIndex(selector->findData(modeToString(current)));
}

Colors colors(const QPalette &palette, Mode mode) {
    for (const auto &scheme : schemes)
        if (scheme.mode == mode && scheme.presetColors.canvas.isValid())
            return scheme.presetColors;
    Colors c;
    c.dark = mode == Mode::Dark || (mode == Mode::System && isSystemDark(palette));
    c.folder = c.dark ? QColor("#60a5fa") : QColor("#2563eb");
    c.track = c.dark ? QColor("#232936") : QColor("#e6ecf4");
    c.btnBg = c.dark ? QColor("#242a36") : QColor("#f8fafc");
    c.btnHover = c.dark ? QColor("#2d3544") : QColor("#eef2f8");
    c.btnPressed = c.dark ? QColor("#1f242f") : QColor("#e2e8f0");
    c.btnBorder = c.dark ? QColor("#353e4f") : QColor("#d0d7e3");
    c.btnDisabledBg = c.dark ? QColor("#181c24") : QColor("#f4f6fa");
    c.btnDisabledBorder = c.dark ? QColor("#252b37") : QColor("#e2e8f0");
    c.headerBg = c.dark ? QColor("#181c24") : QColor("#f8fafc");
    c.scrollHandle = c.dark ? QColor("#363e4f") : QColor("#cbd5e1");
    c.scrollHover = c.dark ? QColor("#4b556b") : QColor("#94a3b8");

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
    }
    c.accent = readable(pickAccent(palette, c.dark), c.card);
    c.accentSoft = withAlpha(c.accent, c.dark ? 48 : 28);
    if (c.dark)
        setTransferColors(c, 0x34d399, 0xfbbf24, 0xf87171);
    else
        setTransferColors(c, 0x059669, 0xb45309, 0xdc2626);
    return c;
}

QIcon icon(Icon kind, const QColor &color, int size) {
    QIcon result;
    for (auto scale : {1.0, 2.0}) {
        const auto pixmap = renderIcon(kind, color, size, scale);
        result.addPixmap(pixmap, QIcon::Normal);
        result.addPixmap(pixmap, QIcon::Selected);
        result.addPixmap(renderIcon(kind, withAlpha(color, 95), size, scale), QIcon::Disabled);
    }
    return result;
}

QIcon entryIcon(int sftpType, const Colors &c) {
    if (sftpType == SSH_FILEXFER_TYPE_DIRECTORY)
        return icon(Icon::Folder, c.folder, 16);
    if (sftpType == SSH_FILEXFER_TYPE_SYMLINK)
        return icon(Icon::Symlink, c.textMuted, 16);
    return icon(Icon::File, c.textMuted, 16);
}

QString stylesheet(const Colors &c) {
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
QFrame#themePreview {
    background-color: %21;
    border: 1px solid %18;
    border-radius: 7px;
}
QLabel#previewStatus {
    background-color: %30;
    color: %11;
    border-radius: 9px;
    padding: 3px 10px;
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
QPushButton#confirmDeleteButton, QPushButton[variant="danger"]:hover {
    background-color: %15;
    border-color: %16;
    color: %16;
}
QPushButton#confirmDeleteButton:hover {
    background-color: %16;
    color: %12;
}
QLabel#deleteQuestion {
    font-weight: 600;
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
QTreeWidget QLineEdit {
    padding: 0px 2px;
    min-height: 0px;
    border-radius: 3px;
}
QComboBox {
    padding-right: 28px;
}
QComboBox[currentIndex="-1"] {
    color: %5;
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
QHeaderView#directoryHeader::section {
    padding-right: 24px;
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
             c.btnBg.name(),             // %6
             c.btnBorder.name(),         // %7
             c.btnHover.name(),          // %8
             c.accent.name(),            // %9
             c.btnPressed.name(),        // %10
             c.primary.name(),           // %11
             c.accentText.name(),        // %12
             c.accentHover.name(),       // %13
             c.accentPressed.name(),     // %14
             c.failed.bg.name(),         // %15
             c.failed.fg.name(),         // %16
             c.inputBg.name(),           // %17
             c.inputBorder.name(),       // %18
             rgba(c.selectionBg),        // %19
             c.selectionText.name(),     // %20
             c.surface.name(),           // %21
             c.surfaceAlt.name(),        // %22
             c.surfaceHover.name(),      // %23
             c.headerBg.name(),          // %24
             rgba(c.accentSoft),         // %25
             c.scrollHandle.name(),      // %26
             c.scrollHover.name(),       // %27
             c.btnDisabledBg.name(),     // %28
             c.btnDisabledBorder.name(), // %29
             c.running.bg.name());       // %30
}

void apply(QWidget *window, const Colors &c) {
    QPalette pal = window->palette();
    pal.setColor(QPalette::Window, c.canvas);
    pal.setColor(QPalette::WindowText, c.text);
    pal.setColor(QPalette::Base, c.surface);
    pal.setColor(QPalette::AlternateBase, c.surfaceAlt);
    pal.setColor(QPalette::Text, c.text);
    pal.setColor(QPalette::Button, c.card);
    pal.setColor(QPalette::ButtonText, c.textMuted);
    pal.setColor(QPalette::Highlight, c.primary);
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
    QColor color =
        chevronColor.isValid() ? chevronColor : palette().color(QPalette::PlaceholderText);
    if (!isEnabled())
        color.setAlpha(100);
    p.setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const qreal cx = width() - 14.0;
    const qreal cy = height() / 2.0;
    p.drawLine(QPointF(cx - 4.0, cy - 2.0), QPointF(cx, cy + 2.2));
    p.drawLine(QPointF(cx, cy + 2.2), QPointF(cx + 4.0, cy - 2.0));
}

} // namespace Theme
