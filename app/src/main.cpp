// SPDX-License-Identifier: MIT
#include "BackgroundTimer.h"
#include "Feedback.h"
#include "Http.h"
#include "Importer.h"
#include "Player.h"
#include "Podcasts.h"

#include <QTextCodec>
#include <QTimer>
#include <bb/cascades/AbstractCover>
#include <bb/cascades/AbstractPane>
#include <bb/cascades/Application>
#include <bb/cascades/QmlDocument>
#include <bb/system/InvokeManager>
#include <bb/system/InvokeRequest>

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
    BackgroundTimer background;
    bb::system::InvokeManager invoke;
    Importer importer;
    // A tap on a notification, or files from the Share menu: see bar-descriptor.xml.
    QObject::connect(&invoke, SIGNAL(invoked(const bb::system::InvokeRequest &)), &podcasts, SLOT(onInvoked(const bb::system::InvokeRequest &)));
    QObject::connect(&invoke, SIGNAL(invoked(const bb::system::InvokeRequest &)), &importer, SLOT(onInvoked(const bb::system::InvokeRequest &)));
    QObject::connect(&importer, SIGNAL(imported()), &player, SLOT(showAudiobooks()));
    QObject::connect(&importer, SIGNAL(logLine(QString)), &player, SLOT(log(QString)));
    QObject::connect(&background, SIGNAL(message(QString)), &player, SLOT(log(QString)));
    QObject::connect(&podcasts, SIGNAL(filesChanged()), &player, SLOT(rescan()));
    QObject::connect(&podcasts, SIGNAL(logLine(QString)), &player, SLOT(log(QString)));
    Feedback feedback("akosjuhaszme+bb@gmail.com", "https://github.com/akosjuhaszme/podberry/issues/new/choose");
    QmlDocument *qml = QmlDocument::create("asset:///main.qml").parent(&app);
    qml->setContextProperty("_player", &player);
    qml->setContextProperty("_feedback", &feedback);
    qml->setContextProperty("_podcasts", &podcasts);
    qml->setContextProperty("_background", &background);
    qml->setContextProperty("_importer", &importer);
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
    // The system takes the timer only from an app in the foreground, so not at once.
    QTimer::singleShot(3000, &background, SLOT(ensure()));
    return Application::exec();
}
