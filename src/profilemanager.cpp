#include "profilemanager.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

QVariantMap InstalledMod::toVariantMap() const {
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("version"), version},
        {QStringLiteral("author"), author},
        {QStringLiteral("source"), source},
        {QStringLiteral("kind"), kind},
        {QStringLiteral("summary"), summary},
        {QStringLiteral("files"), files},
        {QStringLiteral("dependencies"), dependencies},
        {QStringLiteral("configPath"), configPath},
        {QStringLiteral("enabled"), enabled},
    };
}

InstalledMod InstalledMod::fromJson(const QJsonObject &obj) {
    InstalledMod m;
    m.id = obj.value(QStringLiteral("id")).toString();
    m.name = obj.value(QStringLiteral("name")).toString();
    m.version = obj.value(QStringLiteral("version")).toString();
    m.author = obj.value(QStringLiteral("author")).toString();
    m.source = obj.value(QStringLiteral("source")).toString();
    m.kind = obj.value(QStringLiteral("kind")).toString(QStringLiteral("sdkmod"));
    m.summary = obj.value(QStringLiteral("summary")).toString();
    m.configPath = obj.value(QStringLiteral("configPath")).toString();
    m.enabled = obj.value(QStringLiteral("enabled")).toBool(true);
    for (const auto &v : obj.value(QStringLiteral("files")).toArray())
        m.files.append(v.toString());
    for (const auto &v : obj.value(QStringLiteral("dependencies")).toArray())
        m.dependencies.append(v.toString());
    return m;
}

QJsonObject InstalledMod::toJson() const {
    QJsonArray arr;
    for (const auto &f : files)
        arr.append(f);
    QJsonArray depArr;
    for (const auto &d : dependencies)
        depArr.append(d);
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("version"), version},
        {QStringLiteral("author"), author},
        {QStringLiteral("source"), source},
        {QStringLiteral("kind"), kind},
        {QStringLiteral("summary"), summary},
        {QStringLiteral("files"), arr},
        {QStringLiteral("dependencies"), depArr},
        {QStringLiteral("configPath"), configPath},
        {QStringLiteral("enabled"), enabled},
    };
}

QVariantMap ModProfile::toVariantMap(int saveFileCount, bool active) const {
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("enabledMods"), enabledMods},
        {QStringLiteral("modCount"), enabledMods.size()},
        {QStringLiteral("saveCount"), saveFileCount},
        {QStringLiteral("vanillaSaves"), vanillaSaves},
        {QStringLiteral("active"), active},
    };
}

ModProfile ModProfile::fromJson(const QJsonObject &obj) {
    ModProfile p;
    p.id = obj.value(QStringLiteral("id")).toString();
    p.name = obj.value(QStringLiteral("name")).toString();
    p.vanillaSaves = obj.value(QStringLiteral("vanillaSaves")).toBool(false);
    for (const auto &v : obj.value(QStringLiteral("enabledMods")).toArray())
        p.enabledMods.append(v.toString());
    return p;
}

QJsonObject ModProfile::toJson() const {
    QJsonArray arr;
    for (const auto &m : enabledMods)
        arr.append(m);
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("enabledMods"), arr},
        {QStringLiteral("vanillaSaves"), vanillaSaves},
    };
}

ProfileManager::ProfileManager(const QString &dataRoot)
    : m_dataRoot(dataRoot.isEmpty()
                     ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                     : dataRoot) {
    if (m_dataRoot.isEmpty())
        m_dataRoot = QDir::homePath() + QStringLiteral("/.local/share/borderworlds");
    QDir().mkpath(m_dataRoot);
}

QString ProfileManager::toolsDir() const {
    return QDir(m_dataRoot).filePath(QStringLiteral("tools"));
}

QString ProfileManager::openBlcmmDir() const {
    return QDir(toolsDir()).filePath(QStringLiteral("openblcmm"));
}

bool ProfileManager::isOpenBlcmmInstalled() const {
    const QDir dir(openBlcmmDir());
    if (!dir.exists())
        return false;
    QDirIterator it(dir.absolutePath(), QStringList{QStringLiteral("OpenBLCMM*.jar"), QStringLiteral("OpenBLCMM*")}, QDir::Files, QDirIterator::Subdirectories);
    return it.hasNext();
}

QString ProfileManager::profilesFilePath(const QString &gameId) const {
    return QDir(m_dataRoot).filePath(QStringLiteral("profiles/%1/profiles.json").arg(gameId));
}

QString ProfileManager::modsFilePath(const QString &gameId) const {
    return QDir(m_dataRoot).filePath(QStringLiteral("mods/%1/installed.json").arg(gameId));
}

QString ProfileManager::profileSaveDir(const QString &gameId, const QString &profileId) const {
    return QDir(m_dataRoot).filePath(QStringLiteral("profiles/%1/%2/SaveData").arg(gameId, profileId));
}

QString ProfileManager::originalBackupDir(const QString &gameId) const {
    return QDir(m_dataRoot).filePath(QStringLiteral("backups/%1/SaveData-original").arg(gameId));
}

QString ProfileManager::disabledModsDir(const QString &sdkModsDir) const {
    return QDir(sdkModsDir).filePath(QStringLiteral("../sdk_mods_disabled"));
}

int ProfileManager::countSaveFiles(const QString &dirPath) const {
    if (dirPath.isEmpty() || !QDir(dirPath).exists())
        return 0;
    int count = 0;
    QDirIterator it(dirPath, QStringList{QStringLiteral("*.sav")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        ++count;
    }
    return count;
}

void ProfileManager::ensureDefaultProfiles(const QString &gameId) {
    if (QFileInfo::exists(profilesFilePath(gameId)))
        return;

    QList<ModProfile> defaults;
    ModProfile vanilla;
    vanilla.id = QStringLiteral("vanilla");
    vanilla.name = QStringLiteral("Vanilla");
    vanilla.vanillaSaves = true;

    ModProfile modded;
    modded.id = QStringLiteral("modded");
    modded.name = QStringLiteral("Modded");
    modded.vanillaSaves = false;

    defaults << vanilla << modded;
    saveProfilesState(gameId, QStringLiteral("modded"), defaults);
    QDir().mkpath(profileSaveDir(gameId, vanilla.id));
    QDir().mkpath(profileSaveDir(gameId, modded.id));
}

QList<ModProfile> ProfileManager::profiles(const QString &gameId) {
    ensureDefaultProfiles(gameId);
    QList<ModProfile> result;
    QFile file(profilesFilePath(gameId));
    if (!file.open(QIODevice::ReadOnly))
        return result;

    const auto doc = QJsonDocument::fromJson(file.readAll());
    for (const auto &v : doc.object().value(QStringLiteral("profiles")).toArray())
        result.append(ModProfile::fromJson(v.toObject()));
    return result;
}

QString ProfileManager::activeProfileId(const QString &gameId) {
    ensureDefaultProfiles(gameId);
    QFile file(profilesFilePath(gameId));
    if (!file.open(QIODevice::ReadOnly))
        return QStringLiteral("modded");
    const auto doc = QJsonDocument::fromJson(file.readAll());
    return doc.object().value(QStringLiteral("activeProfile")).toString(QStringLiteral("modded"));
}

bool ProfileManager::saveProfilesState(
    const QString &gameId,
    const QString &activeId,
    const QList<ModProfile> &list,
    QString *errorOut) {
    const QString path = profilesFilePath(gameId);
    QDir().mkpath(QFileInfo(path).absolutePath());

    QJsonArray arr;
    for (const auto &p : list)
        arr.append(p.toJson());

    QJsonObject root{
        {QStringLiteral("activeProfile"), activeId},
        {QStringLiteral("profiles"), arr},
    };

    QSaveFile out(path);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly)) {
        if (errorOut)
            *errorOut = out.errorString();
        return false;
    }
    out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!out.commit()) {
        if (errorOut)
            *errorOut = out.errorString();
        return false;
    }
    return true;
}

bool ProfileManager::ensureOriginalSaveBackup(const QString &gameId, const QString &liveSavePath, QString *errorOut) {
    if (liveSavePath.isEmpty() || !QDir(liveSavePath).exists())
        return true;

    const QString backupDir = originalBackupDir(gameId);
    if (QDir(backupDir).exists())
        return true;

    return copyDirContents(liveSavePath, backupDir, errorOut);
}

ModProfile ProfileManager::createProfile(
    const QString &gameId,
    const QString &name,
    bool copyCurrentSaves,
    const QString &liveSavePath) {
    auto list = profiles(gameId);
    const QString activeId = activeProfileId(gameId);

    QString slug = name.toLower().trimmed();
    slug.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
    slug.remove(QRegularExpression(QStringLiteral("^-|-$")));
    if (slug.isEmpty())
        slug = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);

    QString uniqueId = slug;
    int suffix = 2;
    auto exists = [&list](const QString &id) {
        for (const auto &p : list) {
            if (p.id == id)
                return true;
        }
        return false;
    };
    while (exists(uniqueId))
        uniqueId = QStringLiteral("%1-%2").arg(slug).arg(suffix++);

    ModProfile profile;
    profile.id = uniqueId;
    profile.name = name.trimmed();
    list.append(profile);

    const QString saveDir = profileSaveDir(gameId, profile.id);
    QDir().mkpath(saveDir);
    if (copyCurrentSaves && !liveSavePath.isEmpty() && QDir(liveSavePath).exists())
        copyDirContents(liveSavePath, saveDir);

    saveProfilesState(gameId, activeId, list);
    return profile;
}

bool ProfileManager::deleteProfile(const QString &gameId, const QString &profileId, QString *errorOut) {
    if (profileId == QStringLiteral("vanilla")) {
        if (errorOut)
            *errorOut = QStringLiteral("The Vanilla profile cannot be deleted.");
        return false;
    }

    auto list = profiles(gameId);
    QString activeId = activeProfileId(gameId);
    if (activeId == profileId) {
        if (errorOut)
            *errorOut = QStringLiteral("Switch to another profile before deleting the active one.");
        return false;
    }

    bool removed = false;
    for (int i = 0; i < list.size(); ++i) {
        if (list[i].id == profileId) {
            list.removeAt(i);
            removed = true;
            break;
        }
    }
    if (!removed)
        return false;

    QDir(QDir(m_dataRoot).filePath(QStringLiteral("profiles/%1/%2").arg(gameId, profileId))).removeRecursively();
    return saveProfilesState(gameId, activeId, list, errorOut);
}

bool ProfileManager::switchProfile(
    const QString &gameId,
    const QString &targetProfileId,
    const QString &liveSavePath,
    const QString &sdkModsDir,
    QString *errorOut) {
    auto list = profiles(gameId);
    const QString currentId = activeProfileId(gameId);
    if (currentId == targetProfileId)
        return true;

    bool foundTarget = false;
    for (const auto &p : list) {
        if (p.id == targetProfileId) {
            foundTarget = true;
            break;
        }
    }
    if (!foundTarget) {
        if (errorOut)
            *errorOut = QStringLiteral("Profile not found.");
        return false;
    }

    // Never touch live saves without first preserving the untouched original backup.
    if (!ensureOriginalSaveBackup(gameId, liveSavePath, errorOut))
        return false;

    if (!liveSavePath.isEmpty() && QDir(liveSavePath).exists()) {
        // 1. Snapshot live saves into the outgoing profile's isolated folder.
        const QString currentSaveDir = profileSaveDir(gameId, currentId);
        if (!clearDirContents(currentSaveDir, errorOut))
            return false;
        if (!copyDirContents(liveSavePath, currentSaveDir, errorOut))
            return false;

        // 2. Load the incoming profile's isolated saves into liveSavePath.
        const QString targetSaveDir = profileSaveDir(gameId, targetProfileId);
        QDir().mkpath(targetSaveDir);
        if (!clearDirContents(liveSavePath, errorOut))
            return false;
        if (!copyDirContents(targetSaveDir, liveSavePath, errorOut))
            return false;
    }

    if (!saveProfilesState(gameId, targetProfileId, list, errorOut))
        return false;

    return applyModActivation(gameId, sdkModsDir, errorOut);
}

QList<InstalledMod> ProfileManager::installedMods(const QString &gameId) {
    QList<InstalledMod> result;
    QFile file(modsFilePath(gameId));
    if (!file.open(QIODevice::ReadOnly))
        return result;

    const auto doc = QJsonDocument::fromJson(file.readAll());
    for (const auto &v : doc.object().value(QStringLiteral("mods")).toArray())
        result.append(InstalledMod::fromJson(v.toObject()));
    return result;
}

bool ProfileManager::saveInstalledMods(const QString &gameId, const QList<InstalledMod> &mods, QString *errorOut) {
    const QString path = modsFilePath(gameId);
    QDir().mkpath(QFileInfo(path).absolutePath());

    QJsonArray arr;
    for (const auto &m : mods)
        arr.append(m.toJson());

    QSaveFile out(path);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly)) {
        if (errorOut)
            *errorOut = out.errorString();
        return false;
    }
    out.write(QJsonDocument(QJsonObject{{QStringLiteral("mods"), arr}}).toJson(QJsonDocument::Indented));
    if (!out.commit()) {
        if (errorOut)
            *errorOut = out.errorString();
        return false;
    }
    return true;
}

bool ProfileManager::upsertInstalledMod(const QString &gameId, const InstalledMod &mod, QString *errorOut) {
    auto mods = installedMods(gameId);
    bool updated = false;
    for (auto &existing : mods) {
        if (existing.id == mod.id) {
            existing = mod;
            updated = true;
            break;
        }
    }
    if (!updated)
        mods.append(mod);

    if (!saveInstalledMods(gameId, mods, errorOut))
        return false;

    // Also add to the active profile if enabled (unless it's Vanilla).
    auto profs = profiles(gameId);
    const QString activeId = activeProfileId(gameId);
    for (auto &p : profs) {
        if (p.id == activeId && !p.vanillaSaves) {
            if (mod.enabled && !p.enabledMods.contains(mod.id))
                p.enabledMods.append(mod.id);
            break;
        }
    }
    return saveProfilesState(gameId, activeId, profs, errorOut);
}

bool ProfileManager::removeInstalledMod(
    const QString &gameId,
    const QString &modId,
    const QString &sdkModsDir,
    const QString &textModsDir,
    QString *errorOut) {
    auto mods = installedMods(gameId);
    InstalledMod target;
    int idx = -1;
    for (int i = 0; i < mods.size(); ++i) {
        if (mods[i].id == modId) {
            target = mods[i];
            idx = i;
            break;
        }
    }
    if (idx < 0)
        return false;

    const QString baseDir = (target.kind == QStringLiteral("textmod")) ? textModsDir : sdkModsDir;
    const QString disabledDir = disabledModsDir(sdkModsDir);
    for (const QString &rel : target.files) {
        for (const QString &root : {baseDir, disabledDir}) {
            if (root.isEmpty())
                continue;
            const QString full = QDir(root).filePath(rel);
            QFileInfo fi(full);
            if (fi.isDir())
                QDir(full).removeRecursively();
            else if (fi.exists())
                QFile::remove(full);
        }
    }

    mods.removeAt(idx);
    if (!saveInstalledMods(gameId, mods, errorOut))
        return false;

    auto profs = profiles(gameId);
    const QString activeId = activeProfileId(gameId);
    for (auto &p : profs)
        p.enabledMods.removeAll(modId);
    return saveProfilesState(gameId, activeId, profs, errorOut);
}

bool ProfileManager::setModEnabled(
    const QString &gameId,
    const QString &modId,
    bool enabled,
    const QString &sdkModsDir,
    QString *errorOut) {
    auto profs = profiles(gameId);
    const QString activeId = activeProfileId(gameId);
    for (auto &p : profs) {
        if (p.id == activeId) {
            if (p.vanillaSaves && enabled) {
                if (errorOut)
                    *errorOut = QStringLiteral("Switch out of the Vanilla profile to enable mods.");
                return false;
            }
            if (enabled && !p.enabledMods.contains(modId))
                p.enabledMods.append(modId);
            else if (!enabled)
                p.enabledMods.removeAll(modId);
            break;
        }
    }

    if (!saveProfilesState(gameId, activeId, profs, errorOut))
        return false;

    return applyModActivation(gameId, sdkModsDir, errorOut);
}

bool ProfileManager::applyModActivation(const QString &gameId, const QString &sdkModsDir, QString *errorOut) {
    if (sdkModsDir.isEmpty() || !QDir(sdkModsDir).exists())
        return true;

    const QString activeId = activeProfileId(gameId);
    QStringList activeMods;
    bool isVanilla = false;
    for (const auto &p : profiles(gameId)) {
        if (p.id == activeId) {
            activeMods = p.enabledMods;
            isVanilla = p.vanillaSaves;
            break;
        }
    }

    const QString disabledDir = QDir::cleanPath(disabledModsDir(sdkModsDir));
    QDir().mkpath(disabledDir);

    auto mods = installedMods(gameId);
    for (auto &m : mods) {
        if (m.kind != QStringLiteral("sdkmod"))
            continue;
        const bool shouldEnable = !isVanilla && activeMods.contains(m.id);
        m.enabled = shouldEnable;

        for (const QString &rel : m.files) {
            const QString activePath = QDir(sdkModsDir).filePath(rel);
            const QString inactivePath = QDir(disabledDir).filePath(rel);
            if (shouldEnable && QFileInfo::exists(inactivePath) && !QFileInfo::exists(activePath)) {
                QDir().mkpath(QFileInfo(activePath).absolutePath());
                QFile::rename(inactivePath, activePath);
            } else if (!shouldEnable && QFileInfo::exists(activePath) && !QFileInfo::exists(inactivePath)) {
                QDir().mkpath(QFileInfo(inactivePath).absolutePath());
                QFile::rename(activePath, inactivePath);
            }
        }
    }

    return saveInstalledMods(gameId, mods, errorOut);
}

QVariantMap ProfileManager::loadSettings() const {
    QFile file(QDir(m_dataRoot).filePath(QStringLiteral("settings.json")));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object().toVariantMap();
}

bool ProfileManager::saveSettings(const QVariantMap &settings, QString *errorOut) const {
    const QString path = QDir(m_dataRoot).filePath(QStringLiteral("settings.json"));
    QDir().mkpath(m_dataRoot);

    QSaveFile out(path);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly)) {
        if (errorOut)
            *errorOut = out.errorString();
        return false;
    }
    out.write(QJsonDocument(QJsonObject::fromVariantMap(settings)).toJson(QJsonDocument::Indented));
    if (!out.commit()) {
        if (errorOut)
            *errorOut = out.errorString();
        return false;
    }
    return true;
}

bool ProfileManager::copyDirContents(const QString &srcDir, const QString &dstDir, QString *errorOut) {
    QDir src(srcDir);
    if (!src.exists())
        return true;

    QDir().mkpath(dstDir);
    QDirIterator it(srcDir, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QString rel = src.relativeFilePath(it.filePath());
        const QString dstPath = QDir(dstDir).filePath(rel);
        if (it.fileInfo().isDir()) {
            QDir().mkpath(dstPath);
        } else {
            QDir().mkpath(QFileInfo(dstPath).absolutePath());
            if (QFile::exists(dstPath))
                QFile::remove(dstPath);
            if (!QFile::copy(it.filePath(), dstPath)) {
                if (errorOut)
                    *errorOut = QStringLiteral("Failed to copy %1").arg(rel);
                return false;
            }
        }
    }
    return true;
}

bool ProfileManager::clearDirContents(const QString &dirPath, QString *errorOut) {
    QDir dir(dirPath);
    if (!dir.exists())
        return QDir().mkpath(dirPath);

    for (const auto &entry : dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot)) {
        bool ok = entry.isDir() ? QDir(entry.absoluteFilePath()).removeRecursively()
                                : QFile::remove(entry.absoluteFilePath());
        if (!ok) {
            if (errorOut)
                *errorOut = QStringLiteral("Failed to clear %1").arg(entry.fileName());
            return false;
        }
    }
    return true;
}
