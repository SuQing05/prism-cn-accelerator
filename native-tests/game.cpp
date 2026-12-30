#include "Application.h"
#include "settings/INISettingsObject.h"
#include "net/HttpMetaCache.h"
#include "net/Request.h"
#include "net/ChecksumValidator.h"
#include <QNetworkAccessManager>
#include <QDir>
#include <QFile>
#include <QTimer>
#include <QElapsedTimer>
int main(int argc,char** argv) {
    Application app(argc,argv);
    if (app.status()!=Application::Failed || app.settings()) return 2;
    app.m_settings=std::make_unique<INISettingsObject>(QStringLiteral("test.ini"));
    app.settings()->registerSetting("UserAgentOverride","PrismLauncher-Local/12.0.0");
    app.settings()->registerSetting("RequestTimeout",20);
    app.m_network=std::make_unique<QNetworkAccessManager>();
    app.m_metacache=std::make_unique<HttpMetaCache>("metacache");
    app.m_metacache->addBase("libraries",QDir::currentPath());
    QFile list("hashes");if(!list.open(QIODevice::ReadOnly))return 3;
    QElapsedTimer clock;clock.start();
    while (!list.atEnd()) {
        const auto h=QString::fromLatin1(list.readLine().trimmed());
        const bool jar=h=="29589b5f87ed335a6c7e7ee6a5775f81f97ecb84";
        auto url=QUrl("https://bmclapi2.bangbang93.com/"+(jar?QString("maven/org/lwjgl/lwjgl/3.3.3/lwjgl-3.3.3.jar"):"assets/"+h.left(2)+"/"+h));
        auto req=jar?Net::Request::makeCached(url,app.metacache()->resolveEntry("libraries",h)):Net::Request::makeFile(url,h);
        req->setNetwork(app.network());req->addValidator(new Net::ChecksumValidator(QCryptographicHash::Sha1,h));
        QEventLoop loop; QObject::connect(req.data(),&Task::finished,&loop,&QEventLoop::quit);
        QTimer::singleShot(40000,&loop,&QEventLoop::quit);req->start();if(req->isRunning())loop.exec();
        fprintf(stdout,"%s %lldms %s\n",qPrintable(req->url().host()),clock.restart(),req->wasSuccessful()?"OK":"failed");
        if (!req->wasSuccessful())return 4;
    }
    return 0;
}
