#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

struct GameSpec {
    QString id;              // "bl2", "bl1e", "bl1"
    QString displayName;     // "Borderlands 2", etc.
    QString shortName;       // "BL2", "BL1 Enhanced", "BL1"
    QString steamAppId;      // "49520", "729040", "8980"
    QString steamFolderName; // "Borderlands 2", "BorderlandsGOTYEnhanced", "Borderlands"
    QString sdkRepo;         // "bl-sdk/willow2-mod-manager" or "bl-sdk/willow1-mod-manager"
    QString sdkAssetName;    // "willow2-sdk.zip", "bl1-enhanced-sdk.zip", "bl1-sdk.zip"
    QString dllOverride;     // "ddraw=n,b", "dinput8=n,b", "dsound=n,b"
    QString exeRelPath;      // expected Windows .exe relative to installPath
    QString sdkDllRelPath;   // relative path inside game dir where DLL lands
    QString sdkModsRelPath;  // relative path to sdk_mods folder
    QString nexusDomain;     // "borderlands2" or "borderlands"
    int gameBananaId = 0;    // 4970 or 2789
    QString saveRelPath;     // relative to Proton drive_c/users/steamuser/
    QString iniRelPath;      // relative to Proton drive_c/users/steamuser/
    bool supportsOpenBlcmm = false;
};

struct DetectedGame {
    GameSpec spec;
    QString installPath;
    QString prefixPath;
    QString savePath;
    QString iniPath;
    bool installed = false;
    bool windowsVersion = false;
    bool nativeLinuxBuild = false;
    bool sdkInstalled = false;

    QString launchOptions() const;
    QString sdkModsPath() const;
    QString textModsPath() const;
    QVariantMap toVariantMap() const;
};

class GameDetector {
public:
    static QList<GameSpec> allSpecs();
    static GameSpec specForId(const QString &gameId);
    static QString gameIdForNexusDomain(const QString &domain);

    // Parse Steam libraryfolders.vdf files under the given Steam roots (or defaults).
    static QStringList findSteamLibraries(const QStringList &steamRoots = {});

    // Detect all supported games, honoring optional user-overridden install paths.
    static QList<DetectedGame> detectAll(
        const QMap<QString, QString> &customPaths = {},
        const QStringList &steamRoots = {});

    static DetectedGame detectOne(
        const GameSpec &spec,
        const QString &customPath = {},
        const QStringList &libraries = {});

    static bool isSdkInstalled(const GameSpec &spec, const QString &installPath);
    static QString readConsoleKey(const QString &iniPath);
    static bool writeConsoleKey(const QString &iniPath, const QString &keyName, QString *errorOut = nullptr);
};
