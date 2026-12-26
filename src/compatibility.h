#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include "gameinfo.h"
#include "profilemanager.h"

struct CompatibilityIssue {
    QString severity;    // "ok", "warning", "error"
    QString title;
    QString detail;
    QString fixAction;   // "", "install_sdk", "install_dep:<modId>", "install_openblcmm"
    QString fixLabel;

    QVariantMap toVariantMap() const;
};

class CompatibilityChecker {
public:
    static QList<CompatibilityIssue> evaluate(
        const DetectedGame &game,
        const ModProfile &activeProfile,
        const QList<InstalledMod> &installedMods,
        bool hasOriginalBackup);
};
