#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class BorderworldsTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void detectsSteamLibraryAndGame() {
        QTemporaryDir steamDir;
        QDir root(steamDir.path());
        QVERIFY(root.mkpath("steamapps/common/Borderlands 2/Binaries/Win32"));
        // Proton creates lowercase "My games" on Linux; verify case-insensitive resolution!
        QVERIFY(root.mkpath("steamapps/compatdata/49520/pfx/drive_c/users/steamuser/Documents/My games/Borderlands 2/WillowGame/SaveData"));
        QVERIFY(write(root.filePath("steamapps/common/Borderlands 2/Binaries/Win32/Borderlands2.exe"), "exe"));
        QVERIFY(write(root.filePath("steamapps/common/Borderlands 2/Binaries/Win32/ddraw.dll"), "dll"));

        const auto games = GameDetector::detectAll({}, {steamDir.path()});
        QCOMPARE(games.size(), 3);
        QCOMPARE(games[0].spec.id, QString("bl2"));
        QVERIFY(games[0].installed);
        QVERIFY(games[0].windowsVersion);
        QVERIFY(!games[0].nativeLinuxBuild);
        QVERIFY(games[0].sdkInstalled);
        QVERIFY(QDir(games[0].savePath).exists());
        QVERIFY(games[0].savePath.contains("My games"));
        QVERIFY(games[0].launchOptions().contains("ddraw=n,b"));
    }

    void detectsNativeLinuxBuildAsIncompatible() {
        QTemporaryDir steamDir;
        QDir root(steamDir.path());
        QVERIFY(root.mkpath("steamapps/common/Borderlands 2"));
        QVERIFY(write(root.filePath("steamapps/common/Borderlands 2/Borderlands2"), "elf"));

        const auto games = GameDetector::detectAll({}, {steamDir.path()});
        QVERIFY(games[0].installed);
        QVERIFY(!games[0].windowsVersion);
        QVERIFY(games[0].nativeLinuxBuild);

        ModProfile profile;
        profile.id = "modded";
        profile.name = "Modded";
        const auto issues = CompatibilityChecker::evaluate(games[0], profile, {}, false);
        bool sawLinuxErr = false;
        for (const auto &i : issues) {
            if (i.severity == "error" && i.title.contains("Native Linux build"))
                sawLinuxErr = true;
        }
        QVERIFY(sawLinuxErr);
    }

    void separatesSavesAcrossProfiles() {
        QTemporaryDir dir;
        const QString liveSave = dir.filePath("live_saves");
        const QString sdkMods = dir.filePath("sdk_mods");
        QVERIFY(QDir().mkpath(liveSave));
        QVERIFY(QDir().mkpath(sdkMods));
        QVERIFY(write(liveSave + "/Save0001.sav", "vanilla-character"));

        ProfileManager pm(dir.filePath("data"));
        // Default active profile is "modded"; create a "Randomizer" profile with empty saves.
        const auto rando = pm.createProfile("bl2", "Randomizer", false, liveSave);
        QCOMPARE(rando.name, QString("Randomizer"));

        QString err;
        QVERIFY2(pm.switchProfile("bl2", rando.id, liveSave, sdkMods, &err), qPrintable(err));
        // Original untouched backup must exist.
        QVERIFY(QFile::exists(pm.originalBackupDir("bl2") + "/Save0001.sav"));
        // Live saves are now the isolated Randomizer profile (empty).
        QCOMPARE(pm.countSaveFiles(liveSave), 0);
        QVERIFY(write(liveSave + "/Save0002.sav", "rando-character"));

        // Switch back to modded: Save0001 returns, Save0002 stays isolated in Randomizer.
        QVERIFY2(pm.switchProfile("bl2", "modded", liveSave, sdkMods, &err), qPrintable(err));
        QVERIFY(QFile::exists(liveSave + "/Save0001.sav"));
        QVERIFY(!QFile::exists(liveSave + "/Save0002.sav"));
        QVERIFY(QFile::exists(pm.profileSaveDir("bl2", rando.id) + "/Save0002.sav"));
    }

    void togglesModFilesOnDisk() {
        QTemporaryDir dir;
        const QString sdkMods = dir.filePath("game/sdk_mods");
        QVERIFY(QDir().mkpath(sdkMods));
        QVERIFY(write(sdkMods + "/LootRandomizer.sdkmod", "zipdata"));

        ProfileManager pm(dir.filePath("data"));
        InstalledMod mod;
        mod.id = "sdk:loot";
        mod.name = "Loot Randomizer";
        mod.source = "sdk-db";
        mod.kind = "sdkmod";
        mod.files = {"LootRandomizer.sdkmod"};
        mod.enabled = true;
        QVERIFY(pm.upsertInstalledMod("bl2", mod));

        QString err;
        QVERIFY2(pm.setModEnabled("bl2", "sdk:loot", false, sdkMods, &err), qPrintable(err));
        QVERIFY(!QFile::exists(sdkMods + "/LootRandomizer.sdkmod"));

        QVERIFY2(pm.setModEnabled("bl2", "sdk:loot", true, sdkMods, &err), qPrintable(err));
        QVERIFY(QFile::exists(sdkMods + "/LootRandomizer.sdkmod"));
    }

    void parsesNxmUrlsAndConsoleKey() {
        const auto link = NxmLink::parse("nxm://borderlands2/mods/50/files/1234?key=abc&expires=999");
        QVERIFY(link.valid);
        QCOMPARE(link.gameDomain, QString("borderlands2"));
        QCOMPARE(link.modId, QString("50"));
        QCOMPARE(link.fileId, QString("1234"));
        QCOMPARE(link.key, QString("abc"));

        QTemporaryDir dir;
        const QString ini = dir.filePath("WillowInput.ini");
        QString err;
        QVERIFY2(GameDetector::writeConsoleKey(ini, "F6", &err), qPrintable(err));
        QCOMPARE(GameDetector::readConsoleKey(ini), QString("F6"));
    }

    void compatibilityCheckerFindsMissingDepsAndFileConflicts() {
        DetectedGame game;
        game.spec = GameDetector::specForId("bl2");
        game.installed = true;
        game.windowsVersion = true;
        game.sdkInstalled = false;
        game.prefixPath = "/tmp/pfx";

        ModProfile profile;
        profile.id = "modded";
        profile.name = "Modded";
        profile.vanillaSaves = false;

        InstalledMod modA;
        modA.id = "mod:a";
        modA.name = "Mod A";
        modA.kind = "sdkmod";
        modA.files = {"shared.sdkmod"};
        modA.dependencies = {"sdk:text-mod-loader"};
        modA.enabled = true;

        InstalledMod modB;
        modB.id = "mod:b";
        modB.name = "Mod B";
        modB.kind = "sdkmod";
        modB.files = {"shared.sdkmod"};
        modB.enabled = true;

        const auto issues = CompatibilityChecker::evaluate(game, profile, {modA, modB}, true);
        bool sawMissingSdk = false;
        bool sawMissingDep = false;
        bool sawConflict = false;
        for (const auto &i : issues) {
            if (i.fixAction == "install_sdk")
                sawMissingSdk = true;
            if (i.fixAction == "install_dep:sdk:text-mod-loader")
                sawMissingDep = true;
            if (i.title.contains("File conflict"))
                sawConflict = true;
        }
        QVERIFY(sawMissingSdk);
        QVERIFY(sawMissingDep);
        QVERIFY(sawConflict);
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(dir.filePath("data"), {dir.filePath("steam")});

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        // Switch pages with keyboard shortcuts 1-6 (including Settings).
        QTest::keyClick(window, Qt::Key_2);
        QCOMPARE(window->property("page").toInt(), 1);
        QTest::keyClick(window, Qt::Key_4);
        QCOMPARE(window->property("page").toInt(), 3);
        QTest::keyClick(window, Qt::Key_6);
        QCOMPARE(window->property("page").toInt(), 5);
        QTest::keyClick(window, Qt::Key_1);
        QCOMPARE(window->property("page").toInt(), 0);

        // The launch button caption reads on the accent: black on fallback yellow.
        auto *button = item(window->contentItem(), "launchButton");
        QVERIFY(button);
        QCOMPARE(button->property("contentItem").value<QQuickItem *>()->property("color").value<QColor>(),
                 theme.accentForeground());

        auto *help = window->findChild<QObject *>("helpPopup");
        QVERIFY(help);
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(BorderworldsTests)
#include "borderworlds_tests.moc"
