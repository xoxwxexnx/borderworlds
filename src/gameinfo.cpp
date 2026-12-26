#include "gameinfo.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextStream>

QString DetectedGame::launchOptions() const {
    return QStringLiteral("WINEDLLOVERRIDES=\"%1\" %command% -pf_tricks=vcrun2022").arg(spec.dllOverride);
}

QString DetectedGame::sdkModsPath() const {
    if (installPath.isEmpty())
        return {};
    return QDir(installPath).filePath(spec.sdkModsRelPath);
}

QString DetectedGame::textModsPath() const {
    if (installPath.isEmpty())
        return {};
    return QDir(installPath).filePath(QStringLiteral("Binaries/Mods"));
}

QVariantMap DetectedGame::toVariantMap() const {
    return {
        {QStringLiteral("id"), spec.id},
        {QStringLiteral("name"), spec.displayName},
        {QStringLiteral("shortName"), spec.shortName},
        {QStringLiteral("steamAppId"), spec.steamAppId},
        {QStringLiteral("installPath"), installPath},
        {QStringLiteral("prefixPath"), prefixPath},
        {QStringLiteral("savePath"), savePath},
        {QStringLiteral("iniPath"), iniPath},
        {QStringLiteral("installed"), installed},
        {QStringLiteral("windowsVersion"), windowsVersion},
        {QStringLiteral("nativeLinuxBuild"), nativeLinuxBuild},
        {QStringLiteral("sdkInstalled"), sdkInstalled},
        {QStringLiteral("dllOverrideSet"), dllOverrideSet},
        {QStringLiteral("vcRuntimeInstalled"), vcRuntimeInstalled},
        {QStringLiteral("launchOptions"), launchOptions()},
        {QStringLiteral("nexusDomain"), spec.nexusDomain},
        {QStringLiteral("gameBananaId"), spec.gameBananaId},
        {QStringLiteral("supportsOpenBlcmm"), spec.supportsOpenBlcmm},
    };
}

QList<GameSpec> GameDetector::allSpecs() {
    return {
        GameSpec{
            QStringLiteral("bl2"),
            QStringLiteral("Borderlands 2"),
            QStringLiteral("BL2"),
            QStringLiteral("49520"),
            QStringLiteral("Borderlands 2"),
            QStringLiteral("bl-sdk/willow2-mod-manager"),
            QStringLiteral("willow2-sdk.zip"),
            QStringLiteral("ddraw=n,b"),
            QStringLiteral("ddraw"),
            false,
            QStringLiteral("Binaries/Win32/Borderlands2.exe"),
            QStringLiteral("Binaries/Win32/ddraw.dll"),
            QStringLiteral("sdk_mods"),
            QStringLiteral("borderlands2"),
            4970,
            QStringLiteral("Documents/My Games/Borderlands 2/WillowGame/SaveData"),
            QStringLiteral("Documents/My Games/Borderlands 2/WillowGame/Config/WillowInput.ini"),
            true,
        },
        GameSpec{
            QStringLiteral("bl1e"),
            QStringLiteral("Borderlands GOTY Enhanced"),
            QStringLiteral("BL1 Enhanced"),
            QStringLiteral("729040"),
            QStringLiteral("BorderlandsGOTYEnhanced"),
            QStringLiteral("bl-sdk/willow1-mod-manager"),
            QStringLiteral("bl1-enhanced-sdk.zip"),
            QStringLiteral("dinput8=n,b"),
            QStringLiteral("dinput8"),
            true,
            QStringLiteral("Binaries/Win64/BorderlandsGOTY.exe"),
            QStringLiteral("Binaries/Win64/dinput8.dll"),
            QStringLiteral("sdk_mods"),
            QStringLiteral("borderlands"),
            2789,
            QStringLiteral("Documents/My Games/Borderlands Game of the Year/WillowGame/SaveData"),
            QStringLiteral("Documents/My Games/Borderlands Game of the Year/WillowGame/Config/WillowInput.ini"),
            false,
        },
        GameSpec{
            QStringLiteral("bl1"),
            QStringLiteral("Borderlands GOTY"),
            QStringLiteral("BL1 Classic"),
            QStringLiteral("8980"),
            QStringLiteral("Borderlands"),
            QStringLiteral("bl-sdk/willow1-mod-manager"),
            QStringLiteral("bl1-sdk.zip"),
            QStringLiteral("dsound=n,b"),
            QStringLiteral("dsound"),
            false,
            QStringLiteral("Binaries/Borderlands.exe"),
            QStringLiteral("Binaries/dsound.dll"),
            QStringLiteral("sdk_mods"),
            QStringLiteral("borderlands"),
            2789,
            QStringLiteral("Documents/My Games/Borderlands/WillowGame/SaveData"),
            QStringLiteral("Documents/My Games/Borderlands/WillowGame/Config/WillowInput.ini"),
            false,
        },
    };
}

GameSpec GameDetector::specForId(const QString &gameId) {
    for (const auto &spec : allSpecs()) {
        if (spec.id == gameId)
            return spec;
    }
    return allSpecs().constFirst();
}

QString GameDetector::gameIdForNexusDomain(const QString &domain) {
    const QString lower = domain.toLower();
    if (lower == QStringLiteral("borderlands2"))
        return QStringLiteral("bl2");
    if (lower == QStringLiteral("borderlands"))
        return QStringLiteral("bl1e");
    return {};
}

QStringList GameDetector::findSteamLibraries(const QStringList &steamRoots) {
    QStringList roots = steamRoots;
    if (roots.isEmpty()) {
        const QString home = QDir::homePath();
        roots = {
            home + QStringLiteral("/.local/share/Steam"),
            home + QStringLiteral("/.steam/steam"),
            home + QStringLiteral("/.steam/root"),
            home + QStringLiteral("/.var/app/com.valvesoftware.Steam/.local/share/Steam"),
        };
    }

    QStringList libraries;
    auto addUnique = [&libraries](const QString &path) {
        const QString clean = QDir::cleanPath(path);
        if (!clean.isEmpty() && QDir(clean).exists() && !libraries.contains(clean))
            libraries.append(clean);
    };

    static const QRegularExpression pathRe(QStringLiteral("\"path\"\\s+\"([^\"]+)\""));

    for (const QString &root : roots) {
        if (!QDir(root).exists())
            continue;
        addUnique(root);

        QFile vdf(QDir(root).filePath(QStringLiteral("steamapps/libraryfolders.vdf")));
        if (!vdf.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;

        const QString text = QString::fromUtf8(vdf.readAll());
        auto it = pathRe.globalMatch(text);
        while (it.hasNext()) {
            const auto match = it.next();
            QString libPath = match.captured(1);
            libPath.replace(QStringLiteral("\\\\"), QStringLiteral("/"));
            addUnique(libPath);
        }
    }

    return libraries;
}

bool GameDetector::isSdkInstalled(const GameSpec &spec, const QString &installPath) {
    if (installPath.isEmpty() || !QDir(installPath).exists())
        return false;

    const QDir dir(installPath);
    if (QFileInfo::exists(dir.filePath(spec.sdkDllRelPath)))
        return true;

    // Some SDK versions place the DLL in Binaries/Win32 or root; check both alongside sdk_mods.
    const bool hasSdkModsDir = QDir(dir.filePath(spec.sdkModsRelPath)).exists();
    const QString dllName = QFileInfo(spec.sdkDllRelPath).fileName();
    return hasSdkModsDir && (
        QFileInfo::exists(dir.filePath(dllName)) ||
        QFileInfo::exists(dir.filePath(QStringLiteral("Binaries/") + dllName)) ||
        QFileInfo::exists(dir.filePath(QStringLiteral("Binaries/Win32/") + dllName)) ||
        QFileInfo::exists(dir.filePath(QStringLiteral("Binaries/Win64/") + dllName))
    );
}

static QString resolveCaseInsensitive(const QString &baseDir, const QString &relPath) {
    QDir current(baseDir);
    const QStringList parts = relPath.split('/', Qt::SkipEmptyParts);
    for (int i = 0; i < parts.size(); ++i) {
        const QString &part = parts[i];
        const QString direct = current.filePath(part);
        if (QFileInfo::exists(direct)) {
            if (i + 1 == parts.size())
                return QDir::cleanPath(direct);
            current = QDir(direct);
            continue;
        }
        // Match case-insensitively on Linux filesystems (e.g. "My games" vs "My Games").
        QString matched;
        if (current.exists()) {
            const auto entries = current.entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
            for (const QString &entry : entries) {
                if (entry.compare(part, Qt::CaseInsensitive) == 0) {
                    matched = current.filePath(entry);
                    break;
                }
            }
        }
        if (matched.isEmpty()) {
            // Append remaining segments as-is if the folder doesn't exist yet.
            return QDir::cleanPath(current.filePath(parts.mid(i).join('/')));
        }
        if (i + 1 == parts.size())
            return QDir::cleanPath(matched);
        current = QDir(matched);
    }
    return QDir::cleanPath(baseDir);
}

static QString findSaveOrIniInPrefix(const QString &prefixDir, const QString &relPath) {
    const QDir pfx(prefixDir);
    const QString userRoot = pfx.filePath(QStringLiteral("drive_c/users/steamuser"));
    const QString primary = resolveCaseInsensitive(userRoot, relPath);
    if (QFileInfo::exists(primary))
        return primary;

    // Older Wine/Proton prefixes use "My Documents" instead of "Documents".
    QString altRel = relPath;
    if (altRel.startsWith(QStringLiteral("Documents/"), Qt::CaseInsensitive))
        altRel.replace(0, 10, QStringLiteral("My Documents/"));
    const QString alt = resolveCaseInsensitive(userRoot, altRel);
    if (QFileInfo::exists(alt))
        return alt;

    return primary;
}

DetectedGame GameDetector::detectOne(
    const GameSpec &spec,
    const QString &customPath,
    const QStringList &libraries) {
    DetectedGame info;
    info.spec = spec;

    const QStringList libs = libraries.isEmpty() ? findSteamLibraries() : libraries;

    if (!customPath.isEmpty() && QDir(customPath).exists()) {
        info.installPath = QDir::cleanPath(customPath);
        info.installed = true;
    } else {
        for (const QString &lib : libs) {
            const QString candidate = QDir(lib).filePath(
                QStringLiteral("steamapps/common/") + spec.steamFolderName);
            if (QDir(candidate).exists()) {
                info.installPath = QDir::cleanPath(candidate);
                info.installed = true;
                break;
            }
        }
    }

    // Locate Proton prefix across Steam libraries.
    for (const QString &lib : libs) {
        const QString pfx = QDir(lib).filePath(
            QStringLiteral("steamapps/compatdata/%1/pfx").arg(spec.steamAppId));
        if (QDir(pfx).exists()) {
            info.prefixPath = QDir::cleanPath(pfx);
            info.savePath = findSaveOrIniInPrefix(pfx, spec.saveRelPath);
            info.iniPath = findSaveOrIniInPrefix(pfx, spec.iniRelPath);
            break;
        }
    }

    if (info.installed) {
        const QDir gameDir(info.installPath);
        info.windowsVersion = QFileInfo::exists(gameDir.filePath(spec.exeRelPath));
        info.nativeLinuxBuild = !info.windowsVersion
            && (QFileInfo::exists(gameDir.filePath(QStringLiteral("Borderlands2")))
                || QFileInfo::exists(gameDir.filePath(QStringLiteral("steamassets"))));
        info.sdkInstalled = isSdkInstalled(spec, info.installPath);
    }

    if (!info.prefixPath.isEmpty()) {
        info.dllOverrideSet = isDllOverrideSet(info.prefixPath, spec.dllName);
        info.vcRuntimeInstalled = isVcRuntimeInstalled(info.prefixPath, spec.is64Bit);
    }

    return info;
}

QList<DetectedGame> GameDetector::detectAll(
    const QMap<QString, QString> &customPaths,
    const QStringList &steamRoots) {
    const QStringList libs = findSteamLibraries(steamRoots);
    QList<DetectedGame> result;
    for (const auto &spec : allSpecs())
        result.append(detectOne(spec, customPaths.value(spec.id), libs));
    return result;
}

bool GameDetector::isDllOverrideSet(const QString &prefixPath, const QString &dllName) {
    if (prefixPath.isEmpty() || dllName.isEmpty())
        return false;
    QFile file(QDir(prefixPath).filePath(QStringLiteral("user.reg")));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    bool inSection = false;
    const QString keyPrefix = QStringLiteral("\"%1\"=").arg(dllName.toLower());
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString trimmed = in.readLine().trimmed();
        if (trimmed.startsWith('[')) {
            inSection = trimmed.startsWith(QStringLiteral("[Software\\\\Wine\\\\DllOverrides]"), Qt::CaseInsensitive);
            continue;
        }
        if (inSection && trimmed.toLower().startsWith(keyPrefix) && trimmed.contains(QStringLiteral("native"), Qt::CaseInsensitive))
            return true;
    }
    return false;
}

bool GameDetector::ensureDllOverrideInPrefix(const QString &prefixPath, const QString &dllName, QString *errorOut) {
    if (prefixPath.isEmpty() || dllName.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("Proton prefix not found.");
        return false;
    }
    const QString regPath = QDir(prefixPath).filePath(QStringLiteral("user.reg"));
    QFile inFile(regPath);
    if (!inFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorOut)
            *errorOut = QStringLiteral("Could not open Proton user.reg: %1").arg(inFile.errorString());
        return false;
    }

    QStringList lines;
    QTextStream in(&inFile);
    while (!in.atEnd())
        lines.append(in.readLine());
    inFile.close();

    const QString entry = QStringLiteral("\"%1\"=\"native,builtin\"").arg(dllName);
    const QString keyPrefix = QStringLiteral("\"%1\"=").arg(dllName.toLower());

    bool inSection = false;
    bool updated = false;
    int insertIdx = -1;

    for (int i = 0; i < lines.size(); ++i) {
        const QString trimmed = lines[i].trimmed();
        if (trimmed.startsWith('[')) {
            if (inSection && !updated)
                insertIdx = i;
            inSection = trimmed.startsWith(QStringLiteral("[Software\\\\Wine\\\\DllOverrides]"), Qt::CaseInsensitive);
            continue;
        }
        if (inSection && trimmed.toLower().startsWith(keyPrefix)) {
            lines[i] = entry;
            updated = true;
            break;
        }
    }

    if (!updated) {
        if (insertIdx >= 0) {
            lines.insert(insertIdx, entry);
        } else if (inSection) {
            lines.append(entry);
        } else {
            lines.append(QString());
            lines.append(QStringLiteral("[Software\\\\Wine\\\\DllOverrides]"));
            lines.append(entry);
        }
    }

    QSaveFile out(regPath);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (errorOut)
            *errorOut = out.errorString();
        return false;
    }
    QTextStream ts(&out);
    for (const QString &line : lines)
        ts << line << '\n';
    if (!out.commit()) {
        if (errorOut)
            *errorOut = out.errorString();
        return false;
    }
    return true;
}

bool GameDetector::isVcRuntimeInstalled(const QString &prefixPath, bool is64Bit) {
    if (prefixPath.isEmpty())
        return false;
    // Microsoft's native vcruntime140.dll is ~90-120 KB; Wine's builtin stub is ~57 KB.
    const QString rel = is64Bit
        ? QStringLiteral("drive_c/windows/system32/vcruntime140.dll")
        : QStringLiteral("drive_c/windows/syswow64/vcruntime140.dll");
    const QFileInfo fi(QDir(prefixPath).filePath(rel));
    return fi.exists() && fi.size() > 75000;
}

QString GameDetector::findProtonWine(const QStringList &steamRoots) {
    const QStringList libs = findSteamLibraries(steamRoots);
    QStringList candidates;
    for (const QString &lib : libs) {
        // Prefer GE-Proton in compatibilitytools.d, then Proton in steamapps/common.
        for (const QString &sub : {QStringLiteral("compatibilitytools.d"), QStringLiteral("steamapps/common")}) {
            const QDir dir(QDir(lib).filePath(sub));
            if (!dir.exists())
                continue;
            const auto entries = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
            for (const auto &entry : entries) {
                if (!entry.fileName().contains(QStringLiteral("Proton"), Qt::CaseInsensitive))
                    continue;
                for (const QString &binRel : {QStringLiteral("files/bin/wine"), QStringLiteral("dist/bin/wine")}) {
                    const QString wine = QDir(entry.absoluteFilePath()).filePath(binRel);
                    if (QFileInfo::exists(wine))
                        candidates.append(wine);
                }
            }
        }
    }
    if (!candidates.isEmpty())
        return candidates.first();
    return QStandardPaths::findExecutable(QStringLiteral("wine"));
}

QString GameDetector::readConsoleKey(const QString &iniPath) {
    QFile file(iniPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QStringLiteral("Tilde");

    static const QRegularExpression re(QStringLiteral("^\\s*ConsoleKey\\s*=\\s*(\\S+)"));
    QTextStream in(&file);
    while (!in.atEnd()) {
        const auto m = re.match(in.readLine());
        if (m.hasMatch())
            return m.captured(1);
    }
    return QStringLiteral("Tilde");
}

bool GameDetector::writeConsoleKey(const QString &iniPath, const QString &keyName, QString *errorOut) {
    if (iniPath.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("INI path not found.");
        return false;
    }

    QFileInfo fi(iniPath);
    QDir().mkpath(fi.absolutePath());

    QStringList lines;
    if (QFile file(iniPath); file.exists()) {
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            if (errorOut)
                *errorOut = file.errorString();
            return false;
        }
        QTextStream in(&file);
        while (!in.atEnd())
            lines.append(in.readLine());
    }

    bool inConsoleSection = false;
    bool updated = false;
    int insertIdx = -1;
    for (int i = 0; i < lines.size(); ++i) {
        const QString trimmed = lines[i].trimmed();
        if (trimmed.startsWith('[')) {
            if (inConsoleSection && !updated)
                insertIdx = i;
            inConsoleSection = (trimmed.compare(QStringLiteral("[Engine.Console]"), Qt::CaseInsensitive) == 0);
            continue;
        }
        if (inConsoleSection && trimmed.startsWith(QStringLiteral("ConsoleKey="), Qt::CaseInsensitive)) {
            lines[i] = QStringLiteral("ConsoleKey=%1").arg(keyName);
            updated = true;
            break;
        }
    }

    if (!updated) {
        if (insertIdx >= 0) {
            lines.insert(insertIdx, QStringLiteral("ConsoleKey=%1").arg(keyName));
        } else if (inConsoleSection) {
            lines.append(QStringLiteral("ConsoleKey=%1").arg(keyName));
        } else {
            if (!lines.isEmpty() && !lines.last().isEmpty())
                lines.append(QString());
            lines.append(QStringLiteral("[Engine.Console]"));
            lines.append(QStringLiteral("ConsoleKey=%1").arg(keyName));
        }
    }

    QSaveFile out(iniPath);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (errorOut)
            *errorOut = out.errorString();
        return false;
    }
    QTextStream ts(&out);
    for (const QString &line : lines)
        ts << line << '\n';
    if (!out.commit()) {
        if (errorOut)
            *errorOut = out.errorString();
        return false;
    }
    return true;
}
