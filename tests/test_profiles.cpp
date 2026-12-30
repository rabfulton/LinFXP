#include "window.h"
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonDocument>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScopeGuard>
#include <QSpinBox>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>
#include <cmath>
#include <memory>

class ConnectionProfileTests : public QObject {
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> directory;

    QJsonObject manifest() {
        return {{"files", QJsonArray{QJsonObject{{"relative", "folder/a.txt"},
                                                 {"source", "/folder/a.txt"},
                                                 {"size", 10}},
                                     QJsonObject{{"relative", "folder/sub/b.txt"},
                                                 {"source", "/folder/sub/b.txt"},
                                                 {"size", 2048}},
                                     QJsonObject{{"relative", "folder/sub/c.txt"},
                                                 {"source", "/folder/sub/c.txt"},
                                                 {"size", 4096}}}},
                {"directories", QJsonArray{"folder", "folder/sub"}},
                {"known_host", "test-only"}};
    }

    Profile queueFixture(Window &window) {
        Profile from, to;
        from.id = "source";
        from.name = "VPS";
        from.host = "vps.example.net";
        from.user = "test";
        to.id = "destination";
        to.name = "Cabin";
        to.host = "cabin.example.net";
        to.user = "test";
        window.profiles = {from, to};
        window.refreshProfiles(&window.right, to.id);
        window.queueManifest(manifest(), from, to, "/downloads", "folder");
        return to;
    }

    void scheduleProfileDetails(Window &window, const QString &name, const QString &host) {
        QTimer::singleShot(0, &window, [name, host] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            Q_ASSERT(dialog);
            dialog->findChild<QLineEdit *>("connectionName")->setText(name);
            dialog->findChild<QLineEdit *>("connectionHost")->setText(host);
            dialog->findChild<QLineEdit *>("connectionUser")->setText("test");
            dialog->findChild<QCheckBox *>("rememberSecret")->setChecked(false);
            dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
        });
    }

    void enterProfile(Window &window, Window::Pane &pane, bool editing, const QString &name,
                      const QString &host) {
        scheduleProfileDetails(window, name, host);
        int count = window.profiles.size();
        window.editProfile(editing ? pane.profile->currentData().toString() : QString{});
        if (window.profiles.size() > count)
            pane.profile->setCurrentIndex(pane.profile->findData(window.profiles.back().id));
    }

  private Q_SLOTS:
    void init() {
        directory = std::make_unique<QTemporaryDir>("/tmp/linfxp-profiles-XXXXXX");
        QVERIFY(directory->isValid());
        qputenv("XDG_CONFIG_HOME", directory->path().toUtf8());
        qputenv("XDG_DATA_HOME", (directory->path() + "/data").toUtf8());
    }

    void settingsPreviewCancelAndPersistence() {
        Window window;
        window.timer.stop();
        QCOMPARE(window.themeMode, Theme::Mode::System);
        QVERIFY(!window.middleEllipsis);
        QVERIFY(!window.settingsButton->icon().isNull());
        auto edit = [](Window &target, const QString &mode, bool shorten,
                       QDialogButtonBox::StandardButton action) {
            QTimer::singleShot(0, &target, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                Q_ASSERT(dialog);
                auto close = qScopeGuard([dialog] { dialog->reject(); });
                QCOMPARE(dialog->objectName(), "settingsDialog");
                auto theme = dialog->findChild<QComboBox *>("themeSelector");
                auto filenames = dialog->findChild<QCheckBox *>("middleEllipsis");
                auto preview = dialog->findChild<QLabel *>("filenamePreview");
                auto controls = dialog->findChild<QDialogButtonBox *>();
                QVERIFY(theme && filenames && preview && controls);
                QCOMPARE(theme->currentData().toString(), Theme::modeToString(target.themeMode));
                QCOMPARE(filenames->isChecked(), target.middleEllipsis);
                QCOMPARE(preview->text().endsWith(".zip"), target.middleEllipsis);
                const auto savedMode = target.themeMode;
                theme->setCurrentIndex(theme->findData(mode));
                QCOMPARE(target.displayedTheme, Theme::modeFromString(mode));
                QCOMPARE(target.palette().color(QPalette::Window), target.appearance.canvas);
                filenames->setChecked(shorten);
                QVERIFY(preview->text().startsWith("Backup"));
                QCOMPARE(preview->text().endsWith(".zip"), shorten);
                // Queue updates can save state while the modal preview is open.
                target.save();
                QFile file(target.configPath);
                QVERIFY(file.open(QIODevice::ReadOnly));
                const auto state = QJsonDocument::fromJson(file.readAll()).object();
                QCOMPARE(Theme::modeFromString(state["theme"].toString()), savedMode);
                close.dismiss();
                controls->button(action)->click();
            });
            target.settingsButton->click();
            QCOMPARE(target.displayedTheme, target.themeMode);
            QCOMPARE(target.palette().color(QPalette::Window),
                     Theme::colors(QApplication::palette(), target.themeMode).canvas);
        };
        edit(window, "light", true, QDialogButtonBox::Cancel);
        QCOMPARE(window.themeMode, Theme::Mode::System);
        QVERIFY(!window.middleEllipsis);
        edit(window, "dark", true, QDialogButtonBox::Save);
        QCOMPARE(window.themeMode, Theme::Mode::Dark);
        edit(window, "forest", false, QDialogButtonBox::Cancel);
        QCOMPARE(window.themeMode, Theme::Mode::Dark);
        QVERIFY(window.middleEllipsis);
        Window reopened;
        reopened.timer.stop();
        QCOMPARE(reopened.themeMode, Theme::Mode::Dark);
        QVERIFY(reopened.middleEllipsis);
        edit(reopened, "light", true, QDialogButtonBox::Save);
        QCOMPARE(reopened.themeMode, Theme::Mode::Light);
        edit(reopened, "dracula", true, QDialogButtonBox::Save);
        Window named;
        named.timer.stop();
        QCOMPARE(named.displayedTheme, Theme::Mode::Dracula);
        edit(named, "system", false, QDialogButtonBox::Save);
        Window reset;
        QCOMPARE(reset.themeMode, Theme::Mode::System);
        QVERIFY(!reset.middleEllipsis);
    }

    void themeContrastAndQueueRendering() {
        auto luminance = [](QColor c) {
            auto linear = [](double v) {
                return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
            };
            return 0.2126 * linear(c.redF()) + 0.7152 * linear(c.greenF()) +
                   0.0722 * linear(c.blueF());
        };
        auto contrast = [&](QColor a, QColor b) {
            const double x = luminance(a), y = luminance(b);
            return (qMax(x, y) + 0.05) / (qMin(x, y) + 0.05);
        };
        Window window;
        window.timer.stop();
        auto tree = window.queue;
        auto row = new QTreeWidgetItem(tree, {"file", "route", "Running", "50%"});
        row->setData(3, Qt::UserRole, 500);
        window.show();
        auto renderSelected = [tree](int column) {
            QStyleOptionViewItem option;
            option.initFrom(tree);
            option.widget = tree;
            option.state |= QStyle::State_Selected;
            option.rect = QRect(0, 0, 180, 32);
            QImage image(option.rect.size(), QImage::Format_RGB32);
            image.fill(Qt::black);
            QPainter painter(&image);
            auto index = tree->model()->index(0, column);
            tree->itemDelegateForIndex(index)->paint(&painter, option, index);
            painter.end();
            return image;
        };
        QComboBox selector;
        Theme::populateSelector(&selector, Theme::Mode::System);
        QCOMPARE(selector.count(), 11);
        QCOMPARE(Theme::modeFromString("missing"), Theme::Mode::System);
        QSet<QString> ids;
        for (int i = 0; i < selector.count(); ++i) {
            const auto id = selector.itemData(i).toString();
            const auto mode = Theme::modeFromString(id);
            QCOMPARE(Theme::modeToString(mode), id);
            QVERIFY(!ids.contains(id));
            ids.insert(id);
            QVERIFY(!selector.itemIcon(i).isNull());
            window.setThemeMode(mode);
            const auto &c = window.appearance;
            QVERIFY2(contrast(c.text, c.track) >= 4.5, qPrintable(id));
            QVERIFY2(contrast(c.selectionText, c.selectionBg) >= 4.5, qPrintable(id));
            QVERIFY2(contrast(c.compareText, c.compareBg) >= 4.5, qPrintable(id));
            for (const auto &style : {c.running, c.completed, c.pending, c.failed, c.inactive}) {
                QVERIFY2(contrast(style.fg, style.bg) >= 4.5, qPrintable(id));
                QVERIFY2(contrast(style.fg, c.accentText) >= 4.5, qPrintable(id));
                QVERIFY2(contrast(style.fg, c.track) >= 3.0, qPrintable(id));
            }
            for (auto state : {"Running", "Completed", "Queued", "Failed", "Cancelled"}) {
                row->setText(2, state);
                const auto &style = c.transfer(state);
                const auto status = renderSelected(2);
                const auto bar = renderSelected(3);
                QCOMPARE(status.pixelColor(2, 15), c.selectionBg);
                QCOMPARE(bar.pixelColor(2, 15), c.selectionBg);
                QCOMPARE(status.pixelColor(15, 15), style.fg);
                QCOMPARE(bar.pixelColor(20, 15), style.fg);
                QCOMPARE(bar.pixelColor(160, 15), c.track);
            }
        }
    }

    void shorteningOnlyChangesDisplayedFilenames() {
        Window window;
        window.timer.stop();
        queueFixture(window);
        const QString name = "Backup_Photos_Family_Holiday_2026.zip";
        for (auto pane : {&window.left, &window.right})
            window.displayDirectory(*pane, {{name, 1024, 42, SSH_FILEXFER_TYPE_REGULAR}});
        window.queue->topLevelItem(0)->setText(0, name);
        window.show();
        QApplication::processEvents();
        for (auto tree : {window.left.tree, window.right.tree, window.queue}) {
            auto render = [tree](int column) {
                QStyleOptionViewItem option;
                option.initFrom(tree);
                option.widget = tree;
                option.rect = QRect(0, 0, 130, 32);
                option.textElideMode = Qt::ElideRight;
                QImage image(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
                image.fill(Qt::transparent);
                QPainter painter(&image);
                auto index = tree->model()->index(0, column);
                tree->itemDelegateForIndex(index)->paint(&painter, option, index);
                painter.end();
                return image;
            };
            window.middleEllipsis = false;
            auto original = render(0);
            auto metadata = render(1);
            window.middleEllipsis = true;
            QVERIFY(render(0) != original);
            QCOMPARE(render(1), metadata);
            QCOMPARE(tree->topLevelItem(0)->text(0), name);
        }
    }

    void connectionPlaceholderAndAutomaticLocalListing() {
        Window window;
        window.timer.stop();
        for (auto label : window.findChildren<QLabel *>())
            QVERIFY(label->text() != "LEFT" && label->text() != "RIGHT");
        for (auto pane : {&window.left, &window.right}) {
            QCOMPARE(pane->profile->currentIndex(), -1);
            QCOMPARE(pane->profile->placeholderText(), "Select a connection…");
            QCOMPARE(pane->profile->findText("Select a connection…"), -1);
            QVERIFY(pane->profile->findData("__manage__") >= 0);
            QVERIFY(!pane->connectButton->isEnabled());
            pane->profile->setCurrentIndex(pane->profile->findData("__local__"));
            QVERIFY(pane->connectButton->isHidden());
            QTRY_VERIFY(pane->ready());
            QCOMPARE(pane->loadedPath, QFileInfo(QDir::homePath()).canonicalFilePath());
        }
        enterProfile(window, window.left, false, "Server", "server.example.net");
        QVERIFY(!window.left.connectButton->isHidden());
        QVERIFY(window.left.connectButton->isEnabled());
        QVERIFY(window.left.loadedPath.isEmpty());
        QCOMPARE(window.tasks, 0);
    }

    void hiddenFilesAreFilteredBeforeSelectionAndRememberedPerPane() {
        const QString path = directory->path() + "/listing";
        const QString target = directory->path() + "/target";
        QVERIFY(QDir().mkpath(path + "/.config"));
        QVERIFY(QDir().mkpath(target));
        for (auto name : {"/.hidden", "/visible.txt"}) {
            QFile file(path + name);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("data");
        }
        Window window;
        window.timer.stop();
        window.restoreSession({{"left_profile", "__local__"},
                               {"left_path", path},
                               {"right_profile", "__local__"},
                               {"right_path", target}});
        QTRY_VERIFY(window.left.ready() && window.right.ready());
        auto tree = window.left.tree;
        QCOMPARE(tree->topLevelItemCount(), 1);
        QCOMPARE(tree->topLevelItem(0)->text(0), "visible.txt");
        tree->sortItems(1, Qt::DescendingOrder);
        window.compareDirectories();
        QMenu menu;
        window.directoryActions(menu, window.left);
        auto hidden = menu.findChild<QAction *>("contextShowHidden");
        QVERIFY(hidden && hidden->isCheckable() && !hidden->isChecked());
        hidden->trigger();
        QVERIFY(!window.comparisonActive);
        QCOMPARE(window.tasks, 0);
        QCOMPARE(tree->topLevelItemCount(), 3);
        QVERIFY(window.left.info->text().startsWith("3 items"));
        tree->selectAll();
        hidden->trigger();
        QCOMPARE(tree->topLevelItemCount(), 1);
        QCOMPARE(tree->selectedItems().size(), 1);
        QCOMPARE(tree->header()->sortIndicatorSection(), 1);
        QCOMPARE(tree->header()->sortIndicatorOrder(), Qt::DescendingOrder);
        window.addToQueue(window.left);
        QTRY_COMPARE(window.tasks, 0);
        QCOMPARE(window.queue->topLevelItemCount(), 1);
        QCOMPARE(window.queue->topLevelItem(0)->text(0), "visible.txt");
        hidden->trigger();
        QCOMPARE(tree->selectedItems().size(), 1);
        Window reopened;
        reopened.timer.stop();
        QTRY_VERIFY(reopened.left.ready() && reopened.right.ready());
        QCOMPARE(reopened.left.loadedPath, path);
        QCOMPARE(reopened.left.tree->topLevelItemCount(), 3);
        QVERIFY(reopened.left.showHidden);
        QVERIFY(!reopened.right.showHidden);
    }

    void newDestinationPreservesConnectedSource() {
        Window window;
        window.timer.stop();
        QCOMPARE(window.left.profile->currentData().toString(), QString{});
        QCOMPARE(window.right.profile->currentData().toString(), QString{});
        enterProfile(window, window.left, true, "VPS", "vps.example.net");
        QString sourceId = window.selectedProfile(window.left).id;
        QCOMPARE(window.right.profile->currentData().toString(), QString{});

        // Creating a destination connection must preserve an opened source listing.
        window.left.loadedProfile = sourceId;
        window.left.loadedPath = "/srv/files";
        window.left.path->setText("/srv/files");
        new QTreeWidgetItem(window.left.tree, {"Keep this listing"});
        int generation = window.left.generation;
        enterProfile(window, window.right, true, "Cabin", "cabin.example.net");

        QCOMPARE(window.profiles.size(), 2);
        QCOMPARE(window.selectedProfile(window.left).id, sourceId);
        QCOMPARE(window.selectedProfile(window.left).host, "vps.example.net");
        QCOMPARE(window.selectedProfile(window.right).host, "cabin.example.net");
        QVERIFY(window.selectedProfile(window.right).id != sourceId);
        QCOMPARE(window.left.loadedProfile, sourceId);
        QCOMPARE(window.left.loadedPath, "/srv/files");
        QCOMPARE(window.left.tree->topLevelItemCount(), 1);
        QCOMPARE(window.left.generation, generation);
        QCOMPARE(window.left.path->text(), "/srv/files");
    }

    void connectionsDialogCreatesEditsAndAssignsWithoutImplicitPaneChanges() {
        Window window;
        window.timer.stop();
        QVERIFY(!window.findChild<QPushButton *>("sourceNewConnection"));
        QVERIFY(!window.findChild<QPushButton *>("destinationEditConnection"));
        QTimer::singleShot(0, &window, [&] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            Q_ASSERT(dialog);
            auto close = qScopeGuard([dialog] { dialog->reject(); });
            QCOMPARE(dialog->objectName(), "connectionsDialog");
            auto list = dialog->findChild<QListWidget *>("savedConnections");
            auto create = dialog->findChild<QPushButton *>("newConnection");
            auto edit = dialog->findChild<QPushButton *>("editConnection");
            auto useSource = dialog->findChild<QPushButton *>("useConnectionLeft");
            auto useDestination = dialog->findChild<QPushButton *>("useConnectionRight");
            QVERIFY(list && create && edit && useSource && useDestination);
            QVERIFY(!edit->isEnabled());
            QVERIFY(!useSource->isEnabled());
            QVERIFY(!useDestination->isEnabled());
            scheduleProfileDetails(window, "VPS", "vps.example.net");
            create->click();
            QCOMPARE(list->count(), 1);
            QCOMPARE(window.profiles.size(), 1);
            QCOMPARE(window.left.profile->currentData().toString(), QString{});
            QCOMPARE(window.right.profile->currentData().toString(), QString{});
            QVERIFY(edit->isEnabled());
            useSource->click();
            QString sourceId = window.selectedProfile(window.left).id;
            window.left.loadedPath = "/source";
            window.left.loadedProfile = sourceId;
            window.displayDirectory(window.left, {{"keep", 1, 1, SSH_FILEXFER_TYPE_REGULAR}});
            scheduleProfileDetails(window, "Cabin", "cabin.example.net");
            create->click();
            QCOMPARE(list->count(), 2);
            QCOMPARE(window.selectedProfile(window.left).id, sourceId);
            QCOMPARE(window.right.profile->currentData().toString(), QString{});
            useDestination->click();
            QString destinationId = window.selectedProfile(window.right).id;
            QVERIFY(destinationId != sourceId);
            scheduleProfileDetails(window, "Updated cabin", "updated.example.net");
            edit->click();
            QCOMPARE(window.profiles.size(), 2);
            QCOMPARE(list->currentItem()->data(Qt::UserRole).toString(), destinationId);
            QVERIFY(list->currentItem()->text().contains("Updated cabin"));
            QCOMPARE(window.selectedProfile(window.right).host, "updated.example.net");
            QCOMPARE(window.selectedProfile(window.left).host, "vps.example.net");
            QCOMPARE(window.left.tree->topLevelItemCount(), 1);
            QCOMPARE(window.left.loadedPath, "/source");
            QTimer::singleShot(0, &window, [] {
                auto editor = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                Q_ASSERT(editor);
                editor->reject();
            });
            create->click();
            QCOMPARE(list->count(), 2);
            QCOMPARE(list->currentItem()->data(Qt::UserRole).toString(), destinationId);
        });
        window.left.profile->setCurrentIndex(window.left.profile->findData("__manage__"));
    }

    void savedConnectionRowsKeepTheirSpacingAfterCancel() {
        Window window;
        window.timer.stop();
        enterProfile(window, window.left, false, "VPS", "vps.example.net");
        enterProfile(window, window.right, false, "Cabin", "cabin.example.net");
        QTimer::singleShot(0, &window, [&] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            Q_ASSERT(dialog);
            auto close = qScopeGuard([dialog] { dialog->reject(); });
            auto list = dialog->findChild<QListWidget *>("savedConnections");
            auto create = dialog->findChild<QPushButton *>("newConnection");
            QVERIFY(list && create);
            QCOMPARE(list->count(), 2);
            QCOMPARE(list->currentRow(), 0);
            const auto first = list->visualItemRect(list->item(0));
            const auto second = list->visualItemRect(list->item(1));
            QCOMPARE(first.height(), list->sizeHintForRow(0));
            QVERIFY(second.top() > first.bottom());
            QTimer::singleShot(0, &window, [] {
                auto editor = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                Q_ASSERT(editor);
                editor->reject();
            });
            create->click();
            QCOMPARE(list->visualItemRect(list->item(0)), first);
            QCOMPARE(list->visualItemRect(list->item(1)), second);
        });
        window.manageConnections(window.left);
    }

    void editingSharedSavedConnectionUpdatesBothPanes() {
        Window window;
        window.timer.stop();
        enterProfile(window, window.left, false, "VPS", "vps.example.net");
        QString id = window.selectedProfile(window.left).id;
        window.right.profile->setCurrentIndex(window.right.profile->findData(id));
        enterProfile(window, window.right, true, "Updated VPS", "updated.example.net");
        QCOMPARE(window.profiles.size(), 1);
        QCOMPARE(window.selectedProfile(window.left).id, id);
        QCOMPARE(window.selectedProfile(window.left).host, "updated.example.net");
        QCOMPARE(window.selectedProfile(window.right).id, id);
        QCOMPARE(window.selectedProfile(window.right).host, "updated.example.net");
    }

    void selectionsSurviveRestartWithoutRewritingLegacyProfiles() {
        QString sourceId, destinationId;
        {
            Window window;
            window.timer.stop();
            enterProfile(window, window.right, false, "Cabin", "cabin.example.net");
            QCOMPARE(window.left.profile->currentData().toString(), QString{});
            enterProfile(window, window.left, false, "VPS", "vps.example.net");
            sourceId = window.selectedProfile(window.left).id;
            destinationId = window.selectedProfile(window.right).id;
            window.save();
        }
        Window reopened;
        reopened.timer.stop();
        QCOMPARE(reopened.selectedProfile(reopened.left).id, sourceId);
        QCOMPARE(reopened.selectedProfile(reopened.right).id, destinationId);
        QCOMPARE(reopened.profiles.size(), 2);
        QVERIFY(reopened.left.profile->findData(destinationId) > 0);
        QVERIFY(reopened.right.profile->findData(sourceId) > 0);
    }

    void changingConnectionKeepsRecoverableBackup() {
        Window window;
        window.timer.stop();
        enterProfile(window, window.left, false, "VPS", "vps.example.net");
        enterProfile(window, window.left, true, "Updated VPS", "new-vps.example.net");
        auto backups = QDir(QFileInfo(window.configPath).absolutePath())
                           .entryList({"connections-*.json.bak"}, QDir::Files);
        QVERIFY(!backups.isEmpty());
        bool foundOriginal = false;
        for (const QString &filename : backups) {
            QFile file(QFileInfo(window.configPath).absolutePath() + "/" + filename);
            QVERIFY(file.open(QIODevice::ReadOnly));
            for (auto value :
                 QJsonDocument::fromJson(file.readAll()).object()["profiles"].toArray())
                if (value.toObject()["host"].toString() == "vps.example.net")
                    foundOriginal = true;
        }
        QVERIFY(foundOriginal);
    }

    void legacySingleConnectionIsPreservedWithoutAutoselection() {
        Profile cabin;
        cabin.id = "existing-cabin";
        cabin.name = "Cabin";
        cabin.host = "cabin.example.net";
        cabin.user = "test";
        QString path = directory->path() + "/LinFXP/LinFXP/state.json";
        QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
        QFile state(path);
        QVERIFY(state.open(QIODevice::WriteOnly));
        QByteArray original = QJsonDocument(QJsonObject{{"profiles", QJsonArray{cabin.json()}},
                                                        {"jobs", QJsonArray{}}})
                                  .toJson();
        QCOMPARE(state.write(original), original.size());
        state.close();
        Window window;
        window.timer.stop();
        QCOMPARE(window.profiles.size(), 1);
        QCOMPARE(window.profiles.front().host, "cabin.example.net");
        QCOMPARE(window.left.profile->currentData().toString(), QString{});
        QCOMPARE(window.right.profile->currentData().toString(), QString{});
        QVERIFY(window.left.profile->findData(cabin.id) > 0);
        QVERIFY(window.right.profile->findData(cabin.id) > 0);
        QVERIFY(state.open(QIODevice::ReadOnly));
        QCOMPARE(state.readAll(), original);
    }

    void demoDoesNotWriteProfiles() {
        Window window;
        window.timer.stop();
        enterProfile(window, window.left, false, "Real VPS", "real.example.net");
        QFile state(window.configPath);
        QVERIFY(state.open(QIODevice::ReadOnly));
        QByteArray before = state.readAll();
        state.close();
        window.demo();
        QVERIFY(state.open(QIODevice::ReadOnly));
        QCOMPARE(state.readAll(), before);
    }

    void compareListingsByExactNameOnly() {
        Window window;
        window.timer.stop();
        window.left.loadedPath = "/source";
        window.right.loadedPath = "/destination";
        window.displayDirectory(window.left,
                                {{"shared", 10, 1, SSH_FILEXFER_TYPE_REGULAR},
                                 {"folder", 0, 1, SSH_FILEXFER_TYPE_DIRECTORY},
                                 {"Source only", 3, 1, SSH_FILEXFER_TYPE_REGULAR},
                                 {"Case", 4, 1, SSH_FILEXFER_TYPE_REGULAR},
                                 {QString::fromUtf8("café.txt"), 5, 1, SSH_FILEXFER_TYPE_REGULAR}});
        window.displayDirectory(
            window.right, {{"shared", 999, 99, SSH_FILEXFER_TYPE_DIRECTORY},
                           {"folder", 500, 99, SSH_FILEXFER_TYPE_REGULAR},
                           {"Destination only", 3, 1, SSH_FILEXFER_TYPE_REGULAR},
                           {"case", 4, 1, SSH_FILEXFER_TYPE_REGULAR},
                           {QString::fromUtf8("café.txt"), 20, 99, SSH_FILEXFER_TYPE_REGULAR}});
        auto compare = window.findChild<QPushButton *>("compareDirectories");
        QVERIFY(compare);
        compare->click();
        QVERIFY(window.comparisonActive);
        QVERIFY(window.statusBar()->currentMessage().contains("2 left-only, 2 right-only"));
        for (auto pane : {&window.left, &window.right}) {
            pane->tree->sortItems(1, Qt::DescendingOrder);
            for (int row = 0; row < pane->tree->topLevelItemCount(); ++row) {
                auto item = pane->tree->topLevelItem(row);
                bool unique = item->text(0).contains("only") ||
                              item->text(0).compare("case", Qt::CaseInsensitive) == 0;
                for (int column = 0; column < 3; ++column)
                    QCOMPARE(item->data(column, Qt::BackgroundRole).isValid(), unique);
                int index = item->data(0, Qt::UserRole).toInt();
                QCOMPARE(pane->entries[index].name, item->text(0));
            }
        }
        compare->click();
        QVERIFY(window.statusBar()->currentMessage().contains("2 left-only, 2 right-only"));
        window.displayDirectory(window.right, {});
        QVERIFY(!window.comparisonActive);
        for (int row = 0; row < window.left.tree->topLevelItemCount(); ++row)
            QVERIFY(!window.left.tree->topLevelItem(row)->data(0, Qt::BackgroundRole).isValid());
        compare->click();
        QVERIFY(window.statusBar()->currentMessage().contains("5 left-only, 0 right-only"));
        window.profileChanged(window.left);
        QVERIFY(!window.comparisonActive);
    }

    void comparisonRequiresLoadedIdleListingsAndHandlesEmptyDirectories() {
        Window window;
        window.timer.stop();
        window.compareDirectories();
        QVERIFY(!window.comparisonActive);
        window.left.loadedPath = "/empty-source";
        window.right.loadedPath = "/empty-destination";
        window.compareDirectories();
        QVERIFY(window.comparisonActive);
        QVERIFY(window.statusBar()->currentMessage().contains("0 left-only, 0 right-only"));
        window.left.busy = true;
        window.compareDirectories();
        QVERIFY(!window.comparisonActive);
        window.left.busy = false;
        window.right.busy = true;
        window.compareDirectories();
        QVERIFY(!window.comparisonActive);
        window.right.busy = false;
    }

    void directoryMetadataStaysAtRightEdgeWhileNameExpands() {
        Window window;
        window.timer.stop();
        window.show();
        QApplication::processEvents();
        for (auto pane : {&window.left, &window.right}) {
            window.displayDirectory(
                *pane, {{QString(100, 'x'), 1024, 1700000100, SSH_FILEXFER_TYPE_REGULAR}});
            auto header = pane->tree->header();
            QVERIFY(!header->stretchLastSection());
            QCOMPARE(header->sectionResizeMode(0), QHeaderView::Interactive);
            for (int column : {1, 2}) {
                QCOMPARE(header->sectionResizeMode(column), QHeaderView::Interactive);
                QVERIFY(pane->tree->headerItem()->textAlignment(column) & Qt::AlignRight);
                QVERIFY(pane->tree->topLevelItem(0)->textAlignment(column) & Qt::AlignRight);
            }
            int nameWidth = header->sectionSize(0);
            header->resizeSection(1, header->sectionSize(1) + 20);
            QApplication::processEvents();
            QCOMPARE(header->sectionSize(0), nameWidth - 20);
        }
        int sourceNameWidth = window.left.tree->columnWidth(0);
        int destinationNameWidth = window.right.tree->columnWidth(0);
        window.resize(window.width() + 400, window.height());
        QApplication::processEvents();
        QVERIFY(window.left.tree->columnWidth(0) > sourceNameWidth);
        QVERIFY(window.right.tree->columnWidth(0) > destinationNameWidth);
        for (auto pane : {&window.left, &window.right}) {
            auto header = pane->tree->header();
            QCOMPARE(header->sectionViewportPosition(2) + header->sectionSize(2),
                     pane->tree->viewport()->width());
        }
    }

    void queueWidthsFitAndRespectManualResizing() {
        Window window;
        window.timer.stop();
        queueFixture(window);
        window.show();
        QApplication::processEvents();
        auto tree = window.queue;
        auto header = tree->header();
        QVERIFY(!header->stretchLastSection());
        for (int column = 0; column < tree->columnCount(); ++column)
            QCOMPARE(header->sectionResizeMode(column), QHeaderView::Interactive);
        QCOMPARE(header->length(), tree->viewport()->width());
        QCOMPARE(tree->topLevelItem(0)->toolTip(0), "folder/a.txt");
        QCOMPARE(tree->topLevelItem(0)->text(1), "VPS → Cabin");
        int oldName = tree->columnWidth(0);
        int oldMethod = tree->columnWidth(5);
        window.resize(window.width() + 300, window.height());
        QApplication::processEvents();
        QCOMPARE(tree->columnWidth(0), oldName + 300);
        QCOMPARE(tree->columnWidth(5), oldMethod);
        for (int column : {1, 0}) {
            int width = header->sectionSize(column);
            QPoint handle(header->sectionViewportPosition(column) + width - 1,
                          header->height() / 2);
            QPoint end = handle - QPoint(20, 0);
            QTest::mousePress(header->viewport(), Qt::LeftButton, Qt::NoModifier, handle);
            QTest::mouseMove(header->viewport(), end);
            QTest::mouseRelease(header->viewport(), Qt::LeftButton, Qt::NoModifier, end);
            QCOMPARE(header->sectionViewportPosition(column) + header->sectionSize(column),
                     end.x() + 1);
            window.renderQueue();
            QCOMPARE(header->sectionSize(column), width - 20);
        }
        QTimer::singleShot(0, &window, [] {
            auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            Q_ASSERT(menu);
            menu->actions().first()->trigger();
            menu->close();
        });
        header->customContextMenuRequested(QPoint(20, 5));
        QCOMPARE(header->length(), tree->viewport()->width());
        QCOMPARE(tree->columnWidth(0), oldName + 300);
    }

    void rightClickQueuesFromEitherPaneAndRefreshesBothTargets() {
        Window window;
        window.timer.stop();
        const QString a = directory->path() + "/a", b = directory->path() + "/b";
        for (const auto &path : {a, b}) {
            QVERIFY(QDir().mkpath(path));
            QFile file(path + "/" + path.right(1) + ".txt");
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("test");
        }
        for (auto pane : {&window.left, &window.right}) {
            pane->profile->setCurrentIndex(pane->profile->findData("__local__"));
            window.browse(*pane, pane == &window.left ? a : b);
        }
        QTRY_COMPARE(window.tasks, 0);
        window.show();
        QApplication::processEvents();
        for (auto pane : {&window.left, &window.right}) {
            auto tree = pane->tree;
            QTimer::singleShot(0, &window, [&] {
                auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                Q_ASSERT(menu);
                auto close = qScopeGuard([menu] { menu->close(); });
                auto enqueue = menu->findChild<QAction *>("contextQueue");
                QVERIFY(enqueue && enqueue->isEnabled());
                QCOMPARE(enqueue->text(), "Queue selected");
                enqueue->trigger();
            });
            tree->customContextMenuRequested(tree->visualItemRect(tree->topLevelItem(0)).center());
            QTRY_COMPARE(window.tasks, 0);
            auto job = window.jobs.last().toObject();
            QCOMPARE(job["source_directory"].toString(), pane->loadedPath);
            QCOMPARE(job["destination"].toString(), window.otherPane(*pane).loadedPath);
            QCOMPARE(window.queuedSourceItems(*pane).size(), 1);
        }
        QCOMPARE(window.jobs.size(), 2);
        QCOMPARE(window.activePane, &window.right);
        QVERIFY(window.queueAddButton->text().contains("←"));
        window.startQueue();
        QTRY_COMPARE(window.tasks, 0);
        for (auto pane : {&window.left, &window.right}) {
            QCOMPARE(pane->tree->topLevelItemCount(), 2);
            QVERIFY(QFile::exists(pane->loadedPath + "/a.txt"));
            QVERIFY(QFile::exists(pane->loadedPath + "/b.txt"));
        }
    }

    void savedSessionReopensFoldersWithoutChangingQueue() {
        const auto a = directory->path() + "/one", b = directory->path() + "/two";
        QVERIFY(QDir().mkpath(a));
        QVERIFY(QDir().mkpath(b));
        QJsonArray jobs;
        {
            Window window;
            window.timer.stop();
            queueFixture(window);
            jobs = window.jobs;
            for (auto pane : {&window.left, &window.right}) {
                pane->profile->setCurrentIndex(pane->profile->findData("__local__"));
                window.browse(*pane, pane == &window.left ? a : b);
            }
            QTRY_COMPARE(window.tasks, 0);
            QTimer::singleShot(0, &window, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                Q_ASSERT(dialog);
                auto close = qScopeGuard([dialog] { dialog->reject(); });
                auto store = dialog->findChild<QPushButton *>("saveSession");
                QVERIFY(!store->isEnabled());
                dialog->findChild<QLineEdit *>("sessionName")->setText("Regular pair");
                QVERIFY(store->isEnabled());
                store->click();
                QCOMPARE(dialog->findChild<QListWidget *>("savedSessions")->count(), 1);
            });
            window.sessionsButton->click();
            QCOMPARE(window.sessions.value("Regular pair").toObject().size(), 4);
            window.left.profile->setCurrentIndex(-1);
            window.right.profile->setCurrentIndex(-1);
        }
        Window reopened;
        reopened.timer.stop();
        QCOMPARE(reopened.sessions.size(), 1);
        QVERIFY(reopened.left.loadedPath.isEmpty());
        QTimer::singleShot(0, &reopened, [] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            Q_ASSERT(dialog);
            dialog->findChild<QPushButton *>("openSession")->click();
        });
        reopened.sessionsButton->click();
        QTRY_COMPARE(reopened.tasks, 0);
        QCOMPARE(reopened.left.loadedPath, a);
        QCOMPARE(reopened.right.loadedPath, b);
        QCOMPARE(reopened.jobs, jobs);
        for (auto pane : {&reopened.left, &reopened.right}) {
            int generation = pane->generation;
            QTimer::singleShot(0, &reopened, [] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                Q_ASSERT(dialog);
                dialog->reject();
                QCOMPARE(dialog->objectName(), "connectionsDialog");
            });
            pane->profile->setCurrentIndex(pane->profile->findData("__manage__"));
            QCOMPARE(pane->generation, generation);
            QVERIFY(pane->ready());
        }
    }

    void foldersFirstKeepsEachPanesSortAndSelection() {
        Window window;
        window.timer.stop();
        const QVector<Entry> entries{{"alpha", 0, 40, SSH_FILEXFER_TYPE_REGULAR},
                                     {"bravo", 0, 30, SSH_FILEXFER_TYPE_DIRECTORY},
                                     {"charlie", 5, 20, SSH_FILEXFER_TYPE_REGULAR},
                                     {"delta", 0, 10, SSH_FILEXFER_TYPE_DIRECTORY}};
        for (auto pane : {&window.left, &window.right}) {
            window.displayDirectory(*pane, entries);
            pane->tree->topLevelItem(0)->setSelected(true);
        }
        auto left = window.left.tree;
        auto right = window.right.tree;
        right->sortItems(2, Qt::DescendingOrder);
        auto names = [](FileList *tree) {
            QStringList result;
            for (int i = 0; i < tree->topLevelItemCount(); ++i)
                result.append(tree->topLevelItem(i)->text(0));
            return result;
        };
        auto toggle = [](Window &target, QDialogButtonBox::StandardButton action) {
            QTimer::singleShot(0, &target, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                Q_ASSERT(dialog);
                auto close = qScopeGuard([dialog] { dialog->reject(); });
                auto option = dialog->findChild<QCheckBox *>("foldersFirst");
                QVERIFY(option);
                QCOMPARE(option->isChecked(), target.foldersFirst);
                option->click();
                close.dismiss();
                dialog->findChild<QDialogButtonBox *>()->button(action)->click();
            });
            target.settingsButton->click();
        };
        const QStringList mixed{"alpha", "bravo", "charlie", "delta"};
        const QStringList grouped{"bravo", "delta", "alpha", "charlie"};
        const QStringList reversed{"delta", "bravo", "charlie", "alpha"};
        QCOMPARE(names(left), mixed);
        toggle(window, QDialogButtonBox::Cancel);
        QCOMPARE(names(left), mixed);
        toggle(window, QDialogButtonBox::Save);
        QCOMPARE(names(left), grouped);
        QCOMPARE(names(right), grouped);
        QCOMPARE(right->sortColumn(), 2);
        QCOMPARE(right->header()->sortIndicatorOrder(), Qt::DescendingOrder);
        for (auto tree : {left, right}) {
            QCOMPARE(tree->selectedItems().size(), 1);
            QCOMPARE(tree->selectedItems().first()->text(0), "alpha");
            for (int column : {0, 1, 2}) {
                tree->sortItems(column, Qt::AscendingOrder);
                QCOMPARE(names(tree), column == 2 ? reversed : grouped);
                tree->sortItems(column, Qt::DescendingOrder);
                QCOMPARE(names(tree), column == 2 ? grouped : reversed);
            }
        }
        Window reopened;
        reopened.timer.stop();
        reopened.displayDirectory(reopened.left, entries);
        QCOMPARE(names(reopened.left.tree), grouped);
        toggle(reopened, QDialogButtonBox::Save);
        QCOMPARE(names(reopened.left.tree), mixed);
    }

    void directoryHeadersSortRawValuesAndReverse() {
        Window window;
        window.timer.stop();
        window.show();
        QVector<Entry> entries{{"zeta", 2048, 1700000300, SSH_FILEXFER_TYPE_REGULAR},
                               {"alpha", 10240, 1700000100, SSH_FILEXFER_TYPE_REGULAR},
                               {"beta", 100, 1700000200, SSH_FILEXFER_TYPE_REGULAR}};
        for (auto pane : {&window.left, &window.right}) {
            window.displayDirectory(*pane, entries);
            QCOMPARE(pane->tree->topLevelItem(0)->text(0), "alpha");
            auto header = pane->tree->header();
            for (int column : {0, 1, 2}) {
                auto click = [&] {
                    QTest::mouseClick(header->viewport(), Qt::LeftButton, Qt::NoModifier,
                                      QPoint(header->sectionViewportPosition(column) +
                                                 header->sectionSize(column) / 2,
                                             header->height() / 2));
                };
                click();
                auto firstOrder = header->sortIndicatorOrder();
                QCOMPARE(header->sortIndicatorSection(), column);
                QString first = column == 1 ? "beta" : "alpha",
                        last = column == 1 ? "alpha" : "zeta";
                QCOMPARE(pane->tree->topLevelItem(0)->text(0),
                         firstOrder == Qt::AscendingOrder ? first : last);
                click();
                QVERIFY(header->sortIndicatorOrder() != firstOrder);
                QCOMPARE(pane->tree->topLevelItem(0)->text(0),
                         firstOrder == Qt::AscendingOrder ? last : first);
                int entryIndex = pane->tree->topLevelItem(0)->data(0, Qt::UserRole).toInt();
                QCOMPARE(pane->entries[entryIndex].name, pane->tree->topLevelItem(0)->text(0));
                window.displayDirectory(*pane, entries);
                QCOMPARE(header->sortIndicatorSection(), column);
                QCOMPARE(pane->tree->topLevelItem(0)->text(0),
                         firstOrder == Qt::AscendingOrder ? last : first);
            }
        }
    }

    void foldersShowIndividualFilesAndRemoveOnlySelectedOnes() {
        Window window;
        window.timer.stop();
        queueFixture(window);
        QCOMPARE(window.jobs.size(), 1);
        QCOMPARE(window.queue->topLevelItemCount(), 3);
        QCOMPARE(window.queue->topLevelItem(1)->text(0), "folder/sub/b.txt");
        window.queue->topLevelItem(0)->setSelected(true);
        window.queue->topLevelItem(2)->setSelected(true);
        window.findChild<QPushButton *>("removeQueueItems")->click();
        QCOMPARE(window.queue->topLevelItemCount(), 1);
        QCOMPARE(window.queue->topLevelItem(0)->text(0), "folder/sub/b.txt");
        QCOMPARE(window.jobs[0].toObject()["files"].toArray().size(), 1);
        QCOMPARE(window.queue->selectedItems().size(), 0);
        {
            Window reopened;
            reopened.timer.stop();
            QCOMPARE(reopened.queue->topLevelItemCount(), 1);
            QCOMPARE(reopened.queue->topLevelItem(0)->text(0), "folder/sub/b.txt");
        }
        window.queue->topLevelItem(0)->setSelected(true);
        window.removeSelected();
        QCOMPARE(window.jobs.size(), 0);
        QCOMPARE(window.queue->topLevelItemCount(), 0);
    }

    void paneActionsAndDeleteConfirmation() {
        const QString path = directory->path() + "/actions";
        QVERIFY(QDir().mkpath(path));
        QFile file(path + "/report.final.txt");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("keep until confirmed");
        file.close();
        Window window;
        window.timer.stop();
        window.restoreSession({{"left_profile", "__local__"},
                               {"left_path", path},
                               {"right_profile", "__local__"},
                               {"right_path", path}});
        window.show();
        QTRY_VERIFY(window.left.ready() && window.right.ready());
        auto tree = window.right.tree;
        tree->setFocus();
        tree->setCurrentItem(tree->topLevelItem(0));
        QTRY_VERIFY(tree->hasFocus());
        auto actions = [&](bool onItem) {
            QMenu menu;
            window.directoryActions(menu, window.right, onItem);
            QStringList result;
            for (auto action : menu.actions())
                if (!action->isSeparator())
                    result.append(action->text());
            return result;
        };
        QCOMPARE(actions(false), QStringList({"New folder…", "Select all", "Invert selection",
                                              "Show hidden files"}));
        QCOMPARE(actions(true),
                 QStringList({"Queue selected", "New folder…", "Rename", "Delete…", "Select all",
                              "Invert selection", "Show hidden files"}));
        QTest::keyClick(tree, Qt::Key_F2);
        auto editor = tree->findChild<QLineEdit *>();
        QVERIFY(editor);
        QTRY_COMPARE(editor->selectedText(), "report.final");
        QTest::keyClick(editor, Qt::Key_Delete);
        QCOMPARE(editor->text(), ".txt");
        QTest::keyClick(editor, Qt::Key_Escape);
        QTRY_VERIFY(tree->hasFocus());
        QVERIFY(file.exists());
        QTest::keyClick(tree, Qt::Key_F2);
        auto rename = qobject_cast<QLineEdit *>(QApplication::focusWidget());
        QVERIFY(rename);
        rename->setText("renamed.txt");
        QTest::keyClick(rename, Qt::Key_Return);
        QTRY_COMPARE(window.tasks, 0);
        QVERIFY(!file.exists());
        QVERIFY(QFile::exists(path + "/renamed.txt"));
        QCOMPARE(window.left.tree->topLevelItem(0)->text(0), "renamed.txt");
        QCOMPARE(tree->selectedItems().size(), 1);
        QCOMPARE(tree->selectedItems().first()->text(0), "renamed.txt");

        QTimer::singleShot(0, &window, [] {
            auto input = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            Q_ASSERT(input);
            input->setTextValue("new.folder");
            input->accept();
        });
        QTest::keyClick(tree, Qt::Key_N, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_COMPARE(window.tasks, 0);
        QVERIFY(QDir(path + "/new.folder").exists());
        QCOMPARE(tree->selectedItems().size(), 1);
        QCOMPARE(tree->selectedItems().first()->text(0), "new.folder");
        // The offscreen plugin doesn't reactivate the parent after a modal dialog.
        window.activateWindow();
        tree->setFocus();
        QTRY_VERIFY_WITH_TIMEOUT(tree->hasFocus(), 500);
        QTest::keyClick(tree, Qt::Key_I, Qt::ControlModifier);
        QCOMPARE(tree->selectedItems().size(), 1);
        QCOMPARE(tree->selectedItems().first()->text(0), "renamed.txt");
        QTest::keyClick(tree, Qt::Key_A, Qt::ControlModifier);
        QCOMPARE(tree->selectedItems().size(), 2);
        QVERIFY(!actions(true).contains("Rename"));
        auto confirm = [&](bool accept) {
            window.activateWindow();
            tree->setFocus();
            QTRY_VERIFY_WITH_TIMEOUT(tree->hasFocus(), 500);
            bool shown = false;
            QTimer::singleShot(0, &window, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                Q_ASSERT(dialog);
                auto close = qScopeGuard([dialog] { dialog->reject(); });
                shown = true;
                QCOMPARE(dialog->objectName(), "confirmDelete");
                QCOMPARE(dialog->findChild<QListWidget *>()->count(), 2);
                auto buttons = dialog->findChild<QDialogButtonBox *>();
                QVERIFY(buttons->button(QDialogButtonBox::Cancel)->isDefault());
                QString text;
                for (auto label : dialog->findChildren<QLabel *>())
                    text += label->text();
                QVERIFY(text.contains(path));
                QVERIFY(text.contains("This computer"));
                QVERIFY(text.contains("hidden files"));
                close.dismiss();
                if (accept)
                    dialog->findChild<QPushButton *>("confirmDeleteButton")->click();
                else
                    buttons->button(QDialogButtonBox::Cancel)->click();
            });
            QTest::keyClick(tree, Qt::Key_Delete);
            QVERIFY(shown);
        };
        confirm(false);
        QCOMPARE(window.tasks, 0);
        QVERIFY(QFile::exists(path + "/renamed.txt"));
        QVERIFY(QDir(path + "/new.folder").exists());
        confirm(true);
        QTRY_COMPARE(window.tasks, 0);
        QVERIFY(!QFile::exists(path + "/renamed.txt"));
        QVERIFY(!QDir(path + "/new.folder").exists());
        QCOMPARE(tree->topLevelItemCount(), 0);
        QCOMPARE(window.left.tree->topLevelItemCount(), 0);
        QVERIFY(QDir().mkpath(path + "/subfolder"));
        window.activateWindow();
        tree->setFocus();
        QTRY_VERIFY_WITH_TIMEOUT(tree->hasFocus(), 500);
        QTest::keyClick(tree, Qt::Key_F5);
        QTRY_COMPARE(tree->topLevelItemCount(), 1);
        tree->setCurrentItem(tree->topLevelItem(0));
        QTest::keyClick(tree, Qt::Key_Return);
        QTRY_COMPARE(window.right.loadedPath, path + "/subfolder");
    }

    void localFileOperationsRespectBoundaries() {
        const auto root = directory->path();
        Connection c(Profile::thisComputer(), {});
        c.createFolder(root, "safe");
        c.createFolder(root, "remove");
        c.createFolder(root + "/remove", ".hidden");
        QVERIFY(QFile::link(root + "/safe", root + "/remove/link"));
        QVERIFY_EXCEPTION_THROWN(c.createFolder(root, "../escape"), std::runtime_error);
        QVERIFY_EXCEPTION_THROWN(c.renameEntry(root, "remove", "safe"), std::runtime_error);
        QVERIFY_EXCEPTION_THROWN(c.renameEntry(root, "safe", "nested/name"), std::runtime_error);
        QVERIFY_EXCEPTION_THROWN(c.deleteEntries(root, {{"..", 0, 0, SSH_FILEXFER_TYPE_DIRECTORY}}),
                                 std::runtime_error);
        c.renameEntry(root, "remove", "renamed");
        c.deleteEntries(root, {{"renamed", 0, 0, SSH_FILEXFER_TYPE_DIRECTORY}});
        QVERIFY(QDir(root + "/safe").exists());
        QVERIFY(!QDir(root + "/renamed").exists());
    }

    void testUnsavedConnection() {
        if (!qEnvironmentVariableIsSet("LINFXP_TEST_CLOSED_PORT"))
            QSKIP("This integration check is invoked by the localhost SSH test suite");
        Window window;
        window.timer.stop();
        QTimer::singleShot(0, &window, [&] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            Q_ASSERT(dialog);
            auto close = qScopeGuard([dialog] { dialog->reject(); });
            auto test = dialog->findChild<QPushButton *>("testConnection");
            auto result = dialog->findChild<QLabel *>("connectionTestResult");
            auto port = dialog->findChild<QSpinBox *>("connectionPort");
            auto secret = dialog->findChild<QLineEdit *>("connectionSecret");
            auto save = dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save);
            QVERIFY(test && result && port && secret && save);
            test->click();
            QCOMPARE(window.tasks, 0);
            QVERIFY(result->text().contains("hostname"));

            dialog->findChild<QLineEdit *>("connectionHost")->setText("127.0.0.1");
            dialog->findChild<QLineEdit *>("connectionUser")->setText("test");
            port->setValue(qEnvironmentVariableIntValue("LINFXP_TEST_PORT"));
            secret->setText("wrong-password");
            bool verified = false;
            QTimer verifyHost;
            connect(&verifyHost, &QTimer::timeout, dialog, [&] {
                auto prompt = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (!prompt)
                    return;
                verified = prompt->parentWidget() == dialog &&
                           prompt->windowTitle() == "Verify SSH host key" &&
                           prompt->text().contains("127.0.0.1:" + QString::number(port->value()));
                if (verified)
                    prompt->button(QMessageBox::Yes)->click();
                else
                    prompt->reject();
            });
            verifyHost.start(10);
            test->click();
            QVERIFY(!test->isEnabled() && !save->isEnabled());
            QTRY_COMPARE(window.tasks, 0);
            verifyHost.stop();
            QVERIFY(verified);
            QVERIFY(result->text().contains("Authentication failed"));
            QVERIFY(!result->text().contains(secret->text()));
            QVERIFY(test->isEnabled() && save->isEnabled());

            secret->setText("test-secret");
            QVERIFY(result->isHidden());
            test->click();
            QTRY_COMPARE(window.tasks, 0);
            QVERIFY(result->isVisible());
            QVERIFY(result->text().contains("successful"));
            QVERIFY(window.profiles.isEmpty());

            port->setValue(qEnvironmentVariableIntValue("LINFXP_TEST_CLOSED_PORT"));
            QVERIFY(result->isHidden());
            test->click();
            QTRY_COMPARE(window.tasks, 0);
            QVERIFY(result->text().startsWith("Connection failed: "));
            QVERIFY(!result->text().contains("Authentication failed"));
            // Closing the editor while a retry is running must be safe.
            test->click();
        });
        window.editProfile();
        QTRY_COMPARE(window.tasks, 0);
        QVERIFY(window.profiles.isEmpty());
        QVERIFY(!QFile::exists(window.configPath));
    }

    void sftpFileOperations() {
        if (!qEnvironmentVariableIsSet("LINFXP_TEST_PORT"))
            QSKIP("This integration check is invoked by the localhost SSH test suite");
        Profile server;
        server.host = "127.0.0.1";
        server.user = "test";
        server.secret = "test-secret";
        server.port = qEnvironmentVariableIntValue("LINFXP_TEST_PORT");
        Connection c(server, [](const QString &, const QString &) { return false; });
        const QString root = "/manage-test";
        c.createFolder(root, "new");
        c.renameEntry(root, "new", "renamed");
        c.renameEntry(root, "sample.txt", "report.txt");
        QVERIFY_EXCEPTION_THROWN(c.renameEntry(root, "report.txt", "renamed"), std::runtime_error);
        const auto entries = c.list(root);
        QCOMPARE(entries.size(), 3);
        c.deleteEntries(root, entries);
        QVERIFY(c.list(root).isEmpty());
    }

    void contextMenusAndSimplifiedLabels() {
        Window window;
        window.timer.stop();
        int connectButtons = 0;
        for (auto button : window.findChildren<QPushButton *>()) {
            QVERIFY(button->text() != "Open");
            connectButtons += button->text() == "Connect";
        }
        QCOMPARE(connectButtons, 2);
        for (auto label : window.findChildren<QLabel *>()) {
            QVERIFY(!label->text().contains("Choose This computer or a saved server"));
            QVERIFY(!label->text().contains("Add your VPS and cabin"));
        }
        QVERIFY(!window.statusBar()->currentMessage().contains("cabin"));
        QMenu emptySource, emptyQueue;
        window.directoryActions(emptySource, window.left);
        window.queueActions(emptyQueue);
        QVERIFY(!emptySource.findChild<QAction *>("contextQueue"));
        QVERIFY(!emptySource.findChild<QAction *>("contextDequeueSource"));
        QVERIFY(!emptyQueue.findChild<QAction *>("contextDequeue")->isEnabled());
        queueFixture(window);
        window.queue->topLevelItem(0)->setSelected(true);
        window.queue->topLevelItem(2)->setSelected(true);
        QMenu menu;
        window.queueActions(menu);
        menu.findChild<QAction *>("contextCopyDestinations")->trigger();
        QCOMPARE(QApplication::clipboard()->text(),
                 QString("/downloads/folder/a.txt\n/downloads/folder/sub/c.txt"));
        menu.findChild<QAction *>("contextDequeue")->trigger();
        QCOMPARE(window.queue->topLevelItemCount(), 1);
        QCOMPARE(window.queue->topLevelItem(0)->text(0), "folder/sub/b.txt");
    }

    void sourceDequeueMatchesPathsFoldersAndSourceConnection() {
        Window window;
        window.timer.stop();
        auto to = queueFixture(window);
        window.left.profile->setCurrentIndex(window.left.profile->findData("source"));
        auto from = window.selectedProfile(window.left);
        window.left.loadedProfile = from.id;
        window.left.loadedPath = "/folder/sub";
        window.left.path->setText(window.left.loadedPath);
        window.displayDirectory(window.left, {{"b.txt", 1, 1, SSH_FILEXFER_TYPE_REGULAR}});
        // Identical names on another server must never be dequeued.
        auto other = from;
        other.id = "other-source";
        other.host = "other.example.net";
        window.queueManifest(manifest(), other, to, "/other", "other source");
        window.left.tree->topLevelItem(0)->setSelected(true);
        QMenu single;
        window.directoryActions(single, window.left);
        auto dequeue = single.findChild<QAction *>("contextDequeueSource");
        QVERIFY(dequeue->isEnabled());
        QVERIFY(!single.findChild<QAction *>("contextCopyPaths"));
        dequeue->trigger();
        QCOMPARE(window.jobs.size(), 2);
        QCOMPARE(window.jobs[0].toObject()["files"].toArray().size(), 2);
        QCOMPARE(window.jobs[1].toObject()["files"].toArray().size(), 3);
        window.left.loadedPath = "/";
        window.left.path->setText("/");
        window.displayDirectory(window.left, {{"folder", 0, 1, SSH_FILEXFER_TYPE_DIRECTORY}});
        window.left.tree->topLevelItem(0)->setSelected(true);
        QCOMPARE(window.queuedSourceItems(window.left).size(), 2);
        window.left.path->setText("/unopened");
        QVERIFY(window.queuedSourceItems(window.left).isEmpty());
        window.left.path->setText("/");
        window.dequeueSourceSelection(window.left);
        QCOMPARE(window.jobs.size(), 1);
        QCOMPARE(window.jobs[0].toObject()["source_profile"].toObject()["id"].toString(), other.id);
        window.jobs = {};
        window.renderQueue();
        QJsonObject emptyFolder{{"files", QJsonArray{}}, {"directories", QJsonArray{"folder"}}};
        window.queueManifest(emptyFolder, from, to, "/downloads", "empty folder", "/");
        QCOMPARE(window.queuedSourceItems(window.left).size(), 1);
        window.dequeueSourceSelection(window.left);
        QVERIFY(window.jobs.isEmpty());
    }

    void rightClickPreservesSelectionAndTargetsUnselectedRows() {
        Window window;
        window.timer.stop();
        queueFixture(window);
        window.show();
        QApplication::processEvents();
        auto tree = window.queue;
        tree->topLevelItem(0)->setSelected(true);
        tree->topLevelItem(1)->setSelected(true);
        auto request = [&](int row, int selectedCount) {
            QTimer::singleShot(0, &window, [&, selectedCount] {
                auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                Q_ASSERT(menu);
                auto close = qScopeGuard([menu] { menu->close(); });
                QCOMPARE(tree->selectedItems().size(), selectedCount);
            });
            tree->customContextMenuRequested(
                tree->visualItemRect(tree->topLevelItem(row)).center());
        };
        request(1, 2);
        request(2, 1);
        QCOMPARE(tree->selectedItems().first(), tree->topLevelItem(2));
    }

    void individualProgressAndTerminalRemovalKeepStableIndices() {
        Window window;
        window.timer.stop();
        queueFixture(window);
        auto job = window.jobs[0].toObject();
        job["state"] = "Running";
        job["status"] = QJsonObject{{"completed", QJsonArray{"0"}},
                                    {"current", "folder/sub/b.txt"},
                                    {"offsets", QJsonObject{{"1", 1024}}}};
        window.jobs[0] = job;
        window.renderQueue();
        QCOMPARE(window.queue->topLevelItem(0)->text(2), "Completed");
        QCOMPARE(window.queue->topLevelItem(1)->text(2), "Running");
        QCOMPARE(window.queue->topLevelItem(2)->text(2), "Remote queue");
        QCOMPARE(window.queue->topLevelItem(1)->data(3, Qt::UserRole).toInt(), 500);
        job["state"] = "Failed";
        window.jobs[0] = job;
        window.renderQueue();
        window.queue->topLevelItem(1)->setSelected(true);
        window.removeSelected();
        QCOMPARE(window.queue->topLevelItemCount(), 2);
        QCOMPARE(window.jobs[0].toObject()["files"].toArray().size(), 3);
        QVERIFY(window.jobs[0].toObject()["removed_files"].toArray().contains(1));
        QCOMPARE(window.queue->topLevelItem(1)->data(0, Qt::UserRole + 1).toInt(), 2);
    }

    void destinationRefreshWaitsForAllSubmittedBatchesAndBrowsing() {
        Window window;
        window.timer.stop();
        Profile to = queueFixture(window);
        auto first = window.jobs[0].toObject();
        first["state"] = "Running";
        window.jobs[0] = first;
        auto second = first;
        second["id"] = "other-batch";
        window.jobs.append(second);
        window.right.loadedPath = "/downloads";
        window.right.busy = true;
        window.applyStatuses({{first["id"].toString(), QJsonObject{{"state", "Completed"}}}});
        QVERIFY(window.right.refreshPending);
        QVERIFY(!window.destinationRefreshReady(window.right));
        window.right.busy = false;
        QVERIFY(!window.destinationRefreshReady(window.right));
        window.right.busy = true;
        window.applyStatuses({{"other-batch", QJsonObject{{"state", "Completed"}}}});
        QVERIFY(!window.destinationRefreshReady(window.right));
        window.right.busy = false;
        QVERIFY(window.destinationRefreshReady(window.right));
        window.right.profile->setCurrentIndex(-1);
        QVERIFY(!window.right.refreshPending);
        QVERIFY(!window.destinationRefreshReady(window.right));
    }

    void destinationAutoRefreshLoadsLocalSftp() {
        if (!qEnvironmentVariableIsSet("LINFXP_TEST_PORT"))
            QSKIP("This integration check is invoked by the localhost SSH test suite");
        Window window;
        window.timer.stop();
        Profile to;
        to.id = "localhost";
        to.name = "Local test";
        to.host = "127.0.0.1";
        to.user = "test";
        to.secret = "test-secret";
        to.port = qEnvironmentVariableIntValue("LINFXP_TEST_PORT");
        window.profiles = {to};
        window.refreshProfiles(&window.right, to.id);
        window.right.loadedProfile = to.id;
        window.right.loadedPath = "/";
        window.right.path->setText("/");
        new QTreeWidgetItem(window.right.tree, {"Stale listing"});
        window.queueManifest(manifest(), {}, to, "/", "folder");
        auto job = window.jobs[0].toObject();
        job["state"] = "Running";
        window.jobs[0] = job;
        window.applyStatuses({{job["id"].toString(), QJsonObject{{"state", "Completed"}}}});
        QVERIFY(window.right.busy);
        QTRY_VERIFY_WITH_TIMEOUT(!window.right.busy, 10000);
        QVERIFY2(window.right.tree->findItems("autorefresh-proof.bin", Qt::MatchExactly).size() ==
                     1,
                 qPrintable(window.right.info->text()));
        QVERIFY(window.right.tree->findItems("Stale listing", Qt::MatchExactly).isEmpty());
        QVERIFY(!window.right.refreshPending);
        QCOMPARE(window.tasks, 0);
    }

    void reopenedSftpSessionCanDownloadFromRight() {
        if (!qEnvironmentVariableIsSet("LINFXP_TEST_PORT"))
            QSKIP("This integration check is invoked by the localhost SSH test suite");
        Window window;
        window.timer.stop();
        Profile server;
        server.id = "localhost";
        server.name = "Local test";
        server.host = "127.0.0.1";
        server.user = "test";
        server.secret = "test-secret";
        server.port = qEnvironmentVariableIntValue("LINFXP_TEST_PORT");
        window.profiles = {server};
        window.refreshProfiles();
        const auto path = directory->path() + "/downloads";
        QVERIFY(QDir().mkpath(path));
        window.restoreSession({{"left_profile", "__local__"},
                               {"left_path", path},
                               {"right_profile", server.id},
                               {"right_path", "/"}});
        QTRY_COMPARE(window.tasks, 0);
        QVERIFY(window.left.ready());
        QVERIFY2(window.right.ready(), qPrintable(window.right.info->text()));
        QVERIFY(window.right.tree->findItems(".hidden-test", Qt::MatchExactly).isEmpty());
        QMenu menu;
        window.directoryActions(menu, window.right);
        auto hidden = menu.findChild<QAction *>("contextShowHidden");
        QVERIFY(hidden);
        hidden->trigger();
        QCOMPARE(window.right.tree->findItems(".hidden-test", Qt::MatchExactly).size(), 1);
        QCOMPARE(window.tasks, 0);
        const auto files = window.right.tree->findItems("autorefresh-proof.bin", Qt::MatchExactly);
        QCOMPARE(files.size(), 1);
        files.first()->setSelected(true);
        window.queueAddButton->click();
        QTRY_COMPARE(window.tasks, 0);
        QCOMPARE(window.jobs.size(), 1);
        QCOMPARE(window.queue->topLevelItem(0)->text(5), "Download");
        window.startQueue();
        QTRY_COMPARE(window.tasks, 0);
        QCOMPARE(window.jobs.first().toObject()["state"].toString(), "Completed");
        QCOMPARE(window.left.tree->topLevelItemCount(), 1);
        QFile copy(path + "/autorefresh-proof.bin");
        QVERIFY(copy.open(QIODevice::ReadOnly));
        QCOMPARE(copy.readAll(), QByteArray("refresh listing"));
    }

    void localPaneBrowsingAndQueueUseDesktopEngine() {
        QString source = directory->path() + "/source", target = directory->path() + "/target";
        QVERIFY(QDir().mkpath(source + "/folder/empty"));
        QVERIFY(QDir().mkpath(source + "/folder/.hidden"));
        QVERIFY(QDir().mkpath(target));
        QFile file(source + "/folder/test.txt");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("local transfer data");
        file.close();
        Window window;
        window.timer.stop();
        window.left.profile->setCurrentIndex(window.left.profile->findData("__local__"));
        window.right.profile->setCurrentIndex(window.right.profile->findData("__local__"));
        window.browse(window.left, source);
        window.browse(window.right, target);
        QTRY_COMPARE_WITH_TIMEOUT(window.tasks, 0, 5000);
        QCOMPARE(window.left.loadedPath, source);
        QCOMPARE(window.right.loadedPath, target);
        QCOMPARE(window.left.tree->topLevelItemCount(), 1);
        window.left.tree->topLevelItem(0)->setSelected(true);
        QMenu sourceMenu;
        window.directoryActions(sourceMenu, window.left);
        auto enqueue = sourceMenu.findChild<QAction *>("contextQueue");
        QVERIFY(enqueue->isEnabled());
        enqueue->trigger();
        QTRY_COMPARE_WITH_TIMEOUT(window.jobs.size(), 1, 5000);
        QCOMPARE(window.jobs[0].toObject()["engine"].toString(), "desktop");
        QCOMPARE(window.queue->topLevelItem(0)->text(5), "Local copy");
        window.startQueue();
        QTRY_COMPARE_WITH_TIMEOUT(window.tasks, 0, 5000);
        QCOMPARE(window.jobs[0].toObject()["state"].toString(), "Completed");
        QVERIFY(QDir(target + "/folder/empty").exists());
        QVERIFY(QDir(target + "/folder/.hidden").exists());
        QFile copy(target + "/folder/test.txt");
        QVERIFY(copy.open(QIODevice::ReadOnly));
        QCOMPARE(copy.readAll(), QByteArray("local transfer data"));
        window.dequeueSourceSelection(window.left);
        QVERIFY(window.jobs.isEmpty());
        QVERIFY(QFile::exists(target + "/folder/test.txt"));
        QVERIFY(window.right.tree->findItems("folder", Qt::MatchExactly).size() == 1);
        {
            Window reopened;
            reopened.timer.stop();
            QCOMPARE(reopened.left.profile->currentData().toString(), "__local__");
            QCOMPARE(reopened.right.profile->currentData().toString(), "__local__");
            QCOMPARE(reopened.left.path->text(), source);
            QCOMPARE(reopened.right.path->text(), target);
        }
    }
};

int main(int argc, char **argv) {
    QTemporaryDir initial("/tmp/linfxp-initial-XXXXXX");
    qputenv("XDG_CONFIG_HOME", initial.path().toUtf8());
    QApplication application(argc, argv);
    application.setOrganizationName("LinFXP");
    application.setApplicationName("LinFXP");
    ConnectionProfileTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "test_profiles.moc"
