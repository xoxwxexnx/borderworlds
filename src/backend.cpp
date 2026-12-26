#include "backend.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QVersionNumber>

Backend::Backend(const QString &dataRoot, const QStringList &steamRoots, QObject *parent)
    : QObject(parent), m_profiles(dataRoot), m_sources(this), m_steamRoots(steamRoots) {

    connect(&m_sources, &ModSources::appUpdateChecked, this,
            [this](const QString &latestTag, const QString &releaseUrl) {
                QString cleanLatest = latestTag;
                if (cleanLatest.startsWith('v', Qt::CaseInsensitive))
                    cleanLatest.remove(0, 1);
                const auto curVer = QVersionNumber::fromString(appVersion());
                const auto newVer = QVersionNumber::fromString(cleanLatest);
                m_latestVersion = latestTag;
                m_updateUrl = releaseUrl;
                m_updateAvailable = (!newVer.isNull() && !curVer.isNull() && newVer > curVer);
                emit updateChanged();
                if (m_updateAvailable) {
                    m_statusMessage = tr("Update available: Børderworlds %1").arg(latestTag);
                    emit statusChanged();
                }
            });

    connect(&m_sources, &ModSources::browseResultsReady, this,
            [this](const QString &source, const QList<CatalogMod> &mods) {
                if (source == QStringLiteral("sdk-db"))
                    m_sdkMods = mods;
                else if (source == QStringLiteral("gamebanana"))
                    m_gbMods = mods;
                else if (source == QStringLiteral("nexus"))
                    m_nxMods = mods;
                setBusy(false, tr("Loaded %1 mods from %2").arg(mods.size()).arg(source));
                emit browseModsChanged();
            });

    connect(&m_sources, &ModSources::browseError, this,
            [this](const QString &source, const QString &error) {
                setBusy(false);
                setError(QStringLiteral("%1: %2").arg(source, error));
            });

    connect(&m_sources, &ModSources::releaseAssetResolved, this,
            [this](const QString &tag, const QString &downloadUrl, const QString &version, const QString &fileName) {
                const QString cacheDir = QDir(m_profiles.dataRoot()).filePath(QStringLiteral("downloads"));
                const QString dest = QDir(cacheDir).filePath(fileName.isEmpty() ? QStringLiteral("download.zip") : fileName);
                setBusy(true, tr("Downloading %1 (%2)…").arg(fileName, version));
                m_sources.downloadFile(downloadUrl, dest, tag);
            });

    connect(&m_sources, &ModSources::modDownloadResolved, this,
            [this](const CatalogMod &mod, const QString &downloadUrl, const QString &fileName) {
                m_pendingMods.insert(mod.id, mod);
                const QString cacheDir = QDir(m_profiles.dataRoot()).filePath(QStringLiteral("downloads"));
                const QString dest = QDir(cacheDir).filePath(fileName.isEmpty() ? QStringLiteral("mod.zip") : fileName);
                setBusy(true, tr("Downloading %1…").arg(mod.name));
                m_sources.downloadFile(downloadUrl, dest, QStringLiteral("mod:%1").arg(mod.id));
            });

    connect(&m_sources, &ModSources::nexusNeedsBrowser, this,
            [this](const QString &modPageUrl, const QString &modName) {
                setBusy(false, tr("Click 'Mod Manager Download' on Nexus for %1 — Børderworlds will catch it automatically.").arg(modName));
                QDesktopServices::openUrl(QUrl(modPageUrl));
            });

    connect(&m_sources, &ModSources::resolveError, this,
            [this](const QString &, const QString &error) {
                setBusy(false);
                setError(error);
            });

    connect(&m_sources, &ModSources::downloadProgress, this,
            [this](const QString &, double fraction) {
                m_progress = fraction;
                emit progressChanged();
            });

    connect(&m_sources, &ModSources::downloadFailed, this,
            [this](const QString &, const QString &error) {
                setBusy(false);
                setError(tr("Download failed: %1").arg(error));
            });

    connect(&m_sources, &ModSources::downloadFinished, this,
            [this](const QString &tag, const QString &localPath) {
                if (tag.startsWith(QStringLiteral("sdk:"))) {
                    extractAndFinishSdk(localPath, tag.mid(4));
                } else if (tag == QStringLiteral("tool:openblcmm")) {
                    extractAndFinishOpenBlcmm(localPath);
                } else if (tag.startsWith(QStringLiteral("vcrun:"))) {
                    runVcRedistInPrefix(localPath, tag.mid(6));
                } else if (tag.startsWith(QStringLiteral("mod:"))) {
                    const QString modId = tag.mid(4);
                    const CatalogMod mod = m_pendingMods.take(modId);
                    extractAndInstallMod(localPath, mod);
                } else {
                    setBusy(false);
                }
            });

    rescanGames();
    loadGameIniConfig();

    // Non-blocking background update check shortly after startup (skipped in unit tests).
    if (m_steamRoots.isEmpty()) {
        QTimer::singleShot(1500, this, &Backend::checkForUpdates);
    }
}

QString Backend::appVersion() const {
    const QString v = QCoreApplication::applicationVersion();
    return v.isEmpty() ? QStringLiteral("0.3.0") : v;
}

DetectedGame Backend::currentGame() const {
    for (const auto &g : m_games) {
        if (g.spec.id == m_activeGameId)
            return g;
    }
    return m_games.isEmpty() ? DetectedGame{} : m_games.constFirst();
}

QVariantList Backend::games() const {
    QVariantList out;
    for (const auto &g : m_games)
        out.append(g.toVariantMap());
    return out;
}

void Backend::setActiveGameId(const QString &gameId) {
    if (m_activeGameId == gameId)
        return;
    m_activeGameId = gameId;
    m_sdkMods.clear();
    m_gbMods.clear();
    m_nxMods.clear();
    emit activeGameChanged();
    emit profilesChanged();
    emit installedModsChanged();
    emit browseModsChanged();
    emit compatibilityChanged();
    loadGameIniConfig();
}

QVariantMap Backend::activeGame() const {
    return currentGame().toVariantMap();
}

QVariantList Backend::profiles() const {
    const auto g = currentGame();
    const QString activeId = m_profiles.activeProfileId(m_activeGameId);
    QVariantList out;
    for (const auto &p : m_profiles.profiles(m_activeGameId)) {
        const bool isActive = (p.id == activeId);
        const QString saveDir = isActive && !g.savePath.isEmpty() && QDir(g.savePath).exists()
            ? g.savePath
            : m_profiles.profileSaveDir(m_activeGameId, p.id);
        out.append(p.toVariantMap(m_profiles.countSaveFiles(saveDir), isActive));
    }
    return out;
}

QString Backend::activeProfileId() const {
    return m_profiles.activeProfileId(m_activeGameId);
}

QVariantList Backend::installedMods() const {
    QVariantList out;
    for (const auto &m : m_profiles.installedMods(m_activeGameId))
        out.append(m.toVariantMap());
    return out;
}

QVariantList Backend::browseMods() const {
    QSet<QString> installedIds;
    for (const auto &m : m_profiles.installedMods(m_activeGameId))
        installedIds.insert(m.id);

    const QString needle = m_searchQuery.trimmed().toLower();
    QVariantList out;

    auto appendMatching = [&](const QList<CatalogMod> &list) {
        for (const auto &m : list) {
            if (!needle.isEmpty() && !m.name.toLower().contains(needle)
                && !m.summary.toLower().contains(needle) && !m.author.toLower().contains(needle)) {
                continue;
            }
            out.append(m.toVariantMap(installedIds.contains(m.id)));
        }
    };

    if (m_browseSource == QStringLiteral("all") || m_browseSource == QStringLiteral("sdk-db"))
        appendMatching(m_sdkMods.isEmpty() ? ModSources::curatedSdkMods(m_activeGameId) : m_sdkMods);
    if (m_browseSource == QStringLiteral("all") || m_browseSource == QStringLiteral("gamebanana"))
        appendMatching(m_gbMods);
    if (m_browseSource == QStringLiteral("all") || m_browseSource == QStringLiteral("nexus"))
        appendMatching(m_nxMods);

    return out;
}

void Backend::setBrowseSource(const QString &source) {
    if (m_browseSource == source)
        return;
    m_browseSource = source;
    emit browseSourceChanged();
    emit browseModsChanged();
}

void Backend::setSearchQuery(const QString &query) {
    if (m_searchQuery == query)
        return;
    m_searchQuery = query;
    emit searchQueryChanged();
    emit browseModsChanged();
}

bool Backend::openBlcmmInstalled() const {
    return m_profiles.isOpenBlcmmInstalled();
}

QString Backend::nexusApiKey() const {
    return m_profiles.loadSettings().value(QStringLiteral("nexusApiKey")).toString();
}

void Backend::setNexusApiKey(const QString &key) {
    auto s = m_profiles.loadSettings();
    s.insert(QStringLiteral("nexusApiKey"), key.trimmed());
    QString err;
    if (!m_profiles.saveSettings(s, &err))
        setError(err);
    emit settingsChanged();
}

bool Backend::autoDownloadDeps() const {
    return m_profiles.loadSettings().value(QStringLiteral("autoDownloadDeps"), true).toBool();
}

void Backend::setAutoDownloadDeps(bool enabled) {
    auto s = m_profiles.loadSettings();
    s.insert(QStringLiteral("autoDownloadDeps"), enabled);
    QString err;
    if (!m_profiles.saveSettings(s, &err))
        setError(err);
    emit settingsChanged();
}

bool Backend::autoBackupSaves() const {
    return m_profiles.loadSettings().value(QStringLiteral("autoBackupSaves"), true).toBool();
}

void Backend::setAutoBackupSaves(bool enabled) {
    auto s = m_profiles.loadSettings();
    s.insert(QStringLiteral("autoBackupSaves"), enabled);
    QString err;
    if (!m_profiles.saveSettings(s, &err))
        setError(err);
    emit settingsChanged();
}

QVariantList Backend::compatibilityIssues() const {
    const auto g = currentGame();
    ModProfile active;
    const QString activeId = m_profiles.activeProfileId(m_activeGameId);
    for (const auto &p : m_profiles.profiles(m_activeGameId)) {
        if (p.id == activeId) {
            active = p;
            break;
        }
    }
    const bool hasBackup = QDir(m_profiles.originalBackupDir(m_activeGameId)).exists();
    QVariantList out;
    for (const auto &issue : CompatibilityChecker::evaluate(g, active, m_profiles.installedMods(m_activeGameId), hasBackup))
        out.append(issue.toVariantMap());
    return out;
}

int Backend::compatibilityErrorCount() const {
    int count = 0;
    for (const auto &v : compatibilityIssues()) {
        if (v.toMap().value(QStringLiteral("severity")).toString() == QStringLiteral("error"))
            ++count;
    }
    return count;
}

int Backend::compatibilityWarningCount() const {
    int count = 0;
    for (const auto &v : compatibilityIssues()) {
        if (v.toMap().value(QStringLiteral("severity")).toString() == QStringLiteral("warning"))
            ++count;
    }
    return count;
}

QString Backend::consoleKey() const {
    return GameDetector::readConsoleKey(currentGame().iniPath);
}

void Backend::setBusy(bool busy, const QString &status) {
    m_busy = busy;
    if (busy && !m_jobLocker)
        m_jobLocker = std::make_unique<QEventLoopLocker>();
    else if (!busy)
        m_jobLocker.reset();

    if (!busy) {
        m_progress = 0.0;
        emit progressChanged();
    }
    if (!status.isEmpty()) {
        m_statusMessage = status;
        emit statusChanged();
    }
    emit busyChanged();
}

void Backend::setError(const QString &err) {
    m_errorMessage = err;
    emit errorChanged();
}

void Backend::clearError() {
    if (!m_errorMessage.isEmpty()) {
        m_errorMessage.clear();
        emit errorChanged();
    }
}

void Backend::rescanGames() {
    const auto settings = m_profiles.loadSettings();
    const auto customMap = settings.value(QStringLiteral("customPaths")).toMap();
    QMap<QString, QString> customPaths;
    for (auto it = customMap.cbegin(); it != customMap.cend(); ++it)
        customPaths.insert(it.key(), it.value().toString());

    m_games = GameDetector::detectAll(customPaths, m_steamRoots);

    // Prefer an installed game on initial scan if the default isn't installed.
    bool activeInstalled = false;
    for (const auto &g : m_games) {
        if (g.spec.id == m_activeGameId && g.installed)
            activeInstalled = true;
    }
    if (!activeInstalled) {
        for (const auto &g : m_games) {
            if (g.installed) {
                m_activeGameId = g.spec.id;
                break;
            }
        }
    }

    emit gamesChanged();
    emit activeGameChanged();
    emit profilesChanged();
    emit installedModsChanged();
    emit compatibilityChanged();
}

void Backend::setCustomGamePath(const QString &gameId, const QString &path) {
    auto s = m_profiles.loadSettings();
    auto customMap = s.value(QStringLiteral("customPaths")).toMap();
    if (path.trimmed().isEmpty())
        customMap.remove(gameId);
    else
        customMap.insert(gameId, path.trimmed());
    s.insert(QStringLiteral("customPaths"), customMap);

    QString err;
    if (!m_profiles.saveSettings(s, &err))
        setError(err);
    rescanGames();
}

void Backend::installSdk() {
    const auto g = currentGame();
    if (!g.installed) {
        setError(tr("%1 was not found. Set its install folder in Settings first.").arg(g.spec.displayName));
        return;
    }
    clearError();
    setBusy(true, tr("Checking latest PythonSDK release for %1…").arg(g.spec.shortName));
    m_sources.resolveGitHubReleaseAsset(g.spec.sdkRepo, g.spec.sdkAssetName, QStringLiteral("sdk:%1").arg(g.spec.id));
}

void Backend::installOpenBlcmm() {
    clearError();
    setBusy(true, tr("Checking latest OpenBLCMM release…"));
    m_sources.resolveGitHubReleaseAsset(
        QStringLiteral("BLCM/OpenBLCMM"),
        QStringLiteral("Java-Linux.tgz"),
        QStringLiteral("tool:openblcmm"));
}

void Backend::extractAndFinishSdk(const QString &archivePath, const QString &gameId) {
    const auto spec = GameDetector::specForId(gameId);
    QString installPath;
    for (const auto &g : m_games) {
        if (g.spec.id == gameId)
            installPath = g.installPath;
    }
    if (installPath.isEmpty()) {
        setBusy(false);
        setError(tr("Game install path missing."));
        return;
    }

    setBusy(true, tr("Extracting PythonSDK into %1…").arg(spec.shortName));
    auto *proc = new QProcess(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, spec](int code, QProcess::ExitStatus status) {
                const QString stderrText = QString::fromUtf8(proc->readAllStandardError());
                proc->deleteLater();
                if (status != QProcess::NormalExit || code != 0) {
                    setBusy(false);
                    setError(tr("Failed to extract SDK: %1").arg(stderrText));
                    return;
                }
                // Automatically write the Proton DLL override into user.reg so the SDK injects.
                for (const auto &g : m_games) {
                    if (g.spec.id == spec.id && !g.prefixPath.isEmpty()) {
                        GameDetector::ensureDllOverrideInPrefix(g.prefixPath, spec.dllName);
                        break;
                    }
                }
                rescanGames();
                setBusy(false, tr("PythonSDK installed & DLL override applied for %1.").arg(spec.shortName));
                processNextQueuedInstall();
            });
    proc->start(QStringLiteral("unzip"), {QStringLiteral("-o"), archivePath, QStringLiteral("-d"), installPath});
}

void Backend::extractAndFinishOpenBlcmm(const QString &archivePath) {
    const QString dest = m_profiles.openBlcmmDir();
    QDir().mkpath(dest);
    setBusy(true, tr("Extracting OpenBLCMM…"));

    auto *proc = new QProcess(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc](int code, QProcess::ExitStatus status) {
                const QString stderrText = QString::fromUtf8(proc->readAllStandardError());
                proc->deleteLater();
                if (status != QProcess::NormalExit || code != 0) {
                    setBusy(false);
                    setError(tr("Failed to extract OpenBLCMM: %1").arg(stderrText));
                    return;
                }
                emit gamesChanged();
                setBusy(false, tr("OpenBLCMM installed in Børderworlds tools."));
            });
    proc->start(QStringLiteral("tar"), {QStringLiteral("-xzf"), archivePath, QStringLiteral("-C"), dest});
}

void Backend::applyDllOverride() {
    clearError();
    const auto g = currentGame();
    if (g.prefixPath.isEmpty()) {
        setError(tr("Proton prefix not found yet. Launch %1 once in Steam first.").arg(g.spec.shortName));
        return;
    }
    QString err;
    if (!GameDetector::ensureDllOverrideInPrefix(g.prefixPath, g.spec.dllName, &err)) {
        setError(err);
        return;
    }
    rescanGames();
    m_statusMessage = tr("Applied %1=native,builtin in Proton prefix user.reg.").arg(g.spec.dllName);
    emit statusChanged();
}

void Backend::installVcRuntime() {
    clearError();
    const auto g = currentGame();
    if (g.prefixPath.isEmpty()) {
        setError(tr("Proton prefix not found yet. Launch %1 once in Steam first.").arg(g.spec.shortName));
        return;
    }
    const QString url = g.spec.is64Bit
        ? QStringLiteral("https://aka.ms/vs/17/release/vc_redist.x64.exe")
        : QStringLiteral("https://aka.ms/vs/17/release/vc_redist.x86.exe");
    const QString fileName = g.spec.is64Bit
        ? QStringLiteral("vc_redist.x64.exe")
        : QStringLiteral("vc_redist.x86.exe");
    const QString dest = QDir(m_profiles.dataRoot()).filePath(QStringLiteral("downloads/") + fileName);
    setBusy(true, tr("Downloading Microsoft VC++ 2022 Redistributable…"));
    m_sources.downloadFile(url, dest, QStringLiteral("vcrun:%1").arg(g.spec.id));
}

void Backend::runVcRedistInPrefix(const QString &installerPath, const QString &gameId) {
    DetectedGame target;
    for (const auto &g : m_games) {
        if (g.spec.id == gameId)
            target = g;
    }
    const QString wineBin = GameDetector::findProtonWine(m_steamRoots);
    if (wineBin.isEmpty() || target.prefixPath.isEmpty()) {
        setBusy(false);
        setError(tr("Could not locate Proton Wine binary to run VC++ 2022 installer."));
        return;
    }

    setBusy(true, tr("Installing VC++ 2022 into %1 Proton prefix…").arg(target.spec.shortName));
    auto *proc = new QProcess(this);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("WINEPREFIX"), target.prefixPath);
    env.insert(QStringLiteral("WINEDLLOVERRIDES"), QStringLiteral("mscoree,mshtml="));
    proc->setProcessEnvironment(env);

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, target](int code, QProcess::ExitStatus status) {
                proc->deleteLater();
                // vc_redist returns 0 (installed) or 1638 (newer version already installed) or 3010 (reboot requested).
                if (status != QProcess::NormalExit || (code != 0 && code != 1638 && code != 3010)) {
                    setBusy(false);
                    setError(tr("VC++ 2022 installer exited with code %1.").arg(code));
                    return;
                }
                GameDetector::ensureDllOverrideInPrefix(target.prefixPath, target.spec.dllName);
                rescanGames();
                setBusy(false, tr("VC++ 2022 Runtime installed into %1 Proton prefix!").arg(target.spec.shortName));
            });
    proc->start(wineBin, {installerPath, QStringLiteral("/install"), QStringLiteral("/quiet"), QStringLiteral("/norestart")});
}

void Backend::checkForUpdates() {
    m_sources.checkAppUpdate(QStringLiteral("xoxwxexnx/borderworlds"));
}

void Backend::installAppUpdate() {
    clearError();
    setBusy(true, tr("Updating Børderworlds to %1…").arg(m_latestVersion));
    auto *proc = new QProcess(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc](int code, QProcess::ExitStatus status) {
                const QString stderrText = QString::fromUtf8(proc->readAllStandardError());
                proc->deleteLater();
                if (status != QProcess::NormalExit || code != 0) {
                    setBusy(false);
                    setError(tr("Update failed: %1").arg(stderrText.trimmed()));
                    return;
                }
                m_updateAvailable = false;
                emit updateChanged();
                setBusy(false, tr("Updated to %1! Restart Børderworlds to use the new version.").arg(m_latestVersion));
            });
    proc->start(QStringLiteral("bash"), {
        QStringLiteral("-c"),
        QStringLiteral("curl -fsSL https://raw.githubusercontent.com/xoxwxexnx/borderworlds/master/install.sh | bash -s -- --skip-deps"),
    });
}

void Backend::launchGame() {
    const auto g = currentGame();
    if (!g.installed) {
        setError(tr("%1 is not installed.").arg(g.spec.displayName));
        return;
    }
    if (g.sdkInstalled && !g.prefixPath.isEmpty())
        GameDetector::ensureDllOverrideInPrefix(g.prefixPath, g.spec.dllName);
    QString err;
    if (!m_profiles.applyModActivation(m_activeGameId, g.sdkModsPath(), &err)) {
        setError(err);
        return;
    }
    QProcess::startDetached(QStringLiteral("steam"), {QStringLiteral("-applaunch"), g.spec.steamAppId});
    m_statusMessage = tr("Launching %1 via Steam…").arg(g.spec.displayName);
    emit statusChanged();
}

void Backend::copyLaunchOptions() {
    const auto g = currentGame();
    if (auto *cb = QGuiApplication::clipboard())
        cb->setText(g.launchOptions());
    m_statusMessage = tr("Copied Steam launch options for %1.").arg(g.spec.shortName);
    emit statusChanged();
}

void Backend::createProfile(const QString &name, bool copyCurrentSaves) {
    if (name.trimmed().isEmpty())
        return;
    const auto g = currentGame();
    m_profiles.ensureOriginalSaveBackup(m_activeGameId, g.savePath);
    const auto created = m_profiles.createProfile(m_activeGameId, name, copyCurrentSaves, g.savePath);
    emit profilesChanged();
    m_statusMessage = tr("Created profile '%1' with isolated saves.").arg(created.name);
    emit statusChanged();
}

void Backend::switchProfile(const QString &profileId) {
    clearError();
    const auto g = currentGame();
    QString err;
    if (!m_profiles.switchProfile(m_activeGameId, profileId, g.savePath, g.sdkModsPath(), &err)) {
        setError(err);
        return;
    }
    emit profilesChanged();
    emit installedModsChanged();
    emit compatibilityChanged();
    m_statusMessage = tr("Switched profile and swapped isolated saves.");
    emit statusChanged();
}

void Backend::deleteProfile(const QString &profileId) {
    clearError();
    QString err;
    if (!m_profiles.deleteProfile(m_activeGameId, profileId, &err)) {
        setError(err);
        return;
    }
    emit profilesChanged();
    m_statusMessage = tr("Profile deleted.");
    emit statusChanged();
}

void Backend::toggleMod(const QString &modId, bool enabled) {
    clearError();
    const auto g = currentGame();
    QString err;
    if (!m_profiles.setModEnabled(m_activeGameId, modId, enabled, g.sdkModsPath(), &err)) {
        setError(err);
        return;
    }
    emit installedModsChanged();
    emit profilesChanged();
    emit compatibilityChanged();
}

void Backend::uninstallMod(const QString &modId) {
    clearError();
    const auto g = currentGame();
    QString err;
    if (!m_profiles.removeInstalledMod(m_activeGameId, modId, g.sdkModsPath(), g.textModsPath(), &err)) {
        setError(err);
        return;
    }
    emit installedModsChanged();
    emit profilesChanged();
    emit browseModsChanged();
    emit compatibilityChanged();
    m_statusMessage = tr("Mod uninstalled.");
    emit statusChanged();
}

void Backend::installLocalArchive(const QString &archivePath, const QString &modName) {
    const QFileInfo fi(archivePath);
    if (!fi.exists()) {
        setError(tr("File not found: %1").arg(archivePath));
        return;
    }
    CatalogMod mod;
    mod.id = QStringLiteral("local:%1").arg(fi.completeBaseName().toLower());
    mod.source = QStringLiteral("local");
    mod.gameId = m_activeGameId;
    mod.name = modName.isEmpty() ? fi.completeBaseName() : modName;
    extractAndInstallMod(archivePath, mod);
}

void Backend::refreshBrowse() {
    clearError();
    const auto g = currentGame();
    if (m_browseSource == QStringLiteral("sdk-db") || m_browseSource == QStringLiteral("all")) {
        setBusy(true, tr("Fetching BL-SDK Mod DB for %1…").arg(g.spec.shortName));
        m_sources.fetchSdkDb(m_activeGameId, m_searchQuery);
    }

    if (m_browseSource == QStringLiteral("gamebanana") || m_browseSource == QStringLiteral("all")) {
        setBusy(true, tr("Fetching GameBanana mods for %1…").arg(g.spec.shortName));
        m_sources.fetchGameBanana(m_activeGameId, g.spec.gameBananaId, m_searchQuery);
    }
    if (m_browseSource == QStringLiteral("nexus")
        || (m_browseSource == QStringLiteral("all") && !nexusApiKey().isEmpty())) {
        setBusy(true, tr("Fetching Nexus Mods for %1…").arg(g.spec.shortName));
        m_sources.fetchNexus(m_activeGameId, g.spec.nexusDomain, nexusApiKey(), m_searchQuery);
    }
}

void Backend::installCatalogMod(const QString &catalogModId) {
    clearError();
    const auto g = currentGame();
    if (!g.installed) {
        setError(tr("%1 is not installed. Set its path in Settings first.").arg(g.spec.displayName));
        return;
    }

    CatalogMod found;
    auto search = [&](const QList<CatalogMod> &list) {
        for (const auto &m : list) {
            if (m.id == catalogModId) {
                found = m;
                return true;
            }
        }
        return false;
    };

    if (!search(m_sdkMods) && !search(ModSources::curatedSdkMods(m_activeGameId)) && !search(m_gbMods) && !search(m_nxMods)) {
        setError(tr("Mod not found in catalog."));
        return;
    }

    // Automatically enqueue missing required binaries and prerequisite mods first.
    if (autoDownloadDeps()) {
        QSet<QString> installedIds;
        for (const auto &im : m_profiles.installedMods(m_activeGameId))
            installedIds.insert(im.id);

        for (const QString &dep : found.dependencies) {
            if (dep == QStringLiteral("bin:python-sdk") && !g.sdkInstalled) {
                if (!m_installQueue.contains(dep))
                    m_installQueue.append(dep);
            } else if (dep != QStringLiteral("bin:python-sdk") && !installedIds.contains(dep)) {
                if (!m_installQueue.contains(dep))
                    m_installQueue.append(dep);
            }
        }
    }

    if (!m_installQueue.contains(found.id))
        m_installQueue.append(found.id);

    if (!m_busy)
        processNextQueuedInstall();
}

void Backend::processNextQueuedInstall() {
    if (m_installQueue.isEmpty() || m_busy)
        return;

    const QString next = m_installQueue.takeFirst();
    if (next == QStringLiteral("bin:python-sdk")) {
        installSdk();
        return;
    }
    startSingleCatalogInstall(next);
}

void Backend::startSingleCatalogInstall(const QString &catalogModId) {
    const auto g = currentGame();
    CatalogMod found;
    auto search = [&](const QList<CatalogMod> &list) {
        for (const auto &m : list) {
            if (m.id == catalogModId) {
                found = m;
                return true;
            }
        }
        return false;
    };

    if (!search(m_sdkMods) && !search(ModSources::curatedSdkMods(m_activeGameId)) && !search(m_gbMods) && !search(m_nxMods)) {
        setError(tr("Dependency '%1' not found in catalog.").arg(catalogModId));
        m_installQueue.clear();
        return;
    }

    m_pendingMods.insert(found.id, found);
    if (found.source == QStringLiteral("sdk-db") && !found.githubRelease) {
        setBusy(true, tr("Resolving BL-SDK download for %1…").arg(found.name));
        m_sources.resolveSdkDbDownload(found);
    } else if (found.githubRelease) {
        setBusy(true, tr("Resolving latest GitHub release for %1…").arg(found.name));
        m_sources.resolveGitHubReleaseAsset(found.downloadUrl, QString(), QStringLiteral("mod:%1").arg(found.id));
    } else if (found.source == QStringLiteral("gamebanana")) {
        setBusy(true, tr("Fetching GameBanana download for %1…").arg(found.name));
        m_sources.resolveGameBananaDownload(found);
    } else if (found.source == QStringLiteral("nexus")) {
        setBusy(true, tr("Resolving Nexus Mods download for %1…").arg(found.name));
        m_sources.resolveNexusDownload(g.spec.nexusDomain, found.remoteId, nexusApiKey(), found);
    }
}

void Backend::applyCompatibilityFix(const QString &fixAction) {
    if (fixAction == QStringLiteral("install_sdk")) {
        installSdk();
    } else if (fixAction == QStringLiteral("install_openblcmm")) {
        installOpenBlcmm();
    } else if (fixAction == QStringLiteral("fix_dll_override")) {
        applyDllOverride();
    } else if (fixAction == QStringLiteral("install_vcrun")) {
        installVcRuntime();
    } else if (fixAction.startsWith(QStringLiteral("install_dep:"))) {
        installCatalogMod(fixAction.mid(12));
    } else if (fixAction.startsWith(QStringLiteral("enable_dep:"))) {
        toggleMod(fixAction.mid(11), true);
    }
}

void Backend::registerNxmHandler() {
    QProcess::startDetached(QStringLiteral("xdg-mime"), {
        QStringLiteral("default"),
        QStringLiteral("borderworlds.desktop"),
        QStringLiteral("x-scheme-handler/nxm"),
    });
    m_statusMessage = tr("Registered Børderworlds as the nxm:// handler.");
    emit statusChanged();
}

void Backend::handleNxmUrl(const QString &nxmUrl) {
    clearError();
    const NxmLink link = NxmLink::parse(nxmUrl);
    if (!link.valid) {
        setError(tr("Could not parse nxm:// link."));
        return;
    }
    const QString targetGame = GameDetector::gameIdForNexusDomain(link.gameDomain);
    if (!targetGame.isEmpty() && targetGame != m_activeGameId)
        setActiveGameId(targetGame);

    setBusy(true, tr("Downloading Nexus Mod #%1…").arg(link.modId));
    m_sources.resolveNxmDownload(link, nexusApiKey());
}

void Backend::openExternalUrl(const QString &url) {
    QDesktopServices::openUrl(QUrl(url));
}

void Backend::extractAndInstallMod(const QString &archivePath, const CatalogMod &mod) {
    const auto g = currentGame();
    const QString gameId = mod.gameId.isEmpty() ? m_activeGameId : mod.gameId;
    const QFileInfo fi(archivePath);

    // Direct single-file .sdkmod or .blcm/.txt drops need no extraction.
    if (fi.suffix().compare(QStringLiteral("sdkmod"), Qt::CaseInsensitive) == 0) {
        const QString destDir = g.sdkModsPath();
        QDir().mkpath(destDir);
        const QString destPath = QDir(destDir).filePath(fi.fileName());
        QFile::remove(destPath);
        QFile::copy(archivePath, destPath);

        InstalledMod im;
        im.id = mod.id;
        im.name = mod.name;
        im.version = mod.version;
        im.author = mod.author;
        im.source = mod.source;
        im.kind = QStringLiteral("sdkmod");
        im.summary = mod.summary;
        im.files = {fi.fileName()};
        im.dependencies = mod.dependencies;
        im.enabled = true;
        m_profiles.upsertInstalledMod(gameId, im);
        m_profiles.applyModActivation(gameId, g.sdkModsPath());
        emit installedModsChanged();
        emit profilesChanged();
        emit browseModsChanged();
        emit compatibilityChanged();
        setBusy(false, tr("Installed %1.").arg(im.name));
        processNextQueuedInstall();
        return;
    }

    auto *tmpDir = new QTemporaryDir();
    if (!tmpDir->isValid()) {
        delete tmpDir;
        setBusy(false);
        setError(tr("Failed to create temporary staging directory."));
        return;
    }

    const QString stagePath = tmpDir->path();
    auto *proc = new QProcess(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, tmpDir, stagePath, mod, gameId](int code, QProcess::ExitStatus status) {
                const QString stderrText = QString::fromUtf8(proc->readAllStandardError());
                proc->deleteLater();
                if (status != QProcess::NormalExit || code != 0) {
                    delete tmpDir;
                    setBusy(false);
                    setError(tr("Failed to extract mod archive: %1").arg(stderrText));
                    return;
                }
                finalizeModInstallFromDir(stagePath, mod, gameId);
                delete tmpDir;
            });

    if (archivePath.endsWith(QStringLiteral(".tar.gz"), Qt::CaseInsensitive)
        || archivePath.endsWith(QStringLiteral(".tgz"), Qt::CaseInsensitive)) {
        proc->start(QStringLiteral("tar"), {QStringLiteral("-xzf"), archivePath, QStringLiteral("-C"), stagePath});
    } else {
        proc->start(QStringLiteral("unzip"), {QStringLiteral("-o"), archivePath, QStringLiteral("-d"), stagePath});
    }
}

void Backend::finalizeModInstallFromDir(const QString &extractedDir, const CatalogMod &mod, const QString &gameId) {
    const auto g = currentGame();
    QDir sdkDir(g.sdkModsPath());
    QDir textDir(g.textModsPath());
    QDir().mkpath(sdkDir.absolutePath());
    QDir().mkpath(textDir.absolutePath());

    QStringList installedFiles;
    QString kind = QStringLiteral("sdkmod");
    QString configPath;

    // Look for .sdkmod files or text mods (.blcm / .txt) first.
    QDirIterator it(extractedDir, QDir::Files, QDirIterator::Subdirectories);
    QStringList sdkModFiles;
    QStringList textModFiles;
    while (it.hasNext()) {
        const QString f = it.next();
        const QString lower = f.toLower();
        if (lower.endsWith(QStringLiteral(".sdkmod")))
            sdkModFiles.append(f);
        else if (lower.endsWith(QStringLiteral(".blcm")) || lower.endsWith(QStringLiteral(".txt")))
            textModFiles.append(f);
    }

    if (!sdkModFiles.isEmpty()) {
        for (const QString &src : sdkModFiles) {
            const QString name = QFileInfo(src).fileName();
            const QString dst = sdkDir.filePath(name);
            QFile::remove(dst);
            if (QFile::copy(src, dst))
                installedFiles.append(name);
        }
    } else if (!textModFiles.isEmpty() && !QDir(extractedDir).entryList({QStringLiteral("__init__.py")}).size()) {
        kind = QStringLiteral("textmod");
        for (const QString &src : textModFiles) {
            const QString name = QFileInfo(src).fileName();
            const QString dst = textDir.filePath(name);
            QFile::remove(dst);
            if (QFile::copy(src, dst)) {
                installedFiles.append(name);
                if (configPath.isEmpty())
                    configPath = dst;
            }
        }
    } else {
        // Copy top-level extracted directories/files into sdk_mods/
        QDir srcRoot(extractedDir);
        for (const auto &entry : srcRoot.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot)) {
            const QString dst = sdkDir.filePath(entry.fileName());
            if (entry.isDir()) {
                QDir(dst).removeRecursively();
                QDir().mkpath(dst);
                QDirIterator sub(entry.absoluteFilePath(), QDir::Files, QDirIterator::Subdirectories);
                while (sub.hasNext()) {
                    const QString f = sub.next();
                    const QString rel = QDir(entry.absoluteFilePath()).relativeFilePath(f);
                    const QString targetFile = QDir(dst).filePath(rel);
                    QDir().mkpath(QFileInfo(targetFile).absolutePath());
                    QFile::copy(f, targetFile);
                    if (rel.endsWith(QStringLiteral("settings.json"), Qt::CaseInsensitive) && configPath.isEmpty())
                        configPath = targetFile;
                }
                installedFiles.append(entry.fileName());
            } else {
                QFile::remove(dst);
                QFile::copy(entry.absoluteFilePath(), dst);
                installedFiles.append(entry.fileName());
            }
        }
    }

    InstalledMod im;
    im.id = mod.id.isEmpty() ? QStringLiteral("mod:%1").arg(mod.name.toLower()) : mod.id;
    im.name = mod.name;
    im.version = mod.version;
    im.author = mod.author;
    im.source = mod.source;
    im.kind = kind;
    im.summary = mod.summary;
    im.files = installedFiles;
    im.dependencies = mod.dependencies;
    if (kind == QStringLiteral("textmod") && gameId == QStringLiteral("bl2")
        && !im.dependencies.contains(QStringLiteral("sdk:text-mod-loader"))) {
        im.dependencies.append(QStringLiteral("sdk:text-mod-loader"));
    }
    im.configPath = configPath;
    im.enabled = true;

    m_profiles.upsertInstalledMod(gameId, im);
    m_profiles.applyModActivation(gameId, g.sdkModsPath());
    emit installedModsChanged();
    emit profilesChanged();
    emit browseModsChanged();
    emit compatibilityChanged();
    setBusy(false, tr("Installed %1 (%2 files).").arg(im.name).arg(installedFiles.size()));
    processNextQueuedInstall();
}

void Backend::setConsoleKey(const QString &keyName) {
    clearError();
    QString err;
    if (!GameDetector::writeConsoleKey(currentGame().iniPath, keyName.trimmed(), &err)) {
        setError(err);
        return;
    }
    loadGameIniConfig();
    m_statusMessage = tr("Console key set to %1.").arg(keyName.trimmed());
    emit statusChanged();
}

void Backend::loadGameIniConfig() {
    const auto g = currentGame();
    m_configPath = g.iniPath;
    m_configFileName = g.iniPath.isEmpty() ? QStringLiteral("WillowInput.ini") : QFileInfo(g.iniPath).fileName();
    if (!m_configPath.isEmpty()) {
        QFile f(m_configPath);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text))
            m_configText = QString::fromUtf8(f.readAll());
        else
            m_configText.clear();
    } else {
        m_configText.clear();
    }
    emit configChanged();
}

void Backend::loadModConfig(const QString &modId) {
    for (const auto &m : m_profiles.installedMods(m_activeGameId)) {
        if (m.id == modId && !m.configPath.isEmpty()) {
            m_configPath = m.configPath;
            m_configFileName = QFileInfo(m.configPath).fileName();
            QFile f(m.configPath);
            if (f.open(QIODevice::ReadOnly | QIODevice::Text))
                m_configText = QString::fromUtf8(f.readAll());
            else
                m_configText.clear();
            emit configChanged();
            return;
        }
    }
    setError(tr("This mod has no editable config file yet (run the game once to generate settings.json)."));
}

void Backend::saveConfigText(const QString &text) {
    clearError();
    if (m_configPath.isEmpty()) {
        setError(tr("No config file loaded."));
        return;
    }
    QDir().mkpath(QFileInfo(m_configPath).absolutePath());
    QSaveFile out(m_configPath);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) {
        setError(out.errorString());
        return;
    }
    out.write(text.toUtf8());
    if (!out.commit()) {
        setError(out.errorString());
        return;
    }
    m_configText = text;
    emit configChanged();
    m_statusMessage = tr("Saved %1.").arg(m_configFileName);
    emit statusChanged();
}
