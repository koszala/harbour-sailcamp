#include <QGuiApplication>
#include <QQuickView>
#include <QtQml>
#include <sailfishapp.h>

#include "Episode.h"
#include "EpisodeModel.h"
#include "Player.h"
#include "TrackModel.h"

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    app->setOrganizationName(QStringLiteral("com.koszala"));
    app->setApplicationName(QStringLiteral("sailcamp"));

    const char *uri = "harbour.sailcamp";
    qmlRegisterType<EpisodeModel>(uri, 1, 0, "EpisodeModel");
    qmlRegisterType<Episode>(uri, 1, 0, "Episode");
    qmlRegisterUncreatableType<TrackModel>(uri, 1, 0, "TrackModel",
                                           QStringLiteral("Use Episode.tracks"));

    qmlRegisterUncreatableType<Player>(uri, 1, 0, "Player",
                                       QStringLiteral("Use the global 'player'"));

    Player *player = new Player(app.data());
    player->restoreLastSession();

    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->rootContext()->setContextProperty(QStringLiteral("player"), player);
    view->setSource(SailfishApp::pathToMainQml());
    view->show();

    return app->exec();
}
