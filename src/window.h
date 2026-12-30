#pragma once
#include "filelist.h"
#include "ssh.h"
#include "theme.h"
#include <QComboBox>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>

class Window : public QMainWindow {
  public:
    Window();
    void demo();
    void setThemeMode(Theme::Mode mode, bool persist = false);

  protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

  private:
    friend class ConnectionProfileTests;
    struct Pane {
        QComboBox *profile;
        QLineEdit *path;
        FileList *tree;
        QLabel *info;
        QPushButton *connectButton = nullptr;
        QToolButton *upButton = nullptr;
        QToolButton *browseLocalButton = nullptr;
        QToolButton *refreshButton = nullptr;
        QString loadedProfile, loadedPath;
        QVector<Entry> entries;
        bool busy = false, refreshPending = false;
        bool showHidden = false;
        int profileIndex = -1;
        bool ready() const {
            return !busy && !loadedPath.isEmpty() &&
                   loadedProfile == profile->currentData().toString() && path->text() == loadedPath;
        }
        int generation = 0;
    } left, right;
    QVector<Profile> profiles;
    QJsonArray jobs;
    QJsonObject sessions;
    Pane *activePane = &left;
    QPushButton *queueAddButton = nullptr;
    FileList *queue;
    QLabel *summary;
    QLabel *logoLabel = nullptr;
    QPushButton *compareButton = nullptr;
    QPushButton *sessionsButton = nullptr;
    QToolButton *settingsButton = nullptr;
    QPushButton *startQueueButton = nullptr;
    QPushButton *removeButton = nullptr;
    QPushButton *retryButton = nullptr;
    QPushButton *cancelButton = nullptr;
    QPushButton *clearButton = nullptr;
    // Background queue updates save themeMode, never an unconfirmed preview.
    Theme::Mode themeMode = Theme::Mode::System;
    Theme::Mode displayedTheme = Theme::Mode::System;
    Theme::Colors appearance;
    bool foldersFirst = false;
    bool middleEllipsis = false;
    QTimer timer;
    QString configPath;
    int tasks = 0;
    bool polling = false, dispatching = false;
    bool applyingTheme = false;
    QString activeDesktop;
    bool comparisonActive = false;
    void showSettings();
    void applyTheme();
    QWidget *makePane(Pane &p);
    void manageConnections(Pane &origin);
    void manageSessions();
    void restoreSession(const QJsonObject &session);
    void editProfile(const QString &id = {});
    void refreshProfiles(Pane *target = nullptr, const QString &selectedId = {},
                         const QString &changedId = {});
    void profileChanged(Pane &p);
    Profile selectedProfile(const Pane &p);
    Profile credentials(Profile p);
    Trust trust(QWidget *parent = nullptr);
    struct DirectoryChange {
        QString label, selectName;
        std::function<void(Connection &, const QString &)> apply;
    };
    void browse(Pane &p, const QString &path = {}, const DirectoryChange &change = {});
    void displayDirectory(Pane &p, const QVector<Entry> &entries);
    void compareDirectories();
    void clearDirectoryComparison();
    void renderDirectory(Pane &p);
    void directoryActions(QMenu &menu, Pane &pane, bool onItem = true);
    void newFolder(Pane &pane);
    void startRename(Pane &pane);
    void deleteSelection(Pane &pane);
    void queueActions(QMenu &menu);
    QList<QTreeWidgetItem *> queuedSourceItems(const Pane &source) const;
    void dequeueSourceSelection(Pane &source);
    void showTransferDetails();
    void clearFinished();
    void addToQueue(Pane &source);
    Pane &otherPane(Pane &pane) {
        return &pane == &left ? right : left;
    }
    void queueManifest(const QJsonObject &manifest, const Profile &from, const Profile &to,
                       const QString &target, const QString &label, const QString &sourceRoot = {});
    void startQueue();
    void startDesktop(const QJsonObject &job, const Profile &from, const Profile &to);
    void poll();
    void applyStatuses(const QJsonObject &results);
    bool matchesDestination(const Pane &pane, const QJsonObject &job) const;
    bool destinationRefreshReady(const Pane &pane) const;
    void refreshDestinationIfReady();
    void removeSelected();
    void cancelSelected();
    void retrySelected();
    void renderQueue();
    void save();
    void task(const QString &label, std::function<QJsonObject()> work,
              std::function<void(const QJsonObject &, const QString &)> done);
    int jobIndex(const QString &id) const;
};
