#include "window.h"
#include "directoryitem.h"
#include "theme.h"
#include "transfer.h"
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonDocument>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QStyleHints>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QUuid>
#include <QVBoxLayout>
#include <QtConcurrent>

namespace {
class QueueStatusDelegate : public QStyledItemDelegate {
    const Theme::Colors &colors;

  public:
    explicit QueueStatusDelegate(const Theme::Colors &palette, QObject *parent)
        : QStyledItemDelegate(parent), colors(palette) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        s.setWidth(s.width() + 24);
        s.setHeight(qMax(s.height(), 32));
        return s;
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        opt.text.clear();
        auto viewStyle = opt.widget ? opt.widget->style() : QApplication::style();
        viewStyle->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);

        const QString text = index.data(Qt::DisplayRole).toString();
        if (text.isEmpty())
            return;

        const auto &st = colors.transfer(text);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        QFont font = opt.font;
        font.setPointSizeF(qMax(8.0, font.pointSizeF() - 0.8));
        font.setWeight(QFont::DemiBold);
        painter->setFont(font);

        QFontMetrics fm(font);
        const int dotSize = 6;
        const int hPad = 8;
        const int gap = 5;
        const int pillHeight = 20;
        const int maxWidth = qMax(24, opt.rect.width() - 8);
        const QString elided =
            fm.elidedText(text, Qt::ElideRight, qMax(10, maxWidth - hPad * 2 - dotSize - gap));
        const int pillWidth =
            qMin(maxWidth, hPad * 2 + dotSize + gap + fm.horizontalAdvance(elided) + 2);

        QRectF pill(opt.rect.left() + 4, opt.rect.center().y() - pillHeight / 2.0, pillWidth,
                    pillHeight);
        painter->setPen(Qt::NoPen);
        painter->setBrush(st.bg);
        painter->drawRoundedRect(pill, pillHeight / 2.0, pillHeight / 2.0);

        QRectF dot(pill.left() + hPad, pill.center().y() - dotSize / 2.0, dotSize, dotSize);
        painter->setBrush(st.fg);
        painter->drawEllipse(dot);

        painter->setPen(st.fg);
        QRectF textRect(dot.right() + gap, pill.top(), pill.right() - dot.right() - gap - hPad + 2,
                        pill.height());
        painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, elided);
        painter->restore();
    }
};

class QueueProgressDelegate : public QStyledItemDelegate {
    const Theme::Colors &colors;

  public:
    explicit QueueProgressDelegate(const Theme::Colors &palette, QObject *parent)
        : QStyledItemDelegate(parent), colors(palette) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        s.setWidth(qMax(s.width() + 12, 155));
        s.setHeight(qMax(s.height(), 32));
        return s;
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        opt.text.clear();
        auto viewStyle = opt.widget ? opt.widget->style() : QApplication::style();
        viewStyle->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);

        const int progress = qBound(0, index.data(Qt::UserRole).toInt(), 1000);
        const QString text = opt.fontMetrics.elidedText(
            index.data(Qt::DisplayRole).toString(), Qt::ElideRight, qMax(0, opt.rect.width() - 18));
        const QString state = index.siblingAtColumn(2).data(Qt::DisplayRole).toString();

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        const qreal barHeight = 18.0;
        QRectF track(opt.rect.left() + 6, opt.rect.center().y() - barHeight / 2.0,
                     qMax(20.0, opt.rect.width() - 12.0), barHeight);
        const qreal radius = barHeight / 2.0;

        const auto &style = colors.transfer(state);
        painter->setPen(Qt::NoPen);
        painter->setBrush(colors.track);
        painter->drawRoundedRect(track, radius, radius);

        const qreal fillWidth = track.width() * progress / 1000.0;
        if (progress > 0) {
            QPainterPath outline;
            outline.addRoundedRect(track, radius, radius);
            painter->save();
            painter->setClipPath(outline, Qt::IntersectClip);
            painter->fillRect(QRectF(track.topLeft(), QSizeF(fillWidth, track.height())), style.fg);
            painter->restore();
        }

        QFont font = opt.font;
        font.setPointSizeF(qMax(8.0, font.pointSizeF() - 0.5));
        font.setWeight(QFont::Medium);
        painter->setFont(font);

        // Clip the two text colours at the exact edge of the progress fill.
        auto drawText = [&](qreal start, qreal width, const QColor &color) {
            if (width <= 0)
                return;
            painter->save();
            painter->setClipRect(QRectF(track.left() + start, track.top(), width, track.height()),
                                 Qt::IntersectClip);
            painter->setPen(color);
            painter->drawText(track, Qt::AlignCenter, text);
            painter->restore();
        };
        drawText(0, fillWidth, colors.accentText);
        drawText(fillWidth, track.width() - fillWidth, colors.text);
        painter->restore();
    }
};

class FilenameDelegate : public QStyledItemDelegate {
    std::function<bool()> middleEllipsis;

  public:
    std::function<void(const QString &, const QString &)> rename;

    FilenameDelegate(std::function<bool()> enabled, QObject *parent)
        : QStyledItemDelegate(parent), middleEllipsis(std::move(enabled)) {}

    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override {
        QStyledItemDelegate::initStyleOption(option, index);
        option->textElideMode = middleEllipsis() ? Qt::ElideMiddle : Qt::ElideRight;
    }

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &,
                          const QModelIndex &index) const override {
        if (!rename)
            return nullptr;
        auto field = new QLineEdit(parent);
        const auto name = index.data().toString();
        const int dot = name.lastIndexOf('.');
        // The view selects the entire name when it gives the editor focus.
        if (!index.data(Qt::UserRole + 1).toBool() && dot > 0)
            QTimer::singleShot(0, field, [field, dot] { field->setSelection(0, dot); });
        // Only Enter confirms an edit. Focus loss or closing the pane cancels it.
        connect(field, &QLineEdit::returnPressed, this, [this, field, name] {
            if (field->text() != name)
                rename(name, field->text());
        });
        return field;
    }

    void setModelData(QWidget *, QAbstractItemModel *, const QModelIndex &) const override {
        // Only the refreshed directory listing should change the displayed name.
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        s.setHeight(qMax(s.height(), 28));
        return s;
    }
};

QToolButton *toolButton(const QString &tooltip, QBoxLayout *layout, std::function<void()> action) {
    auto b = new QToolButton;
    b->setToolTip(tooltip);
    b->setFixedSize(32, 32);
    b->setIconSize(QSize(15, 15));
    b->setCursor(Qt::PointingHandCursor);
    layout->addWidget(b);
    QObject::connect(b, &QToolButton::clicked, b, std::move(action));
    return b;
}
QString uid() {
    return QUuid::createUuid().toString(QUuid::Id128);
}
QString bytes(double size) {
    const char *units[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    int unit = 0;
    while (size >= 1024 && unit < 4) {
        size /= 1024;
        ++unit;
    }
    return QString::number(size, 'f', unit ? 1 : 0) + " " + units[unit];
}
QPushButton *button(const QString &text, QBoxLayout *layout, std::function<void()> action) {
    auto b = new QPushButton(text);
    b->setCursor(Qt::PointingHandCursor);
    b->setIconSize(QSize(15, 15));
    layout->addWidget(b);
    QObject::connect(b, &QPushButton::clicked, b, std::move(action));
    return b;
}
bool terminal(const QString &state) {
    return state == "Completed" || state == "Failed" || state == "Cancelled";
}
void selectContextItem(QTreeWidget *tree, const QPoint &point) {
    auto item = tree->itemAt(point);
    if (!item)
        return;
    if (!item->isSelected())
        tree->clearSelection();
    tree->setCurrentItem(item, 0, QItemSelectionModel::NoUpdate);
    item->setSelected(true);
}

void invertSelection(FileList *tree) {
    auto model = tree->model();
    if (model->rowCount())
        tree->selectionModel()->select(
            QItemSelection(model->index(0, 0), model->index(model->rowCount() - 1, 0)),
            QItemSelectionModel::Toggle | QItemSelectionModel::Rows);
}
} // namespace
Window::Window() {
    setWindowTitle("LinFXP — Remote file transfers");
    resize(1200, 780);
    configPath =
        QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/state.json";
    QFile state(configPath);
    QJsonObject paneSelections;
    if (state.exists()) {
        if (!state.open(QIODevice::ReadOnly))
            throw std::runtime_error("Cannot read LinFXP state");
        QJsonParseError error;
        auto document = QJsonDocument::fromJson(state.readAll(), &error);
        if (error.error != QJsonParseError::NoError || !document.isObject())
            throw std::runtime_error(
                "LinFXP state is invalid; preserve state.json before repairing it");
        auto obj = document.object();
        for (auto value : obj["profiles"].toArray())
            profiles.append(Profile::fromJson(value.toObject()));
        jobs = obj["jobs"].toArray();
        sessions = obj["sessions"].toObject();
        paneSelections = obj["panes"].toObject();
        displayedTheme = themeMode = Theme::modeFromString(obj["theme"].toString());
        foldersFirst = obj["folders_first"].toBool();
        middleEllipsis = obj["middle_ellipsis"].toBool();
    }
    auto central = new QWidget;
    central->setObjectName("centralSurface");
    auto layout = new QVBoxLayout(central);
    layout->setContentsMargins(16, 14, 16, 12);
    layout->setSpacing(12);

    auto heading = new QHBoxLayout;
    heading->setSpacing(10);
    logoLabel = new QLabel;
    logoLabel->setFixedSize(32, 32);
    heading->addWidget(logoLabel);

    auto title = new QLabel("LinFXP");
    title->setObjectName("appTitle");
    heading->addWidget(title);
    heading->addStretch();

    compareButton = button("Compare", heading, [this] { compareDirectories(); });
    compareButton->setObjectName("compareDirectories");
    compareButton->setToolTip("Highlight names missing from the other displayed listing; "
                              "case-sensitive, without recursion or size/content checks");
    sessionsButton = button("Sessions…", heading, [this] { manageSessions(); });
    sessionsButton->setObjectName("manageSessions");
    settingsButton = toolButton("Settings", heading, [this] { showSettings(); });
    settingsButton->setObjectName("settingsButton");
    settingsButton->setAccessibleName("Settings");
    settingsButton->setIconSize(QSize(18, 18));
    layout->addLayout(heading);

    auto vertical = new QSplitter(Qt::Vertical);
    vertical->setChildrenCollapsible(false);
    auto horizontal = new QSplitter(Qt::Horizontal);
    horizontal->setChildrenCollapsible(false);
    horizontal->addWidget(makePane(left));
    horizontal->addWidget(makePane(right));
    horizontal->setSizes({580, 580});
    vertical->addWidget(horizontal);

    auto queueCard = new QFrame;
    queueCard->setObjectName("queueCard");
    auto qlayout = new QVBoxLayout(queueCard);
    qlayout->setContentsMargins(12, 10, 12, 10);
    qlayout->setSpacing(8);

    auto queueHeader = new QHBoxLayout;
    queueHeader->setSpacing(8);
    auto queueTitle = new QLabel("TRANSFER QUEUE");
    queueTitle->setObjectName("sectionTitle");
    queueHeader->addWidget(queueTitle);
    queueHeader->addStretch();
    summary = new QLabel;
    summary->setObjectName("mutedInfo");
    queueHeader->addWidget(summary);
    qlayout->addLayout(queueHeader);

    auto actions = new QHBoxLayout;
    actions->setSpacing(8);
    queueAddButton = button("Queue selected →", actions, [this] { addToQueue(*activePane); });
    queueAddButton->setObjectName("queueSelected");
    auto updateQueueButton = [this] {
        queueAddButton->setText(activePane == &left ? "Queue selected →" : "← Queue selected");
        queueAddButton->setEnabled(activePane->tree->selectionModel()->hasSelection());
    };
    connect(qApp, &QApplication::focusChanged, this,
            [this, updateQueueButton](QWidget *, QWidget *now) {
                for (Pane *pane : {&left, &right})
                    if (now == pane->tree) {
                        activePane = pane;
                        updateQueueButton();
                    }
            });
    for (Pane *pane : {&left, &right})
        connect(pane->tree, &QTreeWidget::itemSelectionChanged, this,
                [this, pane, updateQueueButton] {
                    if (pane->tree->selectionModel()->hasSelection())
                        activePane = pane;
                    updateQueueButton();
                });
    updateQueueButton();
    startQueueButton = button("Start queue", actions, [this] { startQueue(); });
    startQueueButton->setProperty("variant", "primary");
    actions->addStretch();
    removeButton = button("Remove selected", actions, [this] { removeSelected(); });
    removeButton->setObjectName("removeQueueItems");
    retryButton = button("Retry / resume", actions, [this] { retrySelected(); });
    retryButton->setToolTip(
        "Retry the selected transfer batches, preserving completed and removed files");
    cancelButton = button("Cancel batch", actions, [this] { cancelSelected(); });
    cancelButton->setProperty("variant", "danger");
    clearButton = button("Clear finished", actions, [this] { clearFinished(); });
    clearButton->setProperty("variant", "subtle");
    qlayout->addLayout(actions);

    queue = new FileList({"Transfer", "From → To", "Status", "Progress", "Size", "Method"});
    queue->setItemDelegateForColumn(0,
                                    new FilenameDelegate([this] { return middleEllipsis; }, queue));
    queue->headerItem()->setTextAlignment(4, Qt::AlignRight | Qt::AlignVCenter);
    queue->setItemDelegateForColumn(2, new QueueStatusDelegate(appearance, queue));
    queue->setItemDelegateForColumn(3, new QueueProgressDelegate(appearance, queue));
    connect(queue, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem *, int) { showTransferDetails(); });
    queue->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(queue, &QWidget::customContextMenuRequested, this, [this](const QPoint &point) {
        selectContextItem(queue, point);
        QMenu menu(this);
        queueActions(menu);
        menu.exec(queue->viewport()->mapToGlobal(point));
    });
    qlayout->addWidget(queue);
    vertical->addWidget(queueCard);
    vertical->setSizes({440, 260});
    layout->addWidget(vertical);
    setCentralWidget(central);
    statusBar()->setSizeGripEnabled(false);
    applyTheme();
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (auto *hints = QGuiApplication::styleHints()) {
        connect(hints, &QStyleHints::colorSchemeChanged, this, [this] {
            if (displayedTheme == Theme::Mode::System)
                applyTheme();
        });
    }
#endif
    refreshProfiles();
    for (Pane *p : {&left, &right}) {
        const QString side = p == &left ? "source" : "destination";
        p->showHidden = paneSelections[side + "_show_hidden"].toBool();
        const QString id = paneSelections[side].toString();
        if (!id.isEmpty() && id != "__manage__") {
            QSignalBlocker blocker(p->profile);
            p->profile->setCurrentIndex(p->profile->findData(id));
        }
        profileChanged(*p);
        if (id == "__local__") {
            const auto path = paneSelections[side + "_local_path"].toString();
            if (!path.isEmpty())
                p->path->setText(path);
        }
    }
    renderQueue();
    connect(&timer, &QTimer::timeout, this, [this] { poll(); });
    timer.start(4000);
}
QWidget *Window::makePane(Pane &p) {
    auto box = new QFrame;
    box->setObjectName("paneCard");
    auto layout = new QVBoxLayout(box);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(8);

    box->setAccessibleName(&p == &left ? "Left file pane" : "Right file pane");

    auto row = new QHBoxLayout;
    row->setSpacing(8);
    p.profile = new Theme::ComboBox;
    p.profile->setPlaceholderText("Select a connection…");
    QString role = &p == &left ? "left" : "right";
    p.profile->setObjectName(role + "Profiles");
    row->addWidget(p.profile, 1);
    p.connectButton = button("Connect", row, [this, &p] { browse(p); });
    layout->addLayout(row);

    auto pathrow = new QHBoxLayout;
    pathrow->setSpacing(6);
    p.upButton = toolButton("Parent folder", pathrow, [this, &p] {
        if (p.loadedPath.isEmpty())
            return;
        QString path = p.loadedPath;
        int pos = path.lastIndexOf('/');
        browse(p, pos <= 0 ? "/" : path.left(pos));
    });
    p.path = new QLineEdit;
    p.path->setPlaceholderText("Directory, e.g. /srv/downloads");
    pathrow->addWidget(p.path, 1);
    p.browseLocalButton =
        toolButton("Choose a folder when This computer is selected", pathrow, [this, &p] {
            if (p.profile->currentData().toString() != "__local__")
                return;
            auto path =
                QFileDialog::getExistingDirectory(this, "Choose local directory", p.path->text());
            if (!path.isEmpty())
                browse(p, path);
        });
    p.refreshButton = toolButton("Refresh directory", pathrow, [this, &p] { browse(p); });
    layout->addLayout(pathrow);

    p.tree = new FileList({"Name", "Size", "Modified"}, true);
    p.tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    auto filenames = new FilenameDelegate([this] { return middleEllipsis; }, p.tree);
    filenames->rename = [this, &p](const QString &oldName, const QString &newName) {
        if (p.ready())
            browse(p, p.loadedPath,
                   {"Renaming…", newName, [oldName, newName](Connection &c, const QString &path) {
                        c.renameEntry(path, oldName, newName);
                    }});
    };
    p.tree->setItemDelegateForColumn(0, filenames);
    p.tree->setIconSize(QSize(16, 16));
    p.tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(p.tree, &QWidget::customContextMenuRequested, this, [this, &p](const QPoint &point) {
        selectContextItem(p.tree, point);
        QMenu menu(this);
        directoryActions(menu, p, p.tree->itemAt(point) != nullptr);
        menu.exec(p.tree->viewport()->mapToGlobal(point));
    });
    p.tree->setSortingEnabled(true);
    p.tree->sortItems(0, Qt::AscendingOrder);
    for (int column : {1, 2})
        p.tree->headerItem()->setTextAlignment(column, Qt::AlignRight | Qt::AlignVCenter);
    layout->addWidget(p.tree);

    p.info = new QLabel("Disconnected");
    p.info->setObjectName("mutedInfo");
    p.info->setWordWrap(true);
    layout->addWidget(p.info);

    connect(p.path, &QLineEdit::returnPressed, this, [this, &p] { browse(p); });
    auto openFolder = [this, &p](QTreeWidgetItem *item) {
        if (!item || !p.ready())
            return;
        int index = item->data(0, Qt::UserRole).toInt();
        if (index >= 0 && index < p.entries.size() &&
            p.entries[index].type == SSH_FILEXFER_TYPE_DIRECTORY)
            browse(p, remoteJoin(p.loadedPath, p.entries[index].name));
    };
    connect(p.tree, &QTreeWidget::itemDoubleClicked, this, openFolder);
    auto shortcut = [this, &p](QKeySequence key, auto action) {
        auto binding = new QShortcut(key, p.tree);
        binding->setContext(Qt::WidgetShortcut);
        binding->setAutoRepeat(false);
        connect(binding, &QShortcut::activated, this, action);
    };
    shortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_N, [this, &p] { newFolder(p); });
    shortcut(Qt::Key_F2, [this, &p] { startRename(p); });
    shortcut(Qt::Key_Delete, [this, &p] { deleteSelection(p); });
    shortcut(Qt::CTRL | Qt::Key_I, [&p] { invertSelection(p.tree); });
    shortcut(Qt::Key_F5, [this, &p] {
        if (p.refreshButton->isEnabled())
            browse(p);
    });
    for (auto key : {Qt::Key_Return, Qt::Key_Enter})
        shortcut(key, [openFolder, &p] { openFolder(p.tree->currentItem()); });
    connect(p.profile, &QComboBox::currentIndexChanged, this, [this, &p] {
        if (p.profile->currentData() == "__manage__") {
            {
                QSignalBlocker blocker(p.profile);
                p.profile->setCurrentIndex(p.profileIndex);
            }
            manageConnections(p);
            return;
        }
        profileChanged(p);
        save();
    });
    return box;
}

void Window::showSettings() {
    QDialog dialog(this);
    dialog.setAttribute(Qt::WA_WindowPropagation);
    dialog.setObjectName("settingsDialog");
    dialog.setWindowTitle("Settings");
    dialog.setMinimumWidth(400);
    auto layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 18, 18, 16);
    layout->setSpacing(16);

    auto form = new QFormLayout;
    auto theme = new Theme::ComboBox;
    theme->setObjectName("themeSelector");
    Theme::populateSelector(theme, themeMode);
    form->addRow("&Theme", theme);
    layout->addLayout(form);

    auto folders = new QCheckBox("Show folders before files");
    folders->setObjectName("foldersFirst");
    folders->setChecked(foldersFirst);
    layout->addWidget(folders);

    auto filenames = new QCheckBox("Shorten long filenames in the middle");
    filenames->setObjectName("middleEllipsis");
    filenames->setChecked(middleEllipsis);
    auto preview = new QLabel;
    preview->setObjectName("filenamePreview");
    auto updatePreview = [preview](bool middle) {
        const auto metrics = preview->fontMetrics();
        const QString example = "Backup_Photos_Family_Holiday_2026.zip";
        preview->setText(metrics.elidedText(example, middle ? Qt::ElideMiddle : Qt::ElideRight,
                                            metrics.horizontalAdvance("Backup_Photos_2026.zip")));
    };
    connect(filenames, &QCheckBox::toggled, preview, updatePreview);
    updatePreview(middleEllipsis);
    layout->addWidget(filenames);

    // Preview the pending theme and filename preference together in a sample queue row.
    auto sample = new QFrame;
    sample->setObjectName("themePreview");
    auto exampleRow = new QHBoxLayout(sample);
    exampleRow->setContentsMargins(12, 10, 12, 10);
    auto fileIcon = new QLabel;
    auto status = new QLabel("Running");
    status->setObjectName("previewStatus");
    exampleRow->addWidget(fileIcon);
    exampleRow->addWidget(preview, 1);
    exampleRow->addWidget(status);
    auto previewTheme = [this, theme, fileIcon, folders, filenames] {
        const auto mode = Theme::modeFromString(theme->currentData().toString());
        if (displayedTheme != mode) {
            displayedTheme = mode;
            applyTheme();
        }
        theme->setChevronColor(appearance.textMuted);
        // Native check indicators draw from the widget palette even with a stylesheet.
        folders->setPalette(palette());
        filenames->setPalette(palette());
        fileIcon->setPixmap(Theme::icon(Theme::Icon::File, appearance.primary).pixmap(16, 16));
    };
    connect(theme, &QComboBox::currentIndexChanged, sample, previewTheme);
    previewTheme();
    layout->addWidget(sample);

    auto controls = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    controls->button(QDialogButtonBox::Save)->setProperty("variant", "primary");
    connect(controls, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(controls, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(controls);
    if (dialog.exec() != QDialog::Accepted) {
        setThemeMode(themeMode);
        return;
    }
    if (foldersFirst != folders->isChecked()) {
        foldersFirst = folders->isChecked();
        for (auto tree : {left.tree, right.tree})
            tree->sortItems(tree->sortColumn(), tree->header()->sortIndicatorOrder());
    }
    if (middleEllipsis != filenames->isChecked()) {
        middleEllipsis = filenames->isChecked();
        for (auto tree : {left.tree, right.tree, queue})
            tree->viewport()->update();
    }
    setThemeMode(displayedTheme, true);
}

void Window::setThemeMode(Theme::Mode mode, bool persist) {
    themeMode = mode;
    if (displayedTheme != mode) {
        displayedTheme = mode;
        applyTheme();
    }
    if (persist)
        save();
}

void Window::applyTheme() {
    if (applyingTheme)
        return;
    applyingTheme = true;
    appearance = Theme::colors(QApplication::palette(), displayedTheme);
    const auto &c = appearance;
    setWindowIcon(Theme::icon(Theme::Icon::App, c.accent, 32));
    if (logoLabel)
        logoLabel->setPixmap(Theme::icon(Theme::Icon::App, c.accent, 30).pixmap(30, 30));
    if (compareButton)
        compareButton->setIcon(Theme::icon(Theme::Icon::Compare, c.text, 15));
    if (sessionsButton)
        sessionsButton->setIcon(Theme::icon(Theme::Icon::Connections, c.text, 15));
    if (settingsButton)
        settingsButton->setIcon(Theme::icon(Theme::Icon::Settings, c.text, 18));
    if (queueAddButton)
        queueAddButton->setIcon(Theme::icon(Theme::Icon::QueueAdd, c.text, 15));
    if (startQueueButton)
        startQueueButton->setIcon(Theme::icon(Theme::Icon::Play, c.accentText, 14));
    if (removeButton)
        removeButton->setIcon(Theme::icon(Theme::Icon::Remove, c.text, 15));
    if (retryButton)
        retryButton->setIcon(Theme::icon(Theme::Icon::Retry, c.text, 15));
    if (cancelButton)
        cancelButton->setIcon(Theme::icon(Theme::Icon::Cancel, c.failed.fg, 15));
    if (clearButton)
        clearButton->setIcon(Theme::icon(Theme::Icon::Clear, c.textMuted, 15));
    QHash<int, QIcon> entryIcons;
    for (Pane *p : {&left, &right}) {
        if (auto *combo = dynamic_cast<Theme::ComboBox *>(p->profile))
            combo->setChevronColor(c.textMuted);
        if (p->connectButton)
            p->connectButton->setIcon(Theme::icon(Theme::Icon::Connect, c.accent, 15));
        if (p->upButton)
            p->upButton->setIcon(Theme::icon(Theme::Icon::Up, c.text, 15));
        if (p->browseLocalButton)
            p->browseLocalButton->setIcon(Theme::icon(Theme::Icon::Browse, c.text, 15));
        if (p->refreshButton)
            p->refreshButton->setIcon(Theme::icon(Theme::Icon::Refresh, c.text, 15));
        for (int row = 0; row < p->tree->topLevelItemCount(); ++row) {
            auto item = p->tree->topLevelItem(row);
            int entryIdx = item->data(0, Qt::UserRole).toInt();
            if (entryIdx >= 0 && entryIdx < p->entries.size()) {
                int type = p->entries[entryIdx].type;
                if (!entryIcons.contains(type))
                    entryIcons.insert(type, Theme::entryIcon(type, c));
                item->setIcon(0, entryIcons.value(type));
            }
            if (comparisonActive && item->data(0, Qt::BackgroundRole).isValid()) {
                for (int column = 0; column < p->tree->columnCount(); ++column) {
                    item->setBackground(column, c.compareBg);
                    item->setForeground(column, c.compareText);
                }
            }
        }
    }
    Theme::apply(this, c);
    if (queue)
        queue->viewport()->update();
    applyingTheme = false;
}

void Window::changeEvent(QEvent *event) {
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange)
        applyTheme();
}
void Window::profileChanged(Pane &p) {
    clearDirectoryComparison();
    p.refreshPending = false;
    ++p.generation;
    p.loadedProfile.clear();
    p.loadedPath.clear();
    p.entries.clear();
    p.tree->clear();
    p.info->setText("Disconnected");
    p.profileIndex = p.profile->currentIndex();
    // Refresh the stylesheet's placeholder colour when the selection changes.
    p.profile->style()->unpolish(p.profile);
    p.profile->style()->polish(p.profile);
    const bool selected = p.profileIndex >= 0;
    const bool local = p.profile->currentData() == "__local__";
    p.browseLocalButton->setEnabled(local);
    p.connectButton->setVisible(!local);
    p.connectButton->setEnabled(selected);
    p.refreshButton->setEnabled(selected);
    p.upButton->setEnabled(selected);
    p.path->setEnabled(selected);
    p.path->setText(selected ? selectedProfile(p).path : QString{});
    if (local) {
        // Let startup and session restoration supply their folder before browsing.
        QTimer::singleShot(0, this, [this, &p, generation = p.generation] {
            if (p.generation == generation && !p.busy && p.loadedPath.isEmpty())
                browse(p);
        });
    }
}
void Window::refreshProfiles(Pane *target, const QString &selectedId, const QString &changedId) {
    for (Pane *p : {&left, &right}) {
        QString prior = p->profile->currentData().toString();
        {
            QSignalBlocker blocker(p->profile);
            p->profile->clear();
            p->profile->addItem("This computer · local folders", QString("__local__"));
            for (const Profile &profile : profiles)
                p->profile->addItem(profile.name + " · " + profile.user + "@" + profile.host,
                                    profile.id);
            p->profile->insertSeparator(p->profile->count());
            p->profile->addItem("Manage connections…", QString("__manage__"));
            const QString id = p == target ? selectedId : prior;
            p->profileIndex = id.isEmpty() ? -1 : p->profile->findData(id);
            p->profile->setCurrentIndex(p->profileIndex);
        }
        if (p->profile->currentData().toString() != prior ||
            (!changedId.isEmpty() && prior == changedId))
            profileChanged(*p);
    }
}
Profile Window::selectedProfile(const Pane &p) {
    QString id = p.profile->currentData().toString();
    if (id == "__local__")
        return Profile::thisComputer();
    for (const Profile &profile : profiles)
        if (profile.id == id)
            return profile;
    throw std::runtime_error("Add and select a connection first.");
}
Profile Window::credentials(Profile p) {
    if (p.local)
        return p;
    for (const Profile &saved : profiles)
        if (saved.id == p.id) {
            p.secret = saved.secret;
            p.remember = saved.remember;
            p.password = saved.password;
            p.key = saved.key;
            break;
        }
    if (p.secret.isEmpty() && p.remember)
        p.secret = loadSecret(p.id);
    return p;
}
void Window::manageConnections(Pane &origin) {
    QDialog dialog(this);
    dialog.setAttribute(Qt::WA_WindowPropagation);
    dialog.setObjectName("connectionsDialog");
    dialog.setWindowTitle("Connections");
    dialog.resize(620, 380);
    auto layout = new QVBoxLayout(&dialog);
    auto notice = new QLabel("Create or edit saved connections, then choose where to use them. "
                             "Editing updates the saved connection in every pane using it.");
    notice->setWordWrap(true);
    layout->addWidget(notice);
    auto list = new QListWidget;
    list->setObjectName("savedConnections");
    list->setUniformItemSizes(true);
    layout->addWidget(list);
    auto actions = new QHBoxLayout;
    auto reload = [this, list](const QString &selected) {
        list->clear();
        for (const auto &profile : profiles) {
            auto item =
                new QListWidgetItem(profile.name + " · " + profile.user + "@" + profile.host, list);
            item->setData(Qt::UserRole, profile.id);
            if (profile.id == selected)
                list->setCurrentItem(item);
        }
        if (!list->currentItem() && list->count())
            list->setCurrentRow(0);
    };
    button("New…", actions, [this, list, reload] {
        QString prior =
            list->currentItem() ? list->currentItem()->data(Qt::UserRole).toString() : QString{};
        int count = profiles.size();
        editProfile();
        reload(profiles.size() > count ? profiles.back().id : prior);
    })->setObjectName("newConnection");
    auto edit = button("Edit…", actions, [this, list, reload] {
        if (!list->currentItem())
            return;
        QString id = list->currentItem()->data(Qt::UserRole).toString();
        editProfile(id);
        reload(id);
    });
    edit->setObjectName("editConnection");
    actions->addStretch();
    auto assign = [list](Pane &pane) {
        if (list->currentItem())
            pane.profile->setCurrentIndex(
                pane.profile->findData(list->currentItem()->data(Qt::UserRole)));
    };
    auto useLeft = button("Use on left", actions, [this, assign] { assign(left); });
    useLeft->setObjectName("useConnectionLeft");
    auto useRight = button("Use on right", actions, [this, assign] { assign(right); });
    useRight->setObjectName("useConnectionRight");
    auto update = [list, edit, useLeft, useRight] {
        bool selected = list->currentItem() != nullptr;
        edit->setEnabled(selected);
        useLeft->setEnabled(selected);
        useRight->setEnabled(selected);
    };
    connect(list, &QListWidget::itemSelectionChanged, &dialog, update);
    connect(list, &QListWidget::itemDoubleClicked, &dialog,
            [edit](QListWidgetItem *) { edit->click(); });
    layout->addLayout(actions);
    auto controls = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(controls, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(controls);
    // Apply the theme's item padding before the initial selection lays out the rows.
    list->ensurePolished();
    reload(origin.profile->currentData().toString());
    update();
    dialog.exec();
}
void Window::manageSessions() {
    QDialog dialog(this);
    dialog.setAttribute(Qt::WA_WindowPropagation);
    dialog.setWindowTitle("Sessions");
    dialog.setObjectName("sessionsDialog");
    dialog.resize(620, 390);
    auto layout = new QVBoxLayout(&dialog);
    auto notice =
        new QLabel("Open a saved pair of folders. Transfers already in the queue stay unchanged.");
    notice->setWordWrap(true);
    layout->addWidget(notice);
    auto list = new QListWidget;
    list->setObjectName("savedSessions");
    layout->addWidget(list, 1);
    auto preview = new QLabel;
    preview->setTextFormat(Qt::PlainText);
    preview->setWordWrap(true);
    preview->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(preview);

    auto saveRow = new QHBoxLayout;
    auto name = new QLineEdit;
    name->setObjectName("sessionName");
    name->setPlaceholderText("Name for the current pair");
    saveRow->addWidget(name);
    auto store = button("Save current", saveRow, [this, list, name, &dialog] {
        QString key = name->text().trimmed();
        if (key.isEmpty() || !left.ready() || !right.ready())
            return;
        if (sessions.contains(key) &&
            QMessageBox::question(
                &dialog, "Replace session", "Replace the saved folders for this session?",
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        sessions[key] = QJsonObject{{"left_profile", left.loadedProfile},
                                    {"left_path", left.loadedPath},
                                    {"right_profile", right.loadedProfile},
                                    {"right_path", right.loadedPath}};
        save();
        name->clear();
        list->clear();
        list->addItems(sessions.keys());
        list->setCurrentRow(sessions.keys().indexOf(key));
    });
    store->setObjectName("saveSession");
    layout->addLayout(saveRow);
    auto actions = new QHBoxLayout;
    auto remove = button("Delete session", actions, [this, list, &dialog] {
        if (!list->currentItem())
            return;
        const QString key = list->currentItem()->text();
        if (QMessageBox::question(
                &dialog, "Delete session", "Delete this saved pair? Both connections will be kept.",
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
            sessions.remove(key);
            delete list->takeItem(list->currentRow());
            save();
        }
    });
    remove->setObjectName("deleteSession");
    actions->addStretch();
    button("Close", actions, [&dialog] { dialog.reject(); });
    auto open = button("Open session", actions, [&dialog] { dialog.accept(); });
    open->setObjectName("openSession");
    open->setProperty("variant", "primary");
    layout->addLayout(actions);

    auto update = [this, list, preview, open, remove, store, name] {
        auto item = list->currentItem();
        remove->setEnabled(item);
        open->setEnabled(item && !left.busy && !right.busy);
        bool ready = left.ready() && right.ready();
        name->setEnabled(ready);
        name->setPlaceholderText(ready ? "Name for the current pair"
                                       : "Open both folders to save a session");
        store->setEnabled(ready && !name->text().trimmed().isEmpty());
        if (!item) {
            preview->setText("No saved sessions yet.");
            return;
        }
        auto session = sessions.value(item->text()).toObject();
        QStringList lines;
        for (const QString &side : {QString("left"), QString("right")}) {
            QString id = session[side + "_profile"].toString();
            QString path = session[side + "_path"].toString();
            int index = left.profile->findData(id);
            bool available = index >= 0 && !id.isEmpty() && id != "__manage__" && !path.isEmpty();
            if (!available)
                open->setEnabled(false);
            lines << (side == "left" ? "Left   " : "Right   ") +
                         (available ? left.profile->itemText(index)
                                    : QString("Missing connection")) +
                         "   " + path;
        }
        preview->setText(lines.join('\n'));
    };
    connect(list, &QListWidget::currentRowChanged, &dialog, update);
    connect(name, &QLineEdit::textChanged, &dialog, update);
    for (auto control : dialog.findChildren<QPushButton *>())
        control->setAutoDefault(false);
    connect(name, &QLineEdit::returnPressed, store, &QPushButton::click);
    connect(list, &QListWidget::itemActivated, open, &QPushButton::click);
    list->addItems(sessions.keys());
    list->setCurrentRow(0);
    update();
    if (dialog.exec() == QDialog::Accepted && list->currentItem())
        restoreSession(sessions.value(list->currentItem()->text()).toObject());
}

void Window::restoreSession(const QJsonObject &session) {
    if (left.busy || right.busy) {
        statusBar()->showMessage("Wait for browsing to finish before opening a session.");
        return;
    }
    int leftIndex = left.profile->findData(session["left_profile"].toString());
    int rightIndex = right.profile->findData(session["right_profile"].toString());
    if (leftIndex < 0 || rightIndex < 0 || session["left_profile"] == "__manage__" ||
        session["right_profile"] == "__manage__" || session["left_path"].toString().isEmpty() ||
        session["right_path"].toString().isEmpty())
        return;
    for (Pane *pane : {&left, &right}) {
        QSignalBlocker blocker(pane->profile);
        pane->profile->setCurrentIndex(pane == &left ? leftIndex : rightIndex);
        profileChanged(*pane);
        pane->path->setText(session[pane == &left ? "left_path" : "right_path"].toString());
    }
    save();
    browse(left);
    browse(right);
}

void Window::editProfile(const QString &id) {
    Profile p;
    p.id = uid();
    bool existing = false;
    for (const Profile &profile : profiles)
        if (profile.id == id) {
            p = profile;
            existing = true;
        }
    try {
        if (existing)
            p = credentials(p);
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Keyring", e.what());
    }
    QDialog dialog(this);
    dialog.setAttribute(Qt::WA_WindowPropagation);
    dialog.setWindowTitle(existing ? "Edit saved connection" : "New saved connection");
    dialog.setMinimumWidth(540);
    auto layout = new QVBoxLayout(&dialog);
    auto fields = new QWidget;
    auto form = new QFormLayout(fields);
    form->setContentsMargins(0, 0, 0, 0);
    auto name = new QLineEdit(p.name);
    name->setObjectName("connectionName");
    auto host = new QLineEdit(p.host);
    host->setObjectName("connectionHost");
    auto user = new QLineEdit(p.user);
    user->setObjectName("connectionUser");
    auto port = new QSpinBox;
    port->setObjectName("connectionPort");
    port->setRange(1, 65535);
    port->setValue(p.port);
    auto path = new QLineEdit(p.path);
    auto auth = new Theme::ComboBox;
    auth->setChevronColor(appearance.textMuted);
    auth->addItems({"Password", "SSH key / agent"});
    auth->setCurrentIndex(p.password ? 0 : 1);
    auto key = new QLineEdit(p.key);
    key->setPlaceholderText("Private key file (required for source key authentication)");
    auto keyrow = new QHBoxLayout;
    keyrow->addWidget(key);
    button("Browse…", keyrow, [this, key] {
        auto file = QFileDialog::getOpenFileName(this, "Select private SSH key",
                                                 QDir::homePath() + "/.ssh");
        if (!file.isEmpty())
            key->setText(file);
    });
    auto secret = new QLineEdit(p.secret);
    secret->setObjectName("connectionSecret");
    secret->setEchoMode(QLineEdit::Password);
    secret->setPlaceholderText("Password or private-key passphrase");
    auto remember = new QCheckBox("Remember secret in the desktop keyring");
    remember->setPalette(palette());
    remember->setObjectName("rememberSecret");
    remember->setChecked(true);
    form->addRow("Name", name);
    form->addRow("Host", host);
    form->addRow("SSH port", port);
    form->addRow("Username", user);
    form->addRow("Initial directory", path);
    form->addRow("Authentication", auth);
    form->addRow("Private key", keyrow);
    form->addRow("Secret", secret);
    layout->addWidget(fields);
    layout->addWidget(remember);
    auto explanation =
        new QLabel("Connection settings are saved locally. For direct downloads, the source secret "
                   "or selected key is sent over SSH to the destination worker. Passwords stay in "
                   "memory; temporary key files are removed when the job finishes. An SSH agent "
                   "can authenticate the destination connection.");
    explanation->setWordWrap(true);
    layout->addWidget(explanation);
    auto result = new QLabel;
    result->setObjectName("connectionTestResult");
    result->setTextFormat(Qt::PlainText);
    result->setWordWrap(true);
    result->setTextInteractionFlags(Qt::TextSelectableByMouse);
    result->hide();
    layout->addWidget(result);
    for (auto field : {host, user, key, secret})
        connect(field, &QLineEdit::textChanged, result, &QLabel::hide);
    connect(port, &QSpinBox::valueChanged, result, &QLabel::hide);
    connect(auth, &QComboBox::currentIndexChanged, result, &QLabel::hide);

    auto controls = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    auto actions = new QHBoxLayout;
    auto test = new QPushButton("Test");
    test->setObjectName("testConnection");
    test->setAutoDefault(false);
    test->setToolTip("Connect to SFTP and disconnect without saving the connection.");
    actions->addWidget(test);
    actions->addStretch();
    actions->addWidget(controls);
    layout->addLayout(actions);
    connect(controls, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto details = [&] {
        Profile draft;
        draft.id = p.id;
        draft.name = name->text().trimmed();
        draft.host = host->text().trimmed();
        draft.user = user->text().trimmed();
        draft.port = port->value();
        draft.path = path->text().isEmpty() ? "." : path->text();
        draft.key = key->text();
        draft.password = auth->currentIndex() == 0;
        draft.secret = secret->text();
        draft.remember = remember->isChecked() && !draft.secret.isEmpty();
        return draft;
    };
    auto validServer = [](const Profile &draft) {
        return QRegularExpression("^[A-Za-z0-9_][A-Za-z0-9_.:-]*$").match(draft.host).hasMatch() &&
               QRegularExpression("^[A-Za-z0-9_][A-Za-z0-9_.@-]*$").match(draft.user).hasMatch();
    };
    auto saveButton = controls->button(QDialogButtonBox::Save);
    connect(test, &QPushButton::clicked, &dialog, [&] {
        const Profile draft = details();
        result->show();
        if (!validServer(draft)) {
            result->setText("Enter a hostname or IP address and a username.");
            return;
        }
        fields->setEnabled(false);
        test->setEnabled(false);
        saveButton->setEnabled(false);
        result->setText("Testing connection…");
        task(
            "Testing connection…",
            [draft, verify = trust(&dialog)] {
                Connection connection(draft, verify);
                return QJsonObject{};
            },
            [guard = QPointer(&dialog), fields, test, saveButton, result](const QJsonObject &,
                                                                          const QString &error) {
                if (!guard)
                    return;
                fields->setEnabled(true);
                test->setEnabled(true);
                saveButton->setEnabled(true);
                result->setText(error.isEmpty() ? "SFTP connection successful. Disconnected."
                                                : "Connection failed: " + error);
            });
    });
    connect(controls, &QDialogButtonBox::accepted, &dialog, [&] {
        const Profile draft = details();
        if (draft.name.isEmpty() || !validServer(draft)) {
            QMessageBox::warning(&dialog, "Connection details",
                                 "Enter a name, hostname or IP address, and username.");
            return;
        }
        try {
            if (draft.remember)
                saveSecret(p.id, draft.secret);
            else if (p.remember)
                saveSecret(p.id, {});
        } catch (const std::exception &e) {
            QMessageBox::warning(
                &dialog, "Cannot save credential",
                QString::fromUtf8(e.what()) +
                    "\n\nYou can uncheck Remember to keep the secret only for this session.");
            return;
        }
        p = draft;
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted)
        return;
    bool replaced = false;
    for (Profile &profile : profiles)
        if (profile.id == p.id) {
            profile = p;
            replaced = true;
        }
    if (!replaced)
        profiles.append(p);
    refreshProfiles(nullptr, {}, replaced ? p.id : QString{});
    save();
}
Trust Window::trust(QWidget *parent) {
    return [this, prompt = QPointer<QWidget>(parent ? parent : this)](const QString &host,
                                                                      const QString &fingerprint) {
        bool accepted = false;
        QMetaObject::invokeMethod(
            this,
            [&] {
                if (!prompt)
                    return;
                accepted =
                    QMessageBox::question(
                        prompt, "Verify SSH host key",
                        "First connection to " + host + "\n\nSHA256 fingerprint:\n" + fingerprint +
                            "\n\nCompare this with the server's host key. Trust and save this key?",
                        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
            },
            Qt::BlockingQueuedConnection);
        return accepted;
    };
}
void Window::task(const QString &label, std::function<QJsonObject()> work,
                  std::function<void(const QJsonObject &, const QString &)> done) {
    ++tasks;
    statusBar()->showMessage(label);
    auto watcher = new QFutureWatcher<QJsonObject>(this);
    connect(watcher, &QFutureWatcher<QJsonObject>::finished, this, [this, watcher, done] {
        auto result = watcher->result();
        --tasks;
        watcher->deleteLater();
        QString error = result.take("__error").toString();
        done(result, error);
        if (tasks == 0)
            statusBar()->showMessage(error.isEmpty() ? "Ready" : error, 10000);
    });
    watcher->setFuture(QtConcurrent::run([work] {
        try {
            return work();
        } catch (const std::exception &e) {
            return QJsonObject{{"__error", QString::fromUtf8(e.what())}};
        }
    }));
}
void Window::browse(Pane &p, const QString &requested, const DirectoryChange &change) {
    if (p.busy)
        return;
    try {
        Profile profile = credentials(selectedProfile(p));
        QString path = requested.isEmpty() ? p.path->text() : requested;
        auto verify = trust();
        clearDirectoryComparison();
        p.busy = true;
        sessionsButton->setEnabled(false);
        p.info->setText(change.apply    ? change.label
                        : profile.local ? "Reading folder…"
                                        : "Connecting and reading directory…");
        int generation = p.generation;
        task(
            change.apply ? change.label : "Reading " + profile.name + "…",
            [profile, path, verify, change] {
                Connection connection(profile, verify);
                QString canonical = connection.canonical(path.isEmpty() ? "." : path);
                if (change.apply) {
                    if (canonical != path)
                        throw std::runtime_error(
                            "The folder has changed. Refresh before trying again.");
                    change.apply(connection, canonical);
                }
                QJsonArray entries;
                for (const Entry &entry : connection.list(canonical))
                    entries.append(QJsonObject{{"name", entry.name},
                                               {"size", double(entry.size)},
                                               {"mtime", double(entry.mtime)},
                                               {"type", entry.type}});
                return QJsonObject{{"path", canonical}, {"entries", entries}};
            },
            [this, &p, profile, generation, change](const QJsonObject &result,
                                                    const QString &error) {
                p.busy = false;
                sessionsButton->setEnabled(!left.busy && !right.busy);
                if (change.apply) {
                    auto &other = otherPane(p);
                    if (other.ready() && other.loadedProfile == profile.id &&
                        other.loadedPath == p.loadedPath)
                        browse(other);
                }
                if (generation != p.generation) {
                    if (p.profile->currentData() == "__local__")
                        browse(p);
                    refreshDestinationIfReady();
                    return;
                }
                if (!error.isEmpty()) {
                    p.info->setText(error);
                    if (change.apply) {
                        // A multi-item deletion may already have removed some entries.
                        if (p.ready())
                            browse(p);
                        QMessageBox warning(QMessageBox::Warning, "File operation failed", error,
                                            QMessageBox::Ok, this);
                        warning.setTextFormat(Qt::PlainText);
                        warning.exec();
                    }
                    refreshDestinationIfReady();
                    return;
                }
                p.loadedProfile = profile.id;
                p.loadedPath = result["path"].toString();
                p.path->setText(p.loadedPath);
                QVector<Entry> entries;
                for (auto value : result["entries"].toArray()) {
                    auto e = value.toObject();
                    Entry entry{e["name"].toString(), quint64(e["size"].toDouble()),
                                quint32(e["mtime"].toDouble()), e["type"].toInt()};
                    entries.append(entry);
                }
                displayDirectory(p, entries);
                if (!change.selectName.isEmpty()) {
                    const auto matches = p.tree->findItems(change.selectName, Qt::MatchExactly);
                    if (!matches.isEmpty()) {
                        p.tree->setCurrentItem(matches.first());
                        p.tree->scrollToItem(matches.first());
                    }
                }
                if (profile.local)
                    save();
                refreshDestinationIfReady();
            });
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Connection", e.what());
    }
}
void Window::displayDirectory(Pane &p, const QVector<Entry> &entries) {
    p.entries = entries;
    p.tree->clearSelection();
    renderDirectory(p);
}
void Window::renderDirectory(Pane &p) {
    clearDirectoryComparison();
    QSet<int> selected;
    for (auto item : p.tree->selectedItems())
        selected.insert(item->data(0, Qt::UserRole).toInt());
    int column = p.tree->header()->sortIndicatorSection();
    auto order = p.tree->header()->sortIndicatorOrder();
    p.tree->setSortingEnabled(false);
    p.tree->clear();
    const auto &c = appearance;
    for (int index = 0; index < p.entries.size(); ++index) {
        const Entry &entry = p.entries[index];
        if (!p.showHidden && entry.name.startsWith('.'))
            continue;
        auto item =
            new DirectoryItem(p.tree, entry.type == SSH_FILEXFER_TYPE_DIRECTORY, foldersFirst);
        item->setFlags(item->flags() | Qt::ItemIsEditable);
        item->setData(0, Qt::UserRole + 1, entry.type == SSH_FILEXFER_TYPE_DIRECTORY);
        item->setSelected(selected.contains(index));
        item->setText(0, entry.name);
        item->setText(1, entry.type == SSH_FILEXFER_TYPE_DIRECTORY ? "Folder" : bytes(entry.size));
        item->setText(2, QDateTime::fromSecsSinceEpoch(entry.mtime).toString("yyyy-MM-dd HH:mm"));
        for (int column : {1, 2})
            item->setTextAlignment(column, Qt::AlignRight | Qt::AlignVCenter);
        item->setData(0, Qt::UserRole, index);
        item->setData(1, Qt::UserRole,
                      QVariant::fromValue<qulonglong>(
                          entry.type == SSH_FILEXFER_TYPE_DIRECTORY ? 0 : entry.size));
        item->setData(2, Qt::UserRole, QVariant::fromValue<qulonglong>(entry.mtime));
        item->setIcon(0, Theme::entryIcon(entry.type, c));
        item->setToolTip(0, entry.type == SSH_FILEXFER_TYPE_SYMLINK
                                ? entry.name + "\nSymbolic link — excluded from transfers"
                                : entry.name);
    }
    p.tree->setSortingEnabled(true);
    p.tree->sortItems(column, order);
    p.tree->fitColumns();
    if (!p.loadedProfile.isEmpty() && p.ready()) {
        const auto profile = selectedProfile(p);
        p.info->setText(
            QString::number(p.tree->topLevelItemCount()) + " items · " +
            (profile.local ? QString("This computer") : profile.user + "@" + profile.host));
    }
}
void Window::clearDirectoryComparison() {
    if (!comparisonActive)
        return;
    for (Pane *pane : {&left, &right}) {
        for (int row = 0; row < pane->tree->topLevelItemCount(); ++row) {
            auto item = pane->tree->topLevelItem(row);
            for (int column = 0; column < pane->tree->columnCount(); ++column) {
                item->setData(column, Qt::BackgroundRole, QVariant{});
                item->setData(column, Qt::ForegroundRole, QVariant{});
            }
        }
    }
    comparisonActive = false;
    statusBar()->showMessage("Comparison cleared — click Compare after opening both directories.");
}
void Window::compareDirectories() {
    clearDirectoryComparison();
    if (left.busy || right.busy || left.loadedPath.isEmpty() || right.loadedPath.isEmpty()) {
        statusBar()->showMessage(
            "Open both directories and wait for browsing to finish before comparing.");
        return;
    }
    auto names = [](const Pane &pane) {
        QSet<QString> result;
        for (int row = 0; row < pane.tree->topLevelItemCount(); ++row)
            result.insert(pane.tree->topLevelItem(row)->text(0));
        return result;
    };
    const auto leftNames = names(left), rightNames = names(right);
    const auto &c = appearance;
    auto highlight = [&c](Pane &pane, const QSet<QString> &other) {
        int missing = 0;
        for (int row = 0; row < pane.tree->topLevelItemCount(); ++row) {
            auto item = pane.tree->topLevelItem(row);
            if (other.contains(item->text(0)))
                continue;
            ++missing;
            for (int column = 0; column < pane.tree->columnCount(); ++column) {
                item->setBackground(column, c.compareBg);
                item->setForeground(column, c.compareText);
            }
        }
        return missing;
    };
    int leftOnly = highlight(left, rightNames);
    int rightOnly = highlight(right, leftNames);
    comparisonActive = true;
    statusBar()->showMessage(
        QString("Name comparison: %1 left-only, %2 right-only (highlighted). "
                "Case-sensitive names only; folder contents, types, sizes and dates ignored.")
            .arg(leftOnly)
            .arg(rightOnly));
}
void Window::newFolder(Pane &pane) {
    if (!pane.ready())
        return;
    const auto generation = pane.generation;
    const auto path = pane.loadedPath;
    bool accepted = false;
    const auto name =
        QInputDialog::getText(this, "New folder", "Folder name", QLineEdit::Normal, {}, &accepted);
    if (!accepted || !pane.ready() || generation != pane.generation || path != pane.loadedPath)
        return;
    browse(pane, path, {"Creating folder…", name, [name](Connection &c, const QString &directory) {
                            c.createFolder(directory, name);
                        }});
}

void Window::startRename(Pane &pane) {
    const auto selected = pane.tree->selectedItems();
    if (!pane.ready() || selected.size() != 1)
        return;
    pane.tree->setCurrentItem(selected.first(), 0);
    pane.tree->editItem(selected.first(), 0);
}

void Window::deleteSelection(Pane &pane) {
    if (!pane.ready())
        return;
    const auto generation = pane.generation;
    const auto path = pane.loadedPath;
    QVector<Entry> entries;
    bool hasFolders = false;
    for (auto item : pane.tree->selectedItems()) {
        const auto &entry = pane.entries.at(item->data(0, Qt::UserRole).toInt());
        entries.append(entry);
        hasFolders |= entry.type == SSH_FILEXFER_TYPE_DIRECTORY;
    }
    if (entries.isEmpty())
        return;

    QDialog dialog(this);
    dialog.setAttribute(Qt::WA_WindowPropagation);
    dialog.setObjectName("confirmDelete");
    dialog.setWindowTitle("Confirm deletion");
    dialog.setMinimumWidth(420);
    auto layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 18, 18, 16);
    layout->setSpacing(12);
    auto question = new QLabel(
        entries.size() == 1 ? "Permanently delete this item?"
                            : QString("Permanently delete these %1 items?").arg(entries.size()));
    question->setObjectName("deleteQuestion");
    layout->addWidget(question);
    auto location = new QLabel;
    location->setTextFormat(Qt::PlainText);
    location->setWordWrap(true);
    location->setText(pane.profile->currentText() + "\n" + path);
    layout->addWidget(location);
    auto items = new QListWidget;
    items->setSelectionMode(QAbstractItemView::NoSelection);
    items->setMaximumHeight(
        qMin(200, int(entries.size()) * (items->fontMetrics().height() + 12) + 4));
    for (const auto &entry : entries) {
        auto item =
            new QListWidgetItem(Theme::entryIcon(entry.type, appearance), entry.name, items);
        item->setToolTip(entry.name.toHtmlEscaped());
    }
    layout->addWidget(items);
    auto warning = new QLabel(
        hasFolders
            ? "All folder contents, including hidden files, will be deleted. This cannot be undone."
            : "This cannot be undone.");
    warning->setWordWrap(true);
    layout->addWidget(warning);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    auto remove = buttons->addButton("Delete", QDialogButtonBox::DestructiveRole);
    remove->setObjectName("confirmDeleteButton");
    remove->setProperty("variant", "danger");
    remove->setAutoDefault(false);
    auto cancel = buttons->button(QDialogButtonBox::Cancel);
    cancel->setDefault(true);
    cancel->setFocus();
    connect(remove, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || !pane.ready() || generation != pane.generation ||
        path != pane.loadedPath)
        return;
    browse(pane, path, {"Deleting…", {}, [entries](Connection &c, const QString &directory) {
                            c.deleteEntries(directory, entries);
                        }});
}

void Window::directoryActions(QMenu &menu, Pane &pane, bool onItem) {
    const int selected = onItem ? pane.tree->selectedItems().size() : 0;
    const bool ready = pane.ready();
    if (selected) {
        auto enqueue = menu.addAction("Queue selected", this, [this, &pane] { addToQueue(pane); });
        enqueue->setObjectName("contextQueue");
        enqueue->setEnabled(ready && otherPane(pane).ready());
        if (!queuedSourceItems(pane).isEmpty()) {
            auto dequeue = menu.addAction("Dequeue selected", this,
                                          [this, &pane] { dequeueSourceSelection(pane); });
            dequeue->setObjectName("contextDequeueSource");
            dequeue->setToolTip("Remove matching entries from the queue without deleting files.");
        }
        menu.addSeparator();
    }
    auto create = menu.addAction("New folder…", this, [this, &pane] { newFolder(pane); });
    create->setShortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_N);
    create->setEnabled(ready);
    if (selected == 1) {
        auto rename = menu.addAction("Rename", this, [this, &pane] { startRename(pane); });
        rename->setShortcut(Qt::Key_F2);
        rename->setEnabled(ready);
    }
    if (selected) {
        auto remove = menu.addAction("Delete…", this, [this, &pane] { deleteSelection(pane); });
        remove->setShortcut(Qt::Key_Delete);
        remove->setEnabled(ready);
    }
    menu.addSeparator();
    auto select = menu.addAction("Select all", pane.tree, &QTreeWidget::selectAll);
    select->setShortcut(QKeySequence::SelectAll);
    select->setEnabled(pane.tree->topLevelItemCount() > 0);
    auto invert = menu.addAction("Invert selection", this, [&pane] { invertSelection(pane.tree); });
    invert->setShortcut(Qt::CTRL | Qt::Key_I);
    invert->setEnabled(pane.tree->topLevelItemCount() > 0);
    menu.addSeparator();
    auto hidden = menu.addAction("Show hidden files");
    hidden->setObjectName("contextShowHidden");
    hidden->setCheckable(true);
    hidden->setChecked(pane.showHidden);
    connect(hidden, &QAction::triggered, this, [this, &pane](bool checked) {
        pane.showHidden = checked;
        renderDirectory(pane);
        save();
    });
}
QList<QTreeWidgetItem *> Window::queuedSourceItems(const Pane &source) const {
    QList<QTreeWidgetItem *> result;
    if (!source.ready())
        return result;
    QVector<QPair<QString, bool>> paths;
    for (auto item : source.tree->selectedItems()) {
        int index = item->data(0, Qt::UserRole).toInt();
        if (index >= 0 && index < source.entries.size())
            paths.append({remoteJoin(source.loadedPath, source.entries[index].name),
                          source.entries[index].type == SSH_FILEXFER_TYPE_DIRECTORY});
    }
    QHash<QString, QJsonObject> batches;
    for (auto value : jobs) {
        auto job = value.toObject();
        if (job["source_profile"].toObject()["id"].toString() == source.loadedProfile)
            batches.insert(job["id"].toString(), job);
    }
    for (int row = 0; row < queue->topLevelItemCount(); ++row) {
        auto item = queue->topLevelItem(row);
        auto job = batches.value(item->data(0, Qt::UserRole).toString());
        if (job.isEmpty())
            continue;
        auto files = job["files"].toArray();
        int index = item->data(0, Qt::UserRole + 1).toInt();
        QStringList candidates;
        if (index >= 0 && index < files.size())
            candidates.append(files[index].toObject()["source"].toString());
        else if (files.isEmpty() && !job["source_directory"].toString().isEmpty())
            for (auto directory : job["directories"].toArray())
                candidates.append(
                    remoteJoin(job["source_directory"].toString(), directory.toString()));
        bool matches = false;
        for (const auto &path : paths)
            for (const auto &candidate : candidates)
                if (candidate == path.first ||
                    (path.second && candidate.startsWith(path.first + '/')))
                    matches = true;
        if (matches)
            result.append(item);
    }
    return result;
}
void Window::dequeueSourceSelection(Pane &source) {
    auto matching = queuedSourceItems(source);
    if (matching.isEmpty())
        return;
    queue->clearSelection();
    for (auto item : matching)
        item->setSelected(true);
    removeSelected();
}
void Window::queueActions(QMenu &menu) {
    bool selected = !queue->selectedItems().isEmpty();
    auto start = menu.addAction("Start queue", this, [this] { startQueue(); });
    start->setEnabled(!jobs.isEmpty() && !dispatching);
    auto dequeue = menu.addAction("Dequeue selected", this, [this] { removeSelected(); });
    dequeue->setObjectName("contextDequeue");
    dequeue->setEnabled(selected);
    dequeue->setToolTip("Remove or skip selected entries without deleting transferred files");
    menu.addAction("Retry / resume selected", this, [this] { retrySelected(); })
        ->setEnabled(selected);
    menu.addAction("Cancel selected batch(es)", this, [this] { cancelSelected(); })
        ->setEnabled(selected);
    menu.addSeparator();
    menu.addAction("Transfer details…", this, [this] { showTransferDetails(); })
        ->setEnabled(selected);
    auto copy = menu.addAction("Copy destination path(s)", this, [this] {
        QStringList paths;
        for (auto item : queue->selectedItems()) {
            int index = jobIndex(item->data(0, Qt::UserRole).toString());
            if (index < 0)
                continue;
            auto job = jobs[index].toObject();
            auto files = job["files"].toArray();
            int file = item->data(0, Qt::UserRole + 1).toInt();
            paths.append(file >= 0 && file < files.size()
                             ? remoteJoin(job["destination"].toString(),
                                          files[file].toObject()["relative"].toString())
                             : job["destination"].toString());
        }
        if (!paths.isEmpty())
            QApplication::clipboard()->setText(paths.join('\n'));
    });
    copy->setObjectName("contextCopyDestinations");
    copy->setEnabled(selected);
    menu.addSeparator();
    menu.addAction("Select all", queue, &QTreeWidget::selectAll)
        ->setEnabled(queue->topLevelItemCount() > 0);
    menu.addAction("Clear finished", this, [this] { clearFinished(); })
        ->setEnabled(!jobs.isEmpty());
}
void Window::showTransferDetails() {
    auto selected = queue->selectedItems();
    if (selected.isEmpty())
        return;
    auto item = queue->currentItem();
    if (!item || !item->isSelected())
        item = selected.first();
    int index = jobIndex(item->data(0, Qt::UserRole).toString());
    if (index < 0)
        return;
    auto job = jobs[index].toObject();
    auto status = job["status"].toObject();
    auto files = job["files"].toArray();
    int fileIndex = item->data(0, Qt::UserRole + 1).toInt();
    QString file = fileIndex >= 0 && fileIndex < files.size()
                       ? files[fileIndex].toObject()["relative"].toString()
                       : QString{};
    QMessageBox::information(this, "Transfer details",
                             (file.isEmpty() ? job["label"].toString() : file) +
                                 "\n\nDestination: " + job["destination"].toString() + "\nState: " +
                                 item->text(2) + "\nTransfer batch: " + job["label"].toString() +
                                 "\nCurrent file: " + status["current"].toString() + "\n\n" +
                                 job["error"].toString() + "\n" + status["error"].toString());
}
void Window::clearFinished() {
    QJsonArray keep;
    for (auto job : jobs)
        if (job.toObject()["state"].toString() != "Completed")
            keep.append(job);
    jobs = keep;
    save();
    renderQueue();
}
void Window::queueManifest(const QJsonObject &manifest, const Profile &from, const Profile &to,
                           const QString &target, const QString &label, const QString &sourceRoot) {
    QJsonObject job = manifest;
    job["id"] = uid();
    job["label"] = label;
    job["destination"] = target;
    job["source_profile"] = from.json();
    job["source_directory"] = sourceRoot;
    job["destination_profile"] = to.json();
    job["state"] = "Queued";
    job["engine"] = from.local || to.local ? "desktop" : "remote";
    job["created"] = QDateTime::currentMSecsSinceEpoch();
    jobs.append(job);
    save();
    renderQueue();
}
void Window::addToQueue(Pane &source) {
    auto &destination = otherPane(source);
    try {
        if (source.busy || destination.busy)
            throw std::runtime_error("Wait for directory browsing to finish.");
        Profile from = credentials(selectedProfile(source)), to = selectedProfile(destination);
        if (source.loadedProfile != from.id || destination.loadedProfile != to.id)
            throw std::runtime_error("Connect both panes before queueing a transfer.");
        if (source.path->text() != source.loadedPath ||
            destination.path->text() != destination.loadedPath)
            throw std::runtime_error("Open the edited directory path before queueing.");
        if (!from.local && !to.local && !from.password && from.key.isEmpty())
            throw std::runtime_error("Select a private key file for the source connection. Direct "
                                     "downloads cannot use your local SSH agent.");
        QVector<Entry> selected;
        for (auto item : source.tree->selectedItems())
            selected.append(source.entries[item->data(0, Qt::UserRole).toInt()]);
        if (selected.isEmpty())
            throw std::runtime_error("Select files or folders in the sending pane.");
        if (from.local && to.local)
            for (const auto &entry : selected)
                if (entry.type == SSH_FILEXFER_TYPE_DIRECTORY) {
                    QString folder = remoteJoin(source.loadedPath, entry.name);
                    if (destination.loadedPath == folder ||
                        destination.loadedPath.startsWith(folder + "/"))
                        throw std::runtime_error(
                            "Choose a destination outside the selected source folder.");
                }
        QString path = source.loadedPath, target = destination.loadedPath;
        auto verify = trust();
        task(
            "Scanning selected folders…",
            [from, path, selected, verify] {
                Connection c(from, verify);
                return c.manifest(path, selected);
            },
            [this, from, to, path, target, selected](const QJsonObject &manifest,
                                                     const QString &error) {
                if (!error.isEmpty()) {
                    QMessageBox::warning(this, "Cannot queue transfer", error);
                    return;
                }
                if (manifest["files"].toArray().isEmpty() &&
                    manifest["directories"].toArray().isEmpty()) {
                    QMessageBox::information(this, "No transferable items",
                                             "Symbolic links and special files are excluded.");
                    return;
                }
                QString label = selected.size() == 1
                                    ? selected.front().name
                                    : QString::number(selected.size()) + " selected items";
                queueManifest(manifest, from, to, target, label, path);
                if (manifest["skipped"].toInt() > 0)
                    QMessageBox::information(this, "Items excluded",
                                             QString::number(manifest["skipped"].toInt()) +
                                                 " symbolic links or special files were excluded.");
            });
    } catch (const std::exception &e) {
        QMessageBox::information(this, "Queue transfer", e.what());
    }
}
int Window::jobIndex(const QString &id) const {
    for (int i = 0; i < jobs.size(); ++i)
        if (jobs[i].toObject()["id"].toString() == id)
            return i;
    return -1;
}
void Window::startQueue() {
    if (dispatching)
        return;
    QJsonObject job;
    for (auto value : jobs)
        if (value.toObject()["state"].toString() == "Queued") {
            job = value.toObject();
            break;
        }
    if (job.isEmpty())
        return;
    try {
        auto from = credentials(Profile::fromJson(job["source_profile"].toObject()));
        auto to = credentials(Profile::fromJson(job["destination_profile"].toObject()));
        if (from.local || to.local) {
            startDesktop(job, from, to);
            return;
        }
        QJsonObject sourceAuth{{"host", from.host},
                               {"port", from.port},
                               {"user", from.user},
                               {"secret", from.secret},
                               {"known_host", job["known_host"]}};
        if (!from.password) {
            QFile key(from.key);
            if (!key.open(QIODevice::ReadOnly))
                throw std::runtime_error("Cannot read source private key");
            sourceAuth["key_data"] = QString::fromLatin1(key.readAll().toBase64());
        }
        if (from.password && from.secret.isEmpty())
            throw std::runtime_error(
                "Source password is missing. Edit its connection and enter the password.");
        QFile worker(":/worker/worker.py");
        if (!worker.open(QIODevice::ReadOnly))
            throw std::runtime_error("Cannot read embedded worker");
        QByteArray script = worker.readAll();
        auto verify = trust();
        QString id = job["id"].toString();
        job["state"] = "Dispatching";
        job["submitted"] = true;
        job["queue_version"] = 2;
        jobs[jobIndex(id)] = job;
        save();
        renderQueue();
        dispatching = true;
        task(
            "Starting direct download on " + to.name + "…",
            [to, sourceAuth, job, script, verify] {
                Connection c(to, verify);
                QString workerPath = c.uploadWorker(script);
                QJsonObject remote = job;
                remote.remove("source_profile");
                remote.remove("destination_profile");
                remote.remove("known_host");
                remote.remove("status");
                QByteArray payload =
                    QJsonDocument(QJsonObject{{"job", remote}, {"source", sourceAuth}})
                        .toJson(QJsonDocument::Compact);
                QByteArray result = c.execute("python3 " + shellQuote(workerPath), payload);
                auto doc = QJsonDocument::fromJson(result);
                if (!doc.object()["started"].toBool())
                    throw std::runtime_error("Remote worker did not acknowledge the job");
                auto reply = doc.object();
                reply["worker_path"] = workerPath;
                return reply;
            },
            [this, id](const QJsonObject &reply, const QString &error) {
                dispatching = false;
                int index = jobIndex(id);
                if (index >= 0) {
                    auto j = jobs[index].toObject();
                    j["state"] = error.isEmpty() ? "Starting" : "Uncertain";
                    j["error"] = error;
                    if (reply.contains("worker_path"))
                        j["worker_path"] = reply["worker_path"];
                    jobs[index] = j;
                    save();
                    renderQueue();
                }
                startQueue();
            });
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Cannot start queue", e.what());
    }
}
void Window::startDesktop(const QJsonObject &queued, const Profile &from, const Profile &to) {
    QString id = queued["id"].toString();
    auto job = queued;
    job["engine"] = "desktop";
    job["state"] = "Dispatching";
    job["submitted"] = true;
    job["queue_version"] = 2;
    jobs[jobIndex(id)] = job;
    dispatching = true;
    activeDesktop = id;
    save();
    renderQueue();
    auto verify = trust();
    task(
        from.local ? (to.local ? "Copying local files…" : "Uploading files…")
                   : "Downloading files…",
        [this, job, from, to, verify, id] {
            return DesktopTransfer::run(
                job, from, to, verify, [this, id](const QJsonObject &status) {
                    QMetaObject::invokeMethod(
                        this, [this, id, status] { applyStatuses({{id, status}}); },
                        Qt::QueuedConnection);
                });
        },
        [this, id](const QJsonObject &result, const QString &error) {
            activeDesktop.clear();
            dispatching = false;
            auto status = result;
            if (!error.isEmpty())
                status = {{"state", "Failed"}, {"error", error}};
            applyStatuses({{id, status}});
            startQueue();
        });
}
void Window::poll() {
    if (polling)
        return;
    QJsonArray pending;
    QMap<QString, Profile> connections;
    try {
        for (auto value : jobs) {
            auto job = value.toObject();
            QString state = job["state"].toString();
            if (state == "Queued" || (state == "Dispatching" && dispatching) || terminal(state) ||
                job["id"].toString() == activeDesktop)
                continue;
            if (job["engine"].toString() == "desktop") {
                pending.append(job);
                continue;
            }
            Profile p = credentials(Profile::fromJson(job["destination_profile"].toObject()));
            connections[p.id] = p;
            pending.append(job);
        }
    } catch (const std::exception &e) {
        statusBar()->showMessage(e.what());
        return;
    }
    if (pending.isEmpty())
        return;
    polling = true;
    auto verify = trust();
    task(
        "Checking remote transfers…",
        [pending, connections, verify] {
            QJsonObject results;
            for (auto value : pending) {
                auto j = value.toObject();
                if (j["engine"].toString() == "desktop") {
                    try {
                        results[j["id"].toString()] = DesktopTransfer::status(j["id"].toString());
                    } catch (const std::exception &e) {
                        results[j["id"].toString()] =
                            QJsonObject{{"monitor_error", QString::fromUtf8(e.what())}};
                    }
                }
            }
            for (auto it = connections.begin(); it != connections.end(); ++it) {
                try {
                    Connection c(it.value(), verify);
                    for (auto value : pending) {
                        auto j = value.toObject();
                        if (j["engine"].toString() != "desktop" &&
                            j["destination_profile"].toObject()["id"].toString() == it.key())
                            results[j["id"].toString()] =
                                c.status(j["id"].toString(), j["worker_path"].toString());
                    }
                } catch (const std::exception &e) {
                    for (auto value : pending) {
                        auto j = value.toObject();
                        if (j["engine"].toString() != "desktop" &&
                            j["destination_profile"].toObject()["id"].toString() == it.key())
                            results[j["id"].toString()] =
                                QJsonObject{{"monitor_error", QString::fromUtf8(e.what())}};
                    }
                }
            }
            return results;
        },
        [this](const QJsonObject &results, const QString &) {
            polling = false;
            applyStatuses(results);
        });
}
bool Window::matchesDestination(const Pane &destination, const QJsonObject &job) const {
    auto endpoint = job["destination_profile"].toObject();
    QString id = destination.profile->currentData().toString();
    if (id == "__local__")
        return endpoint["local"].toBool() && endpoint["id"].toString() == id;
    for (const Profile &p : profiles)
        if (p.id == id)
            return endpoint["id"].toString() == id && endpoint["host"].toString() == p.host &&
                   endpoint["user"].toString() == p.user && endpoint["port"].toInt(22) == p.port;
    return false;
}
bool Window::destinationRefreshReady(const Pane &destination) const {
    if (!destination.refreshPending || destination.busy)
        return false;
    for (auto value : jobs) {
        auto job = value.toObject();
        auto state = job["state"].toString();
        if (matchesDestination(destination, job) && state != "Queued" && !terminal(state))
            return false;
    }
    return true;
}
void Window::refreshDestinationIfReady() {
    for (Pane *pane : {&left, &right}) {
        if (!destinationRefreshReady(*pane))
            continue;
        pane->refreshPending = false;
        if (pane->ready())
            browse(*pane);
    }
}
void Window::applyStatuses(const QJsonObject &results) {
    for (auto it = results.begin(); it != results.end(); ++it) {
        int index = jobIndex(it.key());
        if (index < 0)
            continue;
        auto job = jobs[index].toObject();
        QString priorState = job["state"].toString();
        auto status = it.value().toObject();
        if (status.contains("monitor_error")) {
            job["error"] = "Monitoring disconnected: " + status["monitor_error"].toString();
        } else {
            job["status"] = status;
            job["state"] = status["state"];
            job["error"] = status["error"].toString();
            if (!terminal(priorState) && terminal(status["state"].toString()))
                for (Pane *pane : {&left, &right})
                    if (matchesDestination(*pane, job) &&
                        pane->loadedPath == job["destination"].toString())
                        pane->refreshPending = true;
        }
        jobs[index] = job;
    }
    save();
    renderQueue();
    refreshDestinationIfReady();
}
void Window::cancelSelected() {
    QSet<QString> handled;
    for (auto item : queue->selectedItems()) {
        QString id = item->data(0, Qt::UserRole).toString();
        if (handled.contains(id))
            continue;
        handled.insert(id);
        int index = jobIndex(id);
        if (index < 0)
            continue;
        auto job = jobs[index].toObject();
        QString state = job["state"].toString();
        if (terminal(state))
            continue;
        if (state == "Queued") {
            job["state"] = "Cancelled";
            jobs[index] = job;
            continue;
        }
        if (state == "Dispatching")
            continue;
        if (job["engine"].toString() == "desktop") {
            try {
                DesktopTransfer::cancel(id);
            } catch (const std::exception &e) {
                QMessageBox::warning(this, "Cancel", e.what());
            }
            continue;
        }
        try {
            Profile p = credentials(Profile::fromJson(job["destination_profile"].toObject()));
            auto verify = trust();
            task(
                "Requesting cancellation…",
                [p, id, verify] {
                    Connection c(p, verify);
                    c.cancel(id);
                    return QJsonObject{};
                },
                [this](const QJsonObject &, const QString &error) {
                    if (!error.isEmpty())
                        QMessageBox::warning(this, "Cancel", error);
                    else
                        poll();
                });
        } catch (const std::exception &e) {
            QMessageBox::warning(this, "Cancel", e.what());
        }
    }
    save();
    renderQueue();
}
void Window::removeSelected() {
    QMap<QString, QSet<int>> selections;
    for (auto item : queue->selectedItems())
        selections[item->data(0, Qt::UserRole).toString()].insert(
            item->data(0, Qt::UserRole + 1).toInt());
    queue->clearSelection();
    for (auto it = selections.begin(); it != selections.end(); ++it) {
        QString id = it.key();
        int index = jobIndex(id);
        if (index < 0)
            continue;
        auto job = jobs[index].toObject();
        auto state = job["state"].toString();
        auto files = job["files"].toArray();
        if (state == "Dispatching") {
            statusBar()->showMessage("Wait for dispatch to finish before removing these files.",
                                     10000);
            continue;
        }
        bool local = state == "Queued" && !job["submitted"].toBool() &&
                     !job.contains("worker_path") && !job.contains("status");
        if (local) {
            if (files.isEmpty()) {
                jobs.removeAt(index);
                continue;
            }
            QJsonArray keep;
            for (int i = 0; i < files.size(); ++i)
                if (!it.value().contains(i))
                    keep.append(files[i]);
            if (keep.isEmpty())
                jobs.removeAt(index);
            else {
                job["files"] = keep;
                jobs[index] = job;
            }
        } else if (terminal(state)) {
            QSet<int> removed;
            for (auto value : job["removed_files"].toArray())
                removed.insert(value.toInt());
            removed.unite(it.value());
            QJsonArray array;
            for (int i : removed)
                array.append(i);
            if (files.isEmpty() || removed.size() >= files.size())
                jobs.removeAt(index);
            else {
                job["removed_files"] = array;
                jobs[index] = job;
            }
        } else {
            if (job["engine"].toString() == "desktop") {
                try {
                    DesktopTransfer::skip(id, it.value());
                    QSet<int> removed = it.value();
                    for (auto value : job["removed_files"].toArray())
                        removed.insert(value.toInt());
                    QJsonArray array;
                    for (int i : removed)
                        array.append(i);
                    job["removed_files"] = array;
                    jobs[index] = job;
                } catch (const std::exception &e) {
                    QMessageBox::warning(this, "Remove", e.what());
                }
                continue;
            }
            if (files.isEmpty() || job["queue_version"].toInt() < 2) {
                statusBar()->showMessage("Cancel this batch before removing its entries; it uses "
                                         "an earlier worker or creates empty folders.",
                                         10000);
                continue;
            }
            try {
                Profile p = credentials(Profile::fromJson(job["destination_profile"].toObject()));
                QJsonArray indices;
                for (int i : it.value())
                    indices.append(QString::number(i));
                auto verify = trust();
                auto selected = it.value();
                task(
                    "Removing files from the remote queue…",
                    [p, id, indices, verify] {
                        Connection c(p, verify);
                        c.skipFiles(id, indices);
                        return QJsonObject{};
                    },
                    [this, id, selected](const QJsonObject &, const QString &error) {
                        if (!error.isEmpty()) {
                            QMessageBox::warning(this, "Cannot remove queued files", error);
                            return;
                        }
                        int index = jobIndex(id);
                        if (index < 0)
                            return;
                        auto job = jobs[index].toObject();
                        QSet<int> removed = selected;
                        for (auto value : job["removed_files"].toArray())
                            removed.insert(value.toInt());
                        QJsonArray array;
                        for (int i : removed)
                            array.append(i);
                        job["removed_files"] = array;
                        jobs[index] = job;
                        save();
                        renderQueue();
                        poll();
                    });
            } catch (const std::exception &e) {
                QMessageBox::warning(this, "Remove", e.what());
            }
        }
    }
    save();
    renderQueue();
}
void Window::retrySelected() {
    for (auto item : queue->selectedItems()) {
        int index = jobIndex(item->data(0, Qt::UserRole).toString());
        if (index < 0)
            continue;
        auto j = jobs[index].toObject();
        QString state = j["state"].toString();
        if (state == "Failed" || state == "Cancelled" || state == "Unknown" ||
            state == "Uncertain") {
            j["state"] = "Queued";
            j["error"] = "";
            jobs[index] = j;
        }
    }
    save();
    renderQueue();
    startQueue();
}
void Window::renderQueue() {
    QSet<QString> selected;
    for (auto item : queue->selectedItems())
        selected.insert(item->data(0, Qt::UserRole + 2).toString());
    queue->clear();
    double total = 0;
    int complete = 0, count = 0;
    for (auto value : jobs) {
        auto j = value.toObject();
        auto s = j["status"].toObject();
        auto files = j["files"].toArray();
        QSet<int> removed;
        for (auto index : j["removed_files"].toArray())
            removed.insert(index.toInt());
        QSet<QString> completed, skipped;
        for (auto index : s["completed"].toArray())
            completed.insert(index.toString());
        for (auto index : s["skipped"].toArray())
            skipped.insert(index.toString());
        auto offsets = s["offsets"].toObject();
        QString batchState = j["state"].toString();
        const auto from = j["source_profile"].toObject(), to = j["destination_profile"].toObject();
        const QString paths =
            j["source_directory"].toString() + " → " + j["destination"].toString();
        const QString route = from["id"] == to["id"]
                                  ? paths
                                  : from["name"].toString() + " → " + to["name"].toString();
        for (int fileIndex = 0; fileIndex < qMax(1, int(files.size())); ++fileIndex) {
            if (removed.contains(fileIndex))
                continue;
            auto file = files.isEmpty() ? QJsonObject{} : files[fileIndex].toObject();
            QString number = QString::number(fileIndex), state = batchState;
            bool done = completed.contains(number);
            if (skipped.contains(number))
                state = "Skipped";
            else if (done || batchState == "Completed")
                state = "Completed";
            else if (batchState == "Running" &&
                     s["current"].toString() != file["relative"].toString())
                state = j["engine"].toString() == "desktop" ? "Waiting" : "Remote queue";
            double size = file["size"].toDouble();
            total += size;
            ++count;
            auto item = new QTreeWidgetItem(queue);
            if (state == "Completed")
                ++complete;
            item->setText(0, files.isEmpty() ? j["label"].toString() + " (folders)"
                                             : file["relative"].toString());
            item->setText(1, route);
            item->setToolTip(1, route == paths ? paths : route + "\n" + paths);
            item->setText(2, state);
            item->setText(4, bytes(size));
            item->setTextAlignment(4, Qt::AlignRight | Qt::AlignVCenter);
            bool fromLocal = from["local"].toBool(), toLocal = to["local"].toBool();
            item->setText(5, fromLocal ? (toLocal ? "Local copy" : "Upload")
                                       : (toLocal ? "Download" : "Server → server"));
            item->setData(0, Qt::UserRole, j["id"].toString());
            item->setData(0, Qt::UserRole + 1, files.isEmpty() ? -1 : fileIndex);
            QString selectionKey =
                j["id"].toString() + ":" + QString::number(files.isEmpty() ? -1 : fileIndex);
            item->setData(0, Qt::UserRole + 2, selectionKey);
            item->setSelected(selected.contains(selectionKey));
            QString detail = j["error"].toString();
            if (detail.isEmpty())
                detail = s["current"].toString();
            item->setToolTip(0, item->text(0));
            item->setToolTip(2, detail);
            double transferred = state == "Completed" ? size : offsets[number].toDouble();
            item->setData(3, Qt::UserRole,
                          size > 0 ? qBound(0, int(1000 * transferred / size), 1000)
                                   : (state == "Completed" ? 1000 : 0));
            item->setText(3, bytes(transferred) + " / " + bytes(size));
        }
    }
    queue->fitColumns();
    summary->setText(QString::number(count) + " queue items · " + bytes(total) + " · " +
                     QString::number(complete) + " completed");
}
void Window::save() {
    QDir().mkpath(QFileInfo(configPath).absolutePath());
    QJsonArray connections;
    for (const Profile &p : profiles)
        connections.append(p.json());
    // Keep a recoverable snapshot before changing saved connection definitions.
    // Queue updates and pane selections alone do not create extra backups.
    QFile prior(configPath);
    if (prior.exists() && prior.open(QIODevice::ReadOnly)) {
        QByteArray previous = prior.readAll();
        if (QJsonDocument::fromJson(previous).object()["profiles"].toArray() != connections) {
            QString backupPath = QFileInfo(configPath).absolutePath() + "/connections-" +
                                 QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss-zzz") +
                                 "-" + uid() + ".json.bak";
            QSaveFile backup(backupPath);
            if (!backup.open(QIODevice::WriteOnly)) {
                statusBar()->showMessage("Cannot back up connection settings: " +
                                         backup.errorString());
                return;
            }
            backup.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
            if (backup.write(previous) != previous.size() || !backup.commit()) {
                statusBar()->showMessage("Cannot back up connection settings");
                return;
            }
        }
    }
    QSaveFile file(configPath);
    if (!file.open(QIODevice::WriteOnly)) {
        statusBar()->showMessage("Cannot save application state: " + file.errorString());
        return;
    }
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    // Preserve the pane keys used by previous versions.
    QJsonObject panes{{"source", left.profile->currentData().toString()},
                      {"destination", right.profile->currentData().toString()},
                      {"source_show_hidden", left.showHidden},
                      {"destination_show_hidden", right.showHidden}};
    if (left.profile->currentData().toString() == "__local__")
        panes["source_local_path"] = left.path->text();
    if (right.profile->currentData().toString() == "__local__")
        panes["destination_local_path"] = right.path->text();
    QJsonObject state{
        {"profiles", connections}, {"jobs", jobs}, {"panes", panes}, {"sessions", sessions}};
    if (foldersFirst)
        state["folders_first"] = true;
    if (middleEllipsis)
        state["middle_ellipsis"] = true;
    if (themeMode != Theme::Mode::System)
        state["theme"] = Theme::modeToString(themeMode);
    file.write(QJsonDocument(state).toJson());
    if (!file.commit())
        statusBar()->showMessage("Cannot save queue: " + file.errorString());
}
void Window::closeEvent(QCloseEvent *event) {
    if (tasks) {
        QMessageBox::information(
            this, "Operation in progress",
            "Finish or cancel the current local transfer or connection operation before closing. "
            "Server-side transfers keep running independently.");
        event->ignore();
        return;
    }
    save();
    event->accept();
}
void Window::demo() {
    timer.stop();
    profiles.clear();
    jobs = QJsonArray{};
    Profile vps;
    vps.id = "demo-vps";
    vps.name = "Media server";
    vps.host = "vps.example.net";
    vps.user = "user";
    vps.path = "/srv/media";
    Profile cabin;
    cabin.id = "demo-cabin";
    cabin.name = "Backup server";
    cabin.host = "cabin.example.net";
    cabin.user = "user";
    cabin.path = "/backup/media";
    profiles = {vps, cabin};
    refreshProfiles();
    {
        QSignalBlocker sourceBlocker(left.profile), destinationBlocker(right.profile);
        left.profile->setCurrentIndex(left.profile->findData(vps.id));
        right.profile->setCurrentIndex(right.profile->findData(cabin.id));
    }
    for (Pane *p : {&left, &right}) {
        profileChanged(*p);
        p->loadedPath = p == &left ? vps.path : cabin.path;
        p->path->setText(p->loadedPath);
        p->info->setText("Preview — no live connection");
        if (p->browseLocalButton)
            p->browseLocalButton->setEnabled(false);
    }
    const quint32 date = QDateTime(QDate(2026, 10, 13), QTime(16, 30)).toSecsSinceEpoch();
    const QVector<Entry> shared = {{"Audio", 0, date - 86400, SSH_FILEXFER_TYPE_DIRECTORY},
                                   {"Photos", 0, date, SSH_FILEXFER_TYPE_DIRECTORY},
                                   {"Projects", 0, date - 7200, SSH_FILEXFER_TYPE_DIRECTORY},
                                   {"Video", 0, date - 3600, SSH_FILEXFER_TYPE_DIRECTORY},
                                   {"catalog.csv", 48000, date - 900, SSH_FILEXFER_TYPE_REGULAR},
                                   {"poster.png", 3564200, date - 5400, SSH_FILEXFER_TYPE_REGULAR}};
    displayDirectory(
        left,
        shared + QVector<Entry>{{"Design", 0, date - 1800, SSH_FILEXFER_TYPE_DIRECTORY},
                                {"highlights.mp4", 519045120, date, SSH_FILEXFER_TYPE_REGULAR}});
    displayDirectory(
        right,
        shared + QVector<Entry>{{"Documents", 0, date - 86400, SSH_FILEXFER_TYPE_DIRECTORY},
                                {"notes.txt", 2700, date - 7200, SSH_FILEXFER_TYPE_REGULAR}});
    auto j = QJsonObject{
        {"id", "preview"},
        {"label", "Photos"},
        {"source_profile", vps.json()},
        {"destination", cabin.path},
        {"destination_profile", cabin.json()},
        {"state", "Running"},
        {"files", QJsonArray{QJsonObject{{"relative", "Photos/2024.zip"}, {"size", 1073741824.0}},
                             QJsonObject{{"relative", "Photos/2025.zip"}, {"size", 1073741824.0}},
                             QJsonObject{{"relative", "Photos/2026.zip"}, {"size", 1073741824.0}}}},
        {"status", QJsonObject{{"bytes", 1450000000.0},
                               {"current", "Photos/2025.zip"},
                               {"completed", QJsonArray{"0"}},
                               {"offsets", QJsonObject{{"1", 376258176.0}}}}}};
    jobs.append(j);
    renderQueue();
    compareDirectories();
}
