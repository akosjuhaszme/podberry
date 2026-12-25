// SPDX-License-Identifier: MIT
#include "Http.h"
#include "Player.h"
#include "Podcasts.h"

#include <QTextCodec>
#include <bb/cascades/AbstractCover>
#include <bb/cascades/AbstractPane>
#include <bb/cascades/Application>
#include <bb/cascades/QmlDocument>

using namespace bb::cascades;

Q_DECL_EXPORT int main(int argc, char **argv)
{
    // Qt 4 reads C string literals as Latin-1 by default; our sources are UTF-8.
    QTextCodec::setCodecForCStrings(QTextCodec::codecForName("UTF-8"));
    QTextCodec::setCodecForTr(QTextCodec::codecForName("UTF-8"));
    Application app(argc, argv);
    QCoreApplication::setOrganizationName("PodBerry");
    QCoreApplication::setApplicationName("PodBerry");
    httpGlobalInit();
    Player player;
    Podcasts podcasts;
    QObject::connect(&podcasts, SIGNAL(filesChanged()), &player, SLOT(rescan()));
    QObject::connect(&podcasts, SIGNAL(logLine(QString)), &player, SLOT(log(QString)));
    QmlDocument *qml = QmlDocument::create("asset:///main.qml").parent(&app);
    qml->setContextProperty("_player", &player);
    qml->setContextProperty("_podcasts", &podcasts);
    AbstractPane *root = qml->createRootObject<AbstractPane>();
    Application::instance()->setScene(root);
    // Active Frame on the home screen.
    QmlDocument *coverQml = QmlDocument::create("asset:///cover.qml").parent(&app);
    coverQml->setContextProperty("_player", &player);
    AbstractCover *cover = coverQml->hasErrors() ? 0 : coverQml->createRootObject<AbstractCover>();
    if (cover)
        Application::instance()->setCover(cover);
    else // the system then shows a small picture of the app itself
        player.log("home screen frame: could not be created");
    return Application::exec();
}
