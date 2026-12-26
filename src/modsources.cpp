#include "modsources.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrlQuery>

QVariantMap CatalogMod::toVariantMap(bool installed) const {
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("source"), source},
        {QStringLiteral("gameId"), gameId},
        {QStringLiteral("name"), name},
        {QStringLiteral("author"), author},
        {QStringLiteral("version"), version},
        {QStringLiteral("summary"), summary},
        {QStringLiteral("pageUrl"), pageUrl},
        {QStringLiteral("downloadUrl"), downloadUrl},
        {QStringLiteral("remoteId"), remoteId},
        {QStringLiteral("dependencies"), dependencies},
        {QStringLiteral("githubRelease"), githubRelease},
        {QStringLiteral("installed"), installed},
    };
}

NxmLink NxmLink::parse(const QString &urlStr) {
    NxmLink out;
    const QUrl url(urlStr.trimmed());
    if (url.scheme().compare(QStringLiteral("nxm"), Qt::CaseInsensitive) != 0)
        return out;

    out.gameDomain = url.host().toLower();
    // Path format: /mods/<modId>/files/<fileId>
    static const QRegularExpression pathRe(QStringLiteral("^/mods/(\\d+)/files/(\\d+)$"));
    const auto m = pathRe.match(url.path());
    if (!m.hasMatch())
        return out;

    out.modId = m.captured(1);
    out.fileId = m.captured(2);
    const QUrlQuery q(url);
    out.key = q.queryItemValue(QStringLiteral("key"));
    out.expires = q.queryItemValue(QStringLiteral("expires"));
    out.valid = !out.gameDomain.isEmpty() && !out.modId.isEmpty() && !out.fileId.isEmpty();
    return out;
}

ModSources::ModSources(QObject *parent) : QObject(parent) {
    m_nam.setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
}

QNetworkRequest ModSources::makeRequest(const QUrl &url, const QString &nexusApiKey) const {
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("BorderworldsModManager/0.2.0 (Linux)"));
    req.setRawHeader("Accept", "application/json");
    if (!nexusApiKey.isEmpty())
        req.setRawHeader("apikey", nexusApiKey.toUtf8());
    return req;
}

QList<CatalogMod> ModSources::curatedSdkMods(const QString &gameId) {
    if (gameId == QStringLiteral("bl2")) {
        return {
            {QStringLiteral("sdk:bl2-loot-randomizer"), QStringLiteral("sdk-db"), gameId,
             QStringLiteral("Loot Randomizer"), QStringLiteral("RedxYeti"), QStringLiteral("Latest"),
             QStringLiteral("Randomizes loot pools, dedicated drops, and gear sources across Borderlands 2."),
             QStringLiteral("https://github.com/RedxYeti/BL2-Loot-Randomizer"),
             QStringLiteral("RedxYeti/BL2-Loot-Randomizer"), QString(),
             {QStringLiteral("bin:python-sdk")}, true},
            {QStringLiteral("sdk:bl2-enemy-randomizer"), QStringLiteral("sdk-db"), gameId,
             QStringLiteral("Enemy Randomizer"), QStringLiteral("juso40"), QStringLiteral("Latest"),
             QStringLiteral("Randomizes enemy spawns, bosses, and encounters throughout Pandora."),
             QStringLiteral("https://github.com/juso40/bl2sdk_Mods"),
             QStringLiteral("juso40/bl2sdk_Mods"), QString(),
             {QStringLiteral("bin:python-sdk")}, true},
            {QStringLiteral("sdk:bl2-text-mod-loader"), QStringLiteral("sdk-db"), gameId,
             QStringLiteral("Text Mod Loader"), QStringLiteral("apple1417"), QStringLiteral("Latest"),
             QStringLiteral("Auto-executes BLCMM / OpenBLCMM text mods (like UCP, Exodus, Reborn) on launch."),
             QStringLiteral("https://github.com/apple1417/bl-sdk-mods"),
             QStringLiteral("apple1417/bl-sdk-mods"), QString(),
             {QStringLiteral("bin:python-sdk")}, true},
            {QStringLiteral("sdk:bl2-dialog-skipper"), QStringLiteral("sdk-db"), gameId,
             QStringLiteral("Dialog Skipper"), QStringLiteral("apple1417"), QStringLiteral("Latest"),
             QStringLiteral("Skip unskippable NPC dialogue and speed up repeat playthroughs."),
             QStringLiteral("https://bl-sdk.github.io/willow2-mod-db/"),
             QStringLiteral("apple1417/bl-sdk-mods"), QString(),
             {QStringLiteral("bin:python-sdk")}, true},
            {QStringLiteral("sdk:bl2-commander"), QStringLiteral("sdk-db"), gameId,
             QStringLiteral("Commander"), QStringLiteral("mopioid"), QStringLiteral("Latest"),
             QStringLiteral("Save/load positions, toggle speed, and test builds with hotkeys."),
             QStringLiteral("https://github.com/mopioid/Borderlands-Commander"),
             QStringLiteral("mopioid/Borderlands-Commander"), QString(),
             {QStringLiteral("bin:python-sdk")}, true},
        };
    }

    // BL1 & BL1 Enhanced SDK mods
    return {
        {QStringLiteral("sdk:bl1-loot-randomizer"), QStringLiteral("sdk-db"), gameId,
         QStringLiteral("BL1 SDK Mod Database"), QStringLiteral("bl-sdk"), QStringLiteral("Latest"),
         QStringLiteral("Official Willow1 PythonSDK mod collection for Borderlands 1 & GOTY Enhanced."),
         QStringLiteral("https://bl-sdk.github.io/willow1-mod-db/"),
         QStringLiteral("bl-sdk/willow1-mod-manager"), QString(),
         {QStringLiteral("bin:python-sdk")}, true},
    };
}

void ModSources::fetchGameBanana(const QString &gameId, int gbGameId, const QString &query) {
    QUrl url(QStringLiteral("https://gamebanana.com/apiv11/Mod/Index"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("_nPerpage"), QStringLiteral("50"));
    q.addQueryItem(QStringLiteral("_nPage"), QStringLiteral("1"));
    q.addQueryItem(QStringLiteral("_aFilters[Generic_Game]"), QString::number(gbGameId));
    url.setQuery(q);

    auto *reply = m_nam.get(makeRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, gameId, query]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit browseError(QStringLiteral("gamebanana"), reply->errorString());
            return;
        }

        const auto doc = QJsonDocument::fromJson(reply->readAll());
        const auto records = doc.object().value(QStringLiteral("_aRecords")).toArray();
        const QString needle = query.trimmed().toLower();

        QList<CatalogMod> mods;
        for (const auto &v : records) {
            const auto obj = v.toObject();
            const QString idRow = QString::number(obj.value(QStringLiteral("_idRow")).toInteger());
            const QString name = obj.value(QStringLiteral("_sName")).toString();
            const QString author = obj.value(QStringLiteral("_aSubmitter")).toObject().value(QStringLiteral("_sName")).toString();
            const QString pageUrl = obj.value(QStringLiteral("_sProfileUrl")).toString();

            QStringList tags;
            QStringList deps;
            for (const auto &t : obj.value(QStringLiteral("_aTags")).toArray()) {
                const QString tag = t.toString();
                tags.append(tag);
                if (tag.contains(QStringLiteral("SDK"), Qt::CaseInsensitive)
                    && !deps.contains(QStringLiteral("bin:python-sdk"))) {
                    deps.append(QStringLiteral("bin:python-sdk"));
                }
            }
            const QString summary = tags.isEmpty()
                ? QStringLiteral("GameBanana mod for %1").arg(gameId.toUpper())
                : tags.join(QStringLiteral(" · "));

            if (!needle.isEmpty() && !name.toLower().contains(needle)
                && !author.toLower().contains(needle) && !summary.toLower().contains(needle)) {
                continue;
            }

            mods.append(CatalogMod{
                QStringLiteral("gb:%1").arg(idRow),
                QStringLiteral("gamebanana"),
                gameId,
                name,
                author.isEmpty() ? QStringLiteral("GameBanana") : author,
                QString(),
                summary,
                pageUrl,
                QString(),
                idRow,
                deps,
                false,
            });
        }
        emit browseResultsReady(QStringLiteral("gamebanana"), mods);
    });
}

void ModSources::fetchNexus(const QString &gameId, const QString &nexusDomain, const QString &apiKey, const QString &query) {
    if (apiKey.trimmed().isEmpty()) {
        emit browseError(QStringLiteral("nexus"),
            tr("Add your free Nexus Mods API key in Settings to browse Nexus mods in-app."));
        return;
    }

    const QString trimmed = query.trimmed();
    bool isNumericId = false;
    trimmed.toInt(&isNumericId);

    QUrl url;
    if (isNumericId && !trimmed.isEmpty()) {
        url = QUrl(QStringLiteral("https://api.nexusmods.com/v1/games/%1/mods/%2.json").arg(nexusDomain, trimmed));
    } else {
        url = QUrl(QStringLiteral("https://api.nexusmods.com/v1/games/%1/mods/trending.json").arg(nexusDomain));
    }

    auto *reply = m_nam.get(makeRequest(url, apiKey.trimmed()));
    connect(reply, &QNetworkReply::finished, this, [this, reply, gameId, nexusDomain, trimmed, isNumericId]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit browseError(QStringLiteral("nexus"),
                tr("Nexus API error: %1").arg(reply->errorString()));
            return;
        }

        const auto doc = QJsonDocument::fromJson(reply->readAll());
        QJsonArray arr;
        if (doc.isArray())
            arr = doc.array();
        else if (doc.isObject())
            arr.append(doc.object());

        const QString needle = isNumericId ? QString() : trimmed.toLower();
        QList<CatalogMod> mods;
        for (const auto &v : arr) {
            const auto obj = v.toObject();
            const QString modId = QString::number(obj.value(QStringLiteral("mod_id")).toInteger());
            const QString name = obj.value(QStringLiteral("name")).toString();
            const QString author = obj.value(QStringLiteral("author")).toString();
            const QString version = obj.value(QStringLiteral("version")).toString();
            const QString summary = obj.value(QStringLiteral("summary")).toString();
            if (name.isEmpty())
                continue;
            if (!needle.isEmpty() && !name.toLower().contains(needle)
                && !summary.toLower().contains(needle) && !author.toLower().contains(needle)) {
                continue;
            }

            QStringList deps;
            if (summary.contains(QStringLiteral("SDK"), Qt::CaseInsensitive))
                deps.append(QStringLiteral("bin:python-sdk"));
            else if (gameId == QStringLiteral("bl2")
                     && (summary.contains(QStringLiteral("BLCMM"), Qt::CaseInsensitive)
                         || summary.contains(QStringLiteral("text mod"), Qt::CaseInsensitive)))
                deps.append(QStringLiteral("sdk:bl2-text-mod-loader"));

            mods.append(CatalogMod{
                QStringLiteral("nx:%1:%2").arg(nexusDomain, modId),
                QStringLiteral("nexus"),
                gameId,
                name,
                author,
                version,
                summary,
                QStringLiteral("https://www.nexusmods.com/%1/mods/%2").arg(nexusDomain, modId),
                QString(),
                modId,
                deps,
                false,
            });
        }
        emit browseResultsReady(QStringLiteral("nexus"), mods);
    });
}

void ModSources::resolveGitHubReleaseAsset(const QString &repo, const QString &assetMatch, const QString &tag) {
    const QUrl url(QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(repo));
    auto *reply = m_nam.get(makeRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, assetMatch, tag]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit resolveError(tag, tr("GitHub release check failed: %1").arg(reply->errorString()));
            return;
        }

        const auto obj = QJsonDocument::fromJson(reply->readAll()).object();
        const QString version = obj.value(QStringLiteral("tag_name")).toString();
        const auto assets = obj.value(QStringLiteral("assets")).toArray();

        QString fallbackUrl;
        QString fallbackName;
        for (const auto &v : assets) {
            const auto a = v.toObject();
            const QString name = a.value(QStringLiteral("name")).toString();
            const QString dl = a.value(QStringLiteral("browser_download_url")).toString();
            if (dl.isEmpty())
                continue;
            if (!assetMatch.isEmpty() && name.contains(assetMatch, Qt::CaseInsensitive)) {
                emit releaseAssetResolved(tag, dl, version, name);
                return;
            }
            if (fallbackUrl.isEmpty() && (name.endsWith(QStringLiteral(".sdkmod"), Qt::CaseInsensitive)
                                          || name.endsWith(QStringLiteral(".zip"), Qt::CaseInsensitive)
                                          || name.endsWith(QStringLiteral(".tgz"), Qt::CaseInsensitive))) {
                fallbackUrl = dl;
                fallbackName = name;
            }
        }

        if (!fallbackUrl.isEmpty()) {
            emit releaseAssetResolved(tag, fallbackUrl, version, fallbackName);
            return;
        }
        emit resolveError(tag, tr("No downloadable release asset found."));
    });
}

void ModSources::resolveGameBananaDownload(const CatalogMod &mod) {
    const QUrl url(QStringLiteral("https://gamebanana.com/apiv11/Mod/%1/ProfilePage").arg(mod.remoteId));
    auto *reply = m_nam.get(makeRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, mod]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit resolveError(mod.id, reply->errorString());
            return;
        }

        const auto obj = QJsonDocument::fromJson(reply->readAll()).object();
        const auto files = obj.value(QStringLiteral("_aFiles")).toArray();
        if (files.isEmpty()) {
            emit resolveError(mod.id, tr("No files attached to this GameBanana mod."));
            return;
        }
        const auto first = files.first().toObject();
        const QString dlUrl = first.value(QStringLiteral("_sDownloadUrl")).toString();
        const QString fileName = first.value(QStringLiteral("_sFile")).toString();
        if (dlUrl.isEmpty()) {
            emit resolveError(mod.id, tr("GameBanana returned an empty download link."));
            return;
        }
        emit modDownloadResolved(mod, dlUrl, fileName);
    });
}

void ModSources::resolveNexusDownload(const QString &nexusDomain, const QString &modId, const QString &apiKey, const CatalogMod &mod) {
    if (apiKey.trimmed().isEmpty()) {
        emit nexusNeedsBrowser(
            QStringLiteral("https://www.nexusmods.com/%1/mods/%2?tab=files").arg(nexusDomain, modId),
            mod.name);
        return;
    }

    const QUrl filesUrl(QStringLiteral("https://api.nexusmods.com/v1/games/%1/mods/%2/files.json").arg(nexusDomain, modId));
    auto *reply = m_nam.get(makeRequest(filesUrl, apiKey.trimmed()));
    connect(reply, &QNetworkReply::finished, this, [this, reply, nexusDomain, modId, apiKey, mod]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit resolveError(mod.id, tr("Nexus files lookup failed: %1").arg(reply->errorString()));
            return;
        }

        const auto files = QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("files")).toArray();
        QJsonObject chosen;
        for (const auto &v : files) {
            const auto f = v.toObject();
            if (f.value(QStringLiteral("is_primary")).toBool()
                || f.value(QStringLiteral("category_name")).toString() == QStringLiteral("MAIN")) {
                chosen = f;
                break;
            }
        }
        if (chosen.isEmpty() && !files.isEmpty())
            chosen = files.first().toObject();

        const QString fileId = QString::number(chosen.value(QStringLiteral("file_id")).toInteger());
        const QString fileName = chosen.value(QStringLiteral("file_name")).toString();
        if (fileId == QStringLiteral("0") || fileId.isEmpty()) {
            emit resolveError(mod.id, tr("No downloadable files found on Nexus."));
            return;
        }

        const QUrl dlReqUrl(QStringLiteral("https://api.nexusmods.com/v1/games/%1/mods/%2/files/%3/download_link.json")
                                .arg(nexusDomain, modId, fileId));
        auto *dlReply = m_nam.get(makeRequest(dlReqUrl, apiKey.trimmed()));
        connect(dlReply, &QNetworkReply::finished, this, [this, dlReply, nexusDomain, modId, mod, fileName]() {
            dlReply->deleteLater();
            const int status = dlReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (status == 403) {
                // Free Nexus accounts require clicking "Mod Manager Download" in the browser to mint an nxm:// token.
                emit nexusNeedsBrowser(
                    QStringLiteral("https://www.nexusmods.com/%1/mods/%2?tab=files").arg(nexusDomain, modId),
                    mod.name);
                return;
            }
            if (dlReply->error() != QNetworkReply::NoError) {
                emit resolveError(mod.id, tr("Nexus download failed: %1").arg(dlReply->errorString()));
                return;
            }

            const auto arr = QJsonDocument::fromJson(dlReply->readAll()).array();
            if (arr.isEmpty()) {
                emit resolveError(mod.id, tr("Nexus returned no download mirrors."));
                return;
            }
            const QString uri = arr.first().toObject().value(QStringLiteral("URI")).toString();
            emit modDownloadResolved(mod, uri, fileName);
        });
    });
}

void ModSources::resolveNxmDownload(const NxmLink &link, const QString &apiKey) {
    if (!link.valid) {
        emit resolveError(QStringLiteral("nxm"), tr("Invalid nxm:// link."));
        return;
    }
    if (apiKey.trimmed().isEmpty()) {
        emit resolveError(QStringLiteral("nxm"),
            tr("Set your free Nexus Mods API key in Settings before using Mod Manager Download links."));
        return;
    }

    QUrl url(QStringLiteral("https://api.nexusmods.com/v1/games/%1/mods/%2/files/%3/download_link.json")
                 .arg(link.gameDomain, link.modId, link.fileId));
    if (!link.key.isEmpty()) {
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("key"), link.key);
        q.addQueryItem(QStringLiteral("expires"), link.expires);
        url.setQuery(q);
    }

    auto *reply = m_nam.get(makeRequest(url, apiKey.trimmed()));
    connect(reply, &QNetworkReply::finished, this, [this, reply, link]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit resolveError(QStringLiteral("nxm"), tr("Nexus download link failed: %1").arg(reply->errorString()));
            return;
        }
        const auto arr = QJsonDocument::fromJson(reply->readAll()).array();
        if (arr.isEmpty()) {
            emit resolveError(QStringLiteral("nxm"), tr("Nexus returned no download mirrors."));
            return;
        }
        const QString uri = arr.first().toObject().value(QStringLiteral("URI")).toString();
        const QString fileName = QFileInfo(QUrl(uri).path()).fileName();

        CatalogMod mod;
        mod.id = QStringLiteral("nx:%1:%2").arg(link.gameDomain, link.modId);
        mod.source = QStringLiteral("nexus");
        mod.name = QStringLiteral("Nexus Mod #%1").arg(link.modId);
        mod.remoteId = link.modId;
        mod.pageUrl = QStringLiteral("https://www.nexusmods.com/%1/mods/%2").arg(link.gameDomain, link.modId);
        emit modDownloadResolved(mod, uri, fileName.isEmpty() ? QStringLiteral("nexus-mod.zip") : fileName);
    });
}

void ModSources::downloadFile(const QString &urlStr, const QString &destPath, const QString &tag) {
    QDir().mkpath(QFileInfo(destPath).absolutePath());
    auto *file = new QFile(destPath);
    if (!file->open(QIODevice::WriteOnly)) {
        const QString err = file->errorString();
        delete file;
        emit downloadFailed(tag, err);
        return;
    }

    auto *reply = m_nam.get(makeRequest(QUrl(urlStr)));
    connect(reply, &QNetworkReply::readyRead, this, [reply, file]() {
        file->write(reply->readAll());
    });
    connect(reply, &QNetworkReply::downloadProgress, this, [this, tag](qint64 received, qint64 total) {
        if (total > 0)
            emit downloadProgress(tag, static_cast<double>(received) / static_cast<double>(total));
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, destPath, tag]() {
        file->flush();
        file->close();
        file->deleteLater();
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            QFile::remove(destPath);
            emit downloadFailed(tag, reply->errorString());
            return;
        }
        emit downloadFinished(tag, destPath);
    });
}
