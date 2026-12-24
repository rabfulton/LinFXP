#pragma once
#include <QColor>
#include <QComboBox>
#include <QIcon>
#include <QPalette>
#include <QString>
#include <QWidget>

namespace Theme {

enum class Mode {
    System,
    Light,
    Dark,
};

enum class Icon {
    App,
    Folder,
    File,
    Symlink,
    Up,
    Browse,
    Refresh,
    Compare,
    Connections,
    QueueAdd,
    Play,
    Remove,
    Retry,
    Cancel,
    Clear,
    Connect,
    Sun,
    Moon,
    AutoTheme,
};

struct Colors {
    bool dark = false;
    QColor canvas;
    QColor card;
    QColor cardBorder;
    QColor surface;
    QColor surfaceAlt;
    QColor surfaceHover;
    QColor inputBg;
    QColor inputBorder;
    QColor text;
    QColor textMuted;
    QColor accent;
    QColor accentHover;
    QColor accentPressed;
    QColor accentSoft;
    QColor accentText;
    QColor success;
    QColor successSoft;
    QColor warning;
    QColor warningSoft;
    QColor danger;
    QColor dangerSoft;
    QColor neutralSoft;
    QColor selectionBg;
    QColor selectionText;
    QColor compareBg;
    QColor compareText;
};

Mode modeFromString(const QString &value);
QString modeToString(Mode mode);
Colors colors(const QPalette &palette, Mode mode = Mode::System);
QString stylesheet(const Colors &c);
void apply(QWidget *window, Mode mode = Mode::System);
QIcon icon(Icon kind, const QColor &color, int size = 16);
QIcon entryIcon(int sftpType, const Colors &c);

class ComboBox : public QComboBox {
  public:
    using QComboBox::QComboBox;
    void setChevronColor(const QColor &color);

  protected:
    void paintEvent(QPaintEvent *event) override;

  private:
    QColor chevronColor;
};

} // namespace Theme
