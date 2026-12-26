#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

struct InstalledMod {
    QString id;
    QString name;
    QString version;
    QString author;
    QString source;      // "sdk-db", "gamebanana", "nexus", "local"
    QString kind;        // "sdkmod", "textmod"
    QString summary;
    QStringList files;        // relative paths inside sdk_mods/ or text mods dir
    QStringList dependencies; // required binaries/mods, e.g. "bin:python-sdk", "sdk:bl2-text-mod-loader"
    QString configPath;       // optional settings.json or .txt path
    bool enabled = true;

    QVariantMap toVariantMap() const;
    static InstalledMod fromJson(const QJsonObject &obj);
    QJsonObject toJson() const;
};

struct ModProfile {
    QString id;
    QString name;
    QStringList enabledMods;
    bool vanillaSaves = false;

    QVariantMap toVariantMap(int saveFileCount, bool active) const;
    static ModProfile fromJson(const QJsonObject &obj);
    QJsonObject toJson() const;
};

class ProfileManager {
public:
    explicit ProfileManager(const QString &dataRoot = {});

    QString dataRoot() const { return m_dataRoot; }
    QString toolsDir() const;
    QString openBlcmmDir() const;
    bool isOpenBlcmmInstalled() const;

    // Profiles
    QList<ModProfile> profiles(const QString &gameId);
    QString activeProfileId(const QString &gameId);
    QString profileSaveDir(const QString &gameId, const QString &profileId) const;
    QString originalBackupDir(const QString &gameId) const;
    int countSaveFiles(const QString &dirPath) const;

    ModProfile createProfile(const QString &gameId, const QString &name, bool copyCurrentSaves, const QString &liveSavePath);
    bool deleteProfile(const QString &gameId, const QString &profileId, QString *errorOut = nullptr);
    bool switchProfile(
        const QString &gameId,
        const QString &targetProfileId,
        const QString &liveSavePath,
        const QString &sdkModsDir,
        QString *errorOut = nullptr);

    // Ensure the user's original saves are backed up once before any profile swap touches them.
    bool ensureOriginalSaveBackup(const QString &gameId, const QString &liveSavePath, QString *errorOut = nullptr);

    // Installed mods registry
    QList<InstalledMod> installedMods(const QString &gameId);
    bool upsertInstalledMod(const QString &gameId, const InstalledMod &mod, QString *errorOut = nullptr);
    bool removeInstalledMod(const QString &gameId, const QString &modId, const QString &sdkModsDir, const QString &textModsDir, QString *errorOut = nullptr);
    bool setModEnabled(const QString &gameId, const QString &modId, bool enabled, const QString &sdkModsDir, QString *errorOut = nullptr);

    // Sync enabled/disabled files on disk to match the active profile.
    bool applyModActivation(const QString &gameId, const QString &sdkModsDir, QString *errorOut = nullptr);

    // App settings (API keys, custom game paths)
    QVariantMap loadSettings() const;
    bool saveSettings(const QVariantMap &settings, QString *errorOut = nullptr) const;

private:
    QString m_dataRoot;

    QString profilesFilePath(const QString &gameId) const;
    QString modsFilePath(const QString &gameId) const;
    QString disabledModsDir(const QString &sdkModsDir) const;

    bool saveProfilesState(const QString &gameId, const QString &activeId, const QList<ModProfile> &list, QString *errorOut = nullptr);
    bool saveInstalledMods(const QString &gameId, const QList<InstalledMod> &mods, QString *errorOut = nullptr);
    void ensureDefaultProfiles(const QString &gameId);

    static bool copyDirContents(const QString &srcDir, const QString &dstDir, QString *errorOut = nullptr);
    static bool clearDirContents(const QString &dirPath, QString *errorOut = nullptr);
};
