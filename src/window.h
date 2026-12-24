#pragma once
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
        QTreeWidget *tree;
        QLabel *info;
        QPushButton *connectButton = nullptr;
        QToolButton *upButton = nullptr;
        QToolButton *browseLocalButton = nullptr;
        QToolButton *refreshButton = nullptr;
        QString loadedProfile, loadedPath;
        QVector<Entry> entries;
        bool busy = false;
        int generation = 0;
    } source, destination;
    QVector<Profile> profiles;
    QJsonArray jobs;
    QTreeWidget *queue;
    QLabel *summary;
    QLabel *logoLabel = nullptr;
    QPushButton *compareButton = nullptr;
    QPushButton *connectionsButton = nullptr;
    QToolButton *themeButton = nullptr;
    QPushButton *queueAddButton = nullptr;
    QPushButton *startQueueButton = nullptr;
    QPushButton *removeButton = nullptr;
    QPushButton *retryButton = nullptr;
    QPushButton *cancelButton = nullptr;
    QPushButton *clearButton = nullptr;
    Theme::Mode themeMode = Theme::Mode::System;
    QTimer timer;
    QString configPath;
    int tasks = 0;
    bool polling = false, dispatching = false;
    bool destinationRefreshPending = false;
    bool applyingTheme = false;
    QString activeDesktop;
    bool comparisonActive = false;
    void applyTheme();
    QWidget *makePane(Pane &p, const QString &title);
    void manageConnections();
    void editProfile(const QString &id = {});
    void refreshProfiles(Pane *target = nullptr, const QString &selectedId = {},
                         const QString &changedId = {});
    void profileChanged(Pane &p);
    Profile selectedProfile(const Pane &p);
    Profile credentials(Profile p);
    Trust trust();
    void browse(Pane &p, const QString &path = {});
    void displayDirectory(Pane &p, const QVector<Entry> &entries);
    void compareDirectories();
    void clearDirectoryComparison();
    void directoryActions(QMenu &menu, Pane &pane);
    void queueActions(QMenu &menu);
    QList<QTreeWidgetItem *> queuedSourceItems() const;
    void dequeueSourceSelection();
    void showTransferDetails();
    void clearFinished();
    void addToQueue();
    void queueManifest(const QJsonObject &manifest, const Profile &from, const Profile &to,
                       const QString &target, const QString &label, const QString &sourceRoot = {});
    void startQueue();
    void startDesktop(const QJsonObject &job, const Profile &from, const Profile &to);
    void poll();
    void applyStatuses(const QJsonObject &results);
    bool matchesDestination(const QJsonObject &job) const;
    bool destinationRefreshReady() const;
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
