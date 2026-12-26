#pragma once

#include <QEventLoopLocker>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <memory>

#include "compatibility.h"
#include "gameinfo.h"
#include "modsources.h"
#include "profilemanager.h"

class Backend : public QObject {
    Q_OBJECT

    Q_PROPERTY(QVariantList games READ games NOTIFY gamesChanged)
    Q_PROPERTY(QString activeGameId READ activeGameId WRITE setActiveGameId NOTIFY activeGameChanged)
    Q_PROPERTY(QVariantMap activeGame READ activeGame NOTIFY activeGameChanged)

    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
    Q_PROPERTY(QString activeProfileId READ activeProfileId NOTIFY profilesChanged)

    Q_PROPERTY(QVariantList installedMods READ installedMods NOTIFY installedModsChanged)
    Q_PROPERTY(QVariantList browseMods READ browseMods NOTIFY browseModsChanged)
    Q_PROPERTY(QString browseSource READ browseSource WRITE setBrowseSource NOTIFY browseSourceChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)

    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorChanged)

    Q_PROPERTY(bool openBlcmmInstalled READ openBlcmmInstalled NOTIFY gamesChanged)
    Q_PROPERTY(QString nexusApiKey READ nexusApiKey WRITE setNexusApiKey NOTIFY settingsChanged)
    Q_PROPERTY(bool autoDownloadDeps READ autoDownloadDeps WRITE setAutoDownloadDeps NOTIFY settingsChanged)
    Q_PROPERTY(bool autoBackupSaves READ autoBackupSaves WRITE setAutoBackupSaves NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList compatibilityIssues READ compatibilityIssues NOTIFY compatibilityChanged)
    Q_PROPERTY(int compatibilityErrorCount READ compatibilityErrorCount NOTIFY compatibilityChanged)
    Q_PROPERTY(int compatibilityWarningCount READ compatibilityWarningCount NOTIFY compatibilityChanged)
    Q_PROPERTY(QString consoleKey READ consoleKey NOTIFY configChanged)
    Q_PROPERTY(QString configFileName READ configFileName NOTIFY configChanged)
    Q_PROPERTY(QString configText READ configText NOTIFY configChanged)

    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
    Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY updateChanged)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY updateChanged)
    Q_PROPERTY(QString updateUrl READ updateUrl NOTIFY updateChanged)

public:
    explicit Backend(const QString &dataRoot = {}, const QStringList &steamRoots = {}, QObject *parent = nullptr);

    QVariantList games() const;
    QString activeGameId() const { return m_activeGameId; }
    void setActiveGameId(const QString &gameId);
    QVariantMap activeGame() const;

    QVariantList profiles() const;
    QString activeProfileId() const;

    QVariantList installedMods() const;
    QVariantList browseMods() const;
    QString browseSource() const { return m_browseSource; }
    void setBrowseSource(const QString &source);
    QString searchQuery() const { return m_searchQuery; }
    void setSearchQuery(const QString &query);

    bool busy() const { return m_busy; }
    double progress() const { return m_progress; }
    QString statusMessage() const { return m_statusMessage; }
    QString errorMessage() const { return m_errorMessage; }

    bool openBlcmmInstalled() const;
    QString nexusApiKey() const;
    void setNexusApiKey(const QString &key);
    bool autoDownloadDeps() const;
    void setAutoDownloadDeps(bool enabled);
    bool autoBackupSaves() const;
    void setAutoBackupSaves(bool enabled);
    QVariantList compatibilityIssues() const;
    int compatibilityErrorCount() const;
    int compatibilityWarningCount() const;
    QString consoleKey() const;
    QString configFileName() const { return m_configFileName; }
    QString configText() const { return m_configText; }

    QString appVersion() const;
    bool updateAvailable() const { return m_updateAvailable; }
    QString latestVersion() const { return m_latestVersion; }
    QString updateUrl() const { return m_updateUrl; }

    // Core actions
    Q_INVOKABLE void rescanGames();
    Q_INVOKABLE void setCustomGamePath(const QString &gameId, const QString &path);
    Q_INVOKABLE void installSdk();
    Q_INVOKABLE void installOpenBlcmm();
    Q_INVOKABLE void applyDllOverride();
    Q_INVOKABLE void installVcRuntime();
    Q_INVOKABLE void checkForUpdates();
    Q_INVOKABLE void installAppUpdate();
    Q_INVOKABLE void launchGame();
    Q_INVOKABLE void copyLaunchOptions();

    // Profiles & save separation
    Q_INVOKABLE void createProfile(const QString &name, bool copyCurrentSaves);
    Q_INVOKABLE void switchProfile(const QString &profileId);
    Q_INVOKABLE void deleteProfile(const QString &profileId);

    // Installed mods
    Q_INVOKABLE void toggleMod(const QString &modId, bool enabled);
    Q_INVOKABLE void uninstallMod(const QString &modId);
    Q_INVOKABLE void installLocalArchive(const QString &archivePath, const QString &modName = {});

    // Browse & download
    Q_INVOKABLE void refreshBrowse();
    Q_INVOKABLE void installCatalogMod(const QString &catalogModId);
    Q_INVOKABLE void applyCompatibilityFix(const QString &fixAction);
    Q_INVOKABLE void registerNxmHandler();
    Q_INVOKABLE void handleNxmUrl(const QString &nxmUrl);
    Q_INVOKABLE void openExternalUrl(const QString &url);

    // Config & INI editing
    Q_INVOKABLE void setConsoleKey(const QString &keyName);
    Q_INVOKABLE void loadGameIniConfig();
    Q_INVOKABLE void loadModConfig(const QString &modId);
    Q_INVOKABLE void saveConfigText(const QString &text);
    Q_INVOKABLE void clearError();

signals:
    void gamesChanged();
    void activeGameChanged();
    void profilesChanged();
    void installedModsChanged();
    void browseModsChanged();
    void browseSourceChanged();
    void searchQueryChanged();
    void busyChanged();
    void progressChanged();
    void statusChanged();
    void errorChanged();
    void settingsChanged();
    void compatibilityChanged();
    void configChanged();
    void updateChanged();

private:
    mutable ProfileManager m_profiles;
    ModSources m_sources;
    QStringList m_steamRoots;
    QList<DetectedGame> m_games;
    QString m_activeGameId = QStringLiteral("bl2");
    QString m_browseSource = QStringLiteral("all"); // "all", "sdk-db", "gamebanana", "nexus"
    QString m_searchQuery;

    QList<CatalogMod> m_sdkMods;
    QList<CatalogMod> m_gbMods;
    QList<CatalogMod> m_nxMods;
    QMap<QString, CatalogMod> m_pendingMods;
    QStringList m_installQueue;

    bool m_busy = false;
    double m_progress = 0.0;
    QString m_statusMessage;
    QString m_errorMessage;
    std::unique_ptr<QEventLoopLocker> m_jobLocker;

    QString m_configPath;
    QString m_configFileName;
    QString m_configText;

    bool m_updateAvailable = false;
    QString m_latestVersion;
    QString m_updateUrl;

    DetectedGame currentGame() const;
    void runVcRedistInPrefix(const QString &installerPath, const QString &gameId);
    void processNextQueuedInstall();
    void startSingleCatalogInstall(const QString &catalogModId);
    void setBusy(bool busy, const QString &status = {});
    void setError(const QString &err);
    void extractAndFinishSdk(const QString &archivePath, const QString &gameId);
    void extractAndFinishOpenBlcmm(const QString &archivePath);
    void extractAndInstallMod(const QString &archivePath, const CatalogMod &mod);
    void finalizeModInstallFromDir(const QString &extractedDir, const CatalogMod &mod, const QString &gameId);
};
