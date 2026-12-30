#include "Application.h"
#include "settings/INISettingsObject.h"
#include "modplatform/ftb/FTBPackInstallTask.h"
#include "minecraft/MinecraftInstance.h"
#include <QNetworkAccessManager>
#include <QTimer>
#include <QJsonDocument>
#include <QFile>
#include <QDir>
int main(int argc,char** argv) {
    Application app(argc,argv);
    if (app.status()!=Application::Failed || app.settings()) return 2;
    app.m_settings=std::make_unique<INISettingsObject>(QStringLiteral("test.ini"));
    app.settings()->registerSetting("UserAgentOverride","PrismLauncher-Local/12.0.0");
    app.settings()->registerSetting("RequestTimeout",15);
    app.settings()->registerSetting("NumberOfConcurrentDownloads",4);
    app.settings()->registerSetting("NetworkRetryLimit",1);
    app.settings()->registerSetting("DownloadGameFilesDuringInstanceCreation",false);
    app.m_network=std::make_unique<QNetworkAccessManager>();
    QFile f("manifest.json"); if(!f.open(QIODevice::ReadOnly))return 3;
    const auto raw=f.readAll();
    FTB::PackInstallTask task(FTB::Modpack{},"1.27.0");
    task.setStagingPath(QDir::currentPath());
    if(!FTB::loadVersion(task.m_version,QJsonDocument::fromJson(raw).object()))return 4;
    task.setProperty("ftbManifest",raw);task.m_state=Task::State::Running;
    QEventLoop loop;QObject::connect(&task,&Task::finished,&loop,&QEventLoop::quit);
    QTimer::singleShot(430000,&loop,&QEventLoop::quit);
    task.onCreateInstanceSucceeded();loop.exec();
    return task.wasSuccessful()?0:5;
}
