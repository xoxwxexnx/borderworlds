#pragma once

#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QVariantMap>

struct CatalogMod {
    QString id;           // unique key, e.g. "sdk:loot-randomizer", "gb:746092", "nx:borderlands2:50"
    QString source;       // "sdk-db", "gamebanana", "nexus"
    QString gameId;       // "bl2", "bl1e", "bl1"
    QString name;
    QString author;
    QString version;
    QString summary;
    QString pageUrl;
    QString downloadUrl;      // direct URL, or GitHub repo "owner/repo" when githubRelease=true
    QString remoteId;         // GameBanana mod ID or Nexus mod ID
    QStringList dependencies; // required binaries/mods, e.g. "bin:python-sdk"
    bool githubRelease = false;

    QVariantMap toVariantMap(bool installed) const;
};

struct NxmLink {
    QString gameDomain;
    QString modId;
    QString fileId;
    QString key;
    QString expires;
    bool valid = false;

    static NxmLink parse(const QString &url);
};

class ModSources : public QObject {
    Q_OBJECT

public:
    explicit ModSources(QObject *parent = nullptr);

    // Built-in curated BL1 & BL2 SDK Mod DB entries (all resolved live from GitHub Releases).
    static QList<CatalogMod> curatedSdkMods(const QString &gameId);

    // Browse & search live sources asynchronously.
    void fetchSdkDb(const QString &gameId, const QString &query);
    void fetchGameBanana(const QString &gameId, int gbGameId, const QString &query);
    void fetchNexus(const QString &gameId, const QString &nexusDomain, const QString &apiKey, const QString &query);

    // Resolve download URLs asynchronously.
    void resolveGitHubReleaseAsset(const QString &repo, const QString &assetMatch, const QString &tag);
    void resolveSdkDbDownload(const CatalogMod &mod);
    void resolveGameBananaDownload(const CatalogMod &mod);
    void resolveNexusDownload(const QString &nexusDomain, const QString &modId, const QString &apiKey, const CatalogMod &mod);
    void resolveNxmDownload(const NxmLink &link, const QString &apiKey);

    // Download a file to destPath with live progress.
    void downloadFile(const QString &url, const QString &destPath, const QString &tag);

    // Check for newer Børderworlds GitHub release.
    void checkAppUpdate(const QString &repo);

signals:
    void appUpdateChecked(const QString &latestTag, const QString &releaseUrl);
    void browseResultsReady(const QString &source, const QList<CatalogMod> &mods);
    void browseError(const QString &source, const QString &error);

    void releaseAssetResolved(const QString &tag, const QString &downloadUrl, const QString &version, const QString &fileName);
    void modDownloadResolved(const CatalogMod &mod, const QString &downloadUrl, const QString &fileName);
    void nexusNeedsBrowser(const QString &modPageUrl, const QString &modName);
    void resolveError(const QString &tag, const QString &error);

    void downloadProgress(const QString &tag, double fraction);
    void downloadFinished(const QString &tag, const QString &localPath);
    void downloadFailed(const QString &tag, const QString &error);

private:
    QNetworkAccessManager m_nam;

    QNetworkRequest makeRequest(const QUrl &url, const QString &nexusApiKey = {}) const;
};
