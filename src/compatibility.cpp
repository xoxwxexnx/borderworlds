#include "compatibility.h"

#include <QMap>
#include <QSet>

QVariantMap CompatibilityIssue::toVariantMap() const {
    return {
        {QStringLiteral("severity"), severity},
        {QStringLiteral("title"), title},
        {QStringLiteral("detail"), detail},
        {QStringLiteral("fixAction"), fixAction},
        {QStringLiteral("fixLabel"), fixLabel},
    };
}

QList<CompatibilityIssue> CompatibilityChecker::evaluate(
    const DetectedGame &game,
    const ModProfile &activeProfile,
    const QList<InstalledMod> &installedMods,
    bool hasOriginalBackup) {
    QList<CompatibilityIssue> issues;

    if (!game.installed) {
        issues.append({
            QStringLiteral("error"),
            QStringLiteral("%1 not detected").arg(game.spec.displayName),
            QStringLiteral("Set the game install directory in Settings or install via Steam (Proton)."),
            QString(),
            QString(),
        });
        return issues;
    }

    // 0. Windows / Proton build verification (catches the outdated native Linux port)
    if (!game.windowsVersion) {
        issues.append({
            QStringLiteral("error"),
            game.nativeLinuxBuild
                ? QStringLiteral("Native Linux build detected (%1)").arg(game.spec.shortName)
                : QStringLiteral("Windows build not found (%1)").arg(game.spec.shortName),
            QStringLiteral("Expected %1. PythonSDK modding requires the Windows version via Steam Proton: right-click %2 in Steam → Properties → Compatibility → Force Proton Experimental.")
                .arg(game.spec.exeRelPath, game.spec.displayName),
            QString(),
            QString(),
        });
    } else {
        issues.append({
            QStringLiteral("ok"),
            QStringLiteral("Windows build verified (%1)").arg(game.spec.shortName),
            QStringLiteral("Detected %1 — compatible with Proton and PythonSDK.").arg(game.spec.exeRelPath),
            QString(),
            QString(),
        });
    }

    QList<InstalledMod> enabled;
    QSet<QString> installedIds;
    QSet<QString> enabledIds;
    bool hasSdkMods = false;
    bool hasTextMods = false;

    for (const auto &m : installedMods) {
        installedIds.insert(m.id);
        if (m.enabled && !activeProfile.vanillaSaves) {
            enabled.append(m);
            enabledIds.insert(m.id);
            if (m.kind == QStringLiteral("sdkmod"))
                hasSdkMods = true;
            else if (m.kind == QStringLiteral("textmod"))
                hasTextMods = true;
        }
    }

    // 1. PythonSDK presence check
    if (!game.sdkInstalled) {
        issues.append({
            hasSdkMods || hasTextMods ? QStringLiteral("error") : QStringLiteral("warning"),
            QStringLiteral("PythonSDK missing for %1").arg(game.spec.shortName),
            hasSdkMods
                ? QStringLiteral("Enabled SDK mods require PythonSDK (%1) to load.").arg(game.spec.sdkAssetName)
                : QStringLiteral("Install PythonSDK before downloading SDK mods."),
            QStringLiteral("install_sdk"),
            QStringLiteral("Install PythonSDK"),
        });
    } else {
        issues.append({
            QStringLiteral("ok"),
            QStringLiteral("PythonSDK detected (%1)").arg(game.spec.shortName),
            QStringLiteral("Steam launch options: %1").arg(game.launchOptions()),
            QString(),
            QString(),
        });
    }

    // 1b. Proton DLL override check in user.reg (ensures SDK actually injects!)
    if (!game.prefixPath.isEmpty() && game.sdkInstalled) {
        if (!game.dllOverrideSet) {
            issues.append({
                QStringLiteral("error"),
                QStringLiteral("Proton DLL override missing (%1)").arg(game.spec.dllName),
                QStringLiteral("Wine/Proton ignores %1.dll unless overridden in user.reg or Steam Launch Options. Click Fix to inject it directly into the Proton prefix.")
                    .arg(game.spec.dllName),
                QStringLiteral("fix_dll_override"),
                QStringLiteral("Apply DLL Override"),
            });
        } else {
            issues.append({
                QStringLiteral("ok"),
                QStringLiteral("Proton DLL override active (%1=native,builtin)").arg(game.spec.dllName),
                QStringLiteral("Configured directly in Proton prefix user.reg."),
                QString(),
                QString(),
            });
        }

        // 1c. Visual C++ 2022 Runtime check (required by PythonSDK 3.x / Python 3.14)
        if (!game.vcRuntimeInstalled) {
            issues.append({
                QStringLiteral("error"),
                QStringLiteral("Visual C++ 2022 Runtime missing in Proton prefix"),
                QStringLiteral("PythonSDK requires Microsoft VC++ 2022 (vcrun2022) to inject the in-game MODS menu. Wine's builtin stub is currently active."),
                QStringLiteral("install_vcrun"),
                QStringLiteral("Install VC++ 2022"),
            });
        } else {
            issues.append({
                QStringLiteral("ok"),
                QStringLiteral("Visual C++ 2022 Runtime verified"),
                QStringLiteral("Microsoft vcruntime140.dll is installed in the Proton prefix."),
                QString(),
                QString(),
            });
        }
    }

    // 2. Text Mod Loader dependency check for BL2 text mods
    if (hasTextMods && game.spec.id == QStringLiteral("bl2")
        && !enabledIds.contains(QStringLiteral("sdk:text-mod-loader"))) {
        issues.append({
            QStringLiteral("warning"),
            QStringLiteral("Text Mod Loader not active"),
            QStringLiteral("You have BL2 text/patch mods enabled. Install Text Mod Loader to auto-execute them on launch."),
            QStringLiteral("install_dep:sdk:text-mod-loader"),
            QStringLiteral("Install Text Mod Loader"),
        });
    }

    // 3. Explicit mod dependency checks
    for (const auto &m : enabled) {
        for (const QString &dep : m.dependencies) {
            if (dep == QStringLiteral("bin:python-sdk")) {
                // Already handled above
                continue;
            }
            if (!installedIds.contains(dep)) {
                issues.append({
                    QStringLiteral("error"),
                    QStringLiteral("Missing dependency for %1").arg(m.name),
                    QStringLiteral("Requires '%1', which is not installed yet.").arg(dep),
                    QStringLiteral("install_dep:%1").arg(dep),
                    QStringLiteral("Install Dependency"),
                });
            } else if (!enabledIds.contains(dep)) {
                issues.append({
                    QStringLiteral("warning"),
                    QStringLiteral("Disabled dependency for %1").arg(m.name),
                    QStringLiteral("Requires '%1', which is installed but currently disabled in this profile.").arg(dep),
                    QStringLiteral("enable_dep:%1").arg(dep),
                    QStringLiteral("Enable Dependency"),
                });
            }
        }
    }

    // 4. Overlapping file conflict detection between enabled mods
    QMap<QString, QString> fileOwners;
    for (const auto &m : enabled) {
        for (const QString &f : m.files) {
            const QString key = f.toLower();
            if (fileOwners.contains(key) && fileOwners.value(key) != m.name) {
                issues.append({
                    QStringLiteral("error"),
                    QStringLiteral("File conflict: %1").arg(f),
                    QStringLiteral("Both '%1' and '%2' install '%3'. Disable one to avoid unpredictable behavior.")
                        .arg(fileOwners.value(key), m.name, f),
                    QString(),
                    QString(),
                });
            } else {
                fileOwners.insert(key, m.name);
            }
        }
    }

    // 5. Save isolation / backup health check
    if (game.prefixPath.isEmpty()) {
        issues.append({
            QStringLiteral("warning"),
            QStringLiteral("Proton prefix not found yet"),
            QStringLiteral("Launch %1 once with Steam Proton to initialize SaveData and WillowInput.ini.")
                .arg(game.spec.shortName),
            QString(),
            QString(),
        });
    } else if (hasOriginalBackup) {
        issues.append({
            QStringLiteral("ok"),
            QStringLiteral("Original saves safely backed up"),
            QStringLiteral("Active profile '%1' uses an isolated SaveData directory.").arg(activeProfile.name),
            QString(),
            QString(),
        });
    }

    return issues;
}
