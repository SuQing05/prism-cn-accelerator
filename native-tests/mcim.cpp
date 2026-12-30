// SPDX-License-Identifier: GPL-3.0-only
// Link the real Launcher_logic archive. Only the transport is scripted.
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QFile>
#include <QDir>
#include <algorithm>
#include <cstring>
#include "Application.h"
#include "settings/INISettingsObject.h"
#include "net/Request.h"
#include "net/GameRoutes.h"
#include "net/ChecksumValidator.h"

namespace {
const QByteArray payload("verified test bytes");

class Reply final : public QNetworkReply {
    QByteArray pending;
public:
    explicit Reply(const QNetworkRequest& request) {
        setRequest(request);
        setUrl(request.url());
        setOperation(QNetworkAccessManager::GetOperation);
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
    }
    qint64 bytesAvailable() const override { return pending.size() + QNetworkReply::bytesAvailable(); }
    qint64 readData(char* dest, qint64 size) override {
        if (pending.isEmpty()) return isFinished() ? -1 : 0;
        auto n = std::min<qint64>(size, pending.size());
        std::memcpy(dest, pending.constData(), n);
        pending.remove(0, n);
        return n;
    }
    void chunk(QByteArray data) {
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, 200);
        pending = std::move(data);
        emit readyRead();
    }
    void finish(int status, NetworkError err = NoError) {
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, status);
        if (err != NoError) {
            setError(err, "scripted failure");
            emit errorOccurred(err);
        }
        setFinished(true);
        emit finished();
    }
    void abort() override { finish(0, OperationCanceledError); }
};

class Transport final : public QNetworkAccessManager {
public:
    QList<QUrl> urls;
    Reply* current = nullptr;
    bool headersOK = true;
    QNetworkReply* createRequest(Operation op, const QNetworkRequest& req, QIODevice*) override {
        urls.append(req.url());
        const bool mirror = req.url().host() == "mod.mcimirror.top";
        const bool managed = qEnvironmentVariable("TEST_CASE").startsWith("game-") && qEnvironmentVariable("TEST_CASE") != "game-query";
        headersOK &= op == GetOperation && (req.hasRawHeader("X-Test-Origin") == (!mirror && !managed));
        if (mirror) headersOK &= req.transferTimeout() == 8000;
        return current = new Reply(req); // owned by Net::Request
    }
};

class OriginHeader final : public Net::HeaderProxy {
public:
    QList<Net::HeaderPair> headers(const QNetworkRequest&) const override {
        return {{"X-Test-Origin", "only-at-origin"}};
    }
};

bool run(const QString& mode) {
    QUrl origin(mode == "forge" ? "https://edge.forgecdn.net/files/1234/567/Test%20Mod.jar"
                                : "https://cdn.modrinth.com/data/p/versions/v/Test%20Mod.jar");
    const bool game = mode.startsWith("game-");
    if (game) origin = QUrl("https://bmclapi2.bangbang93.com/assets/ab/ab01234567890123456789012345678901234567");
    if (mode=="game-lib") origin = QUrl("https://bmclapi2.bangbang93.com/maven/org/lwjgl/lwjgl/3.3.3/lwjgl-3.3.3.jar");
    if (mode=="game-query") origin.setQuery("source=fixture");
    if (mode=="query") origin.setQuery("source=fixture");
    QUrl mirror(origin);
    mirror.setHost("mod.mcimirror.top");
    if (game) {
        mirror.setHost("resources.download.minecraft.net");
        mirror.setPath(origin.path().mid(7));
        if (mode=="game-lib") { mirror.setHost("libraries.minecraft.net");mirror.setPath(origin.path().mid(6)); }
        if (mode=="game-reverse") { Net::GameRoutes::history["assets"].issued=1; }
    }
    const bool direct = mode == "none" || mode == "empty" || mode == "disabled" || mode == "query" || mode=="game-query" || mode=="game-reverse";
    const bool fallback = mode == "corrupt" || mode == "timeout" || mode == "http204" || mode == "both-corrupt";
    QList<QUrl> expected{direct ? origin : mirror};
    if (fallback || mode=="game-429" || mode=="game-corrupt" || mode=="game-lib") expected.append(origin);
    if (mode=="game-reverse") expected.append(mirror);

    const QString path = QDir::current().absoluteFilePath("result.jar");
    Transport transport;
    auto task = Net::Request::makeFile(origin, path);
    task->setNetwork(&transport);
    task->addHeaderProxy(std::make_unique<OriginHeader>());
    if (mode != "none") {
        const auto alg = mode == "forge" ? QCryptographicHash::Sha1 : QCryptographicHash::Sha512;
        const auto digest = mode == "empty" ? QByteArray{} : QCryptographicHash::hash(payload, alg);
        task->addValidator(new Net::ChecksumValidator(alg, digest));
    }
    int finished = 0, succeeded = 0, aborted = 0, failed = 0;
    QObject::connect(task.data(), &Task::finished, &transport, [&] { ++finished; });
    QObject::connect(task.data(), &Task::succeeded, &transport, [&] { ++succeeded; });
    QObject::connect(task.data(), &Task::aborted, &transport, [&] { ++aborted; });
    QObject::connect(task.data(), &Task::failed, &transport, [&] { ++failed; });
    if (mode=="game-both-limited") {
        auto& st=Net::GameRoutes::history["assets"];
        st.limited[0]=st.limited[1]=QDateTime::currentMSecsSinceEpoch()+90000;
        task->start();
        if (!transport.urls.isEmpty() || finished) return false;
        task->abort();
        return aborted==1 && finished==1 && !QFile::exists(path);
    }
    task->start();
    // Drive events only after Request has connected to the reply. No real network or sleeps.
    bool clean = true;
    for (int i = 0; i < expected.size(); ++i) {
        if (transport.urls.size() != i + 1 || finished || QFile::exists(path)) { clean = false; break; }
        auto* reply = transport.current;
        if (!i && (mode=="game-429" || mode=="game-reverse")) {
            reply->finish(429,QNetworkReply::UnknownContentError);
        } else if (!i && mode == "cancel") {
            reply->chunk("partial");
            task->abort();
        } else if (!i && (mode == "timeout" || mode=="game-lib")) {
            reply->chunk("partial");
            reply->finish(0, QNetworkReply::TimeoutError);
        } else if (!i && mode == "http204") {
            reply->finish(204);
        } else {
            reply->chunk((!i && (mode == "corrupt" || mode=="game-corrupt")) || mode == "both-corrupt" ? QByteArray("wrong") : payload);
            reply->finish(200);
        }
    }
    const bool cancel = mode == "cancel", reject = mode == "both-corrupt", success = !cancel && !reject;
    const auto state = cancel ? Task::State::AbortedByUser : reject ? Task::State::Failed : Task::State::Succeeded;
    QFile result(path);
    const bool fileOK = success ? result.open(QIODevice::ReadOnly) && result.readAll() == payload : !result.exists();
    const bool ok = clean && fileOK && transport.urls == expected && transport.headersOK && task->getState() == state
                    && finished == 1 && succeeded == success && aborted == cancel && failed == reject;
    if (!ok) qDebug().noquote() << mode << "got" << transport.urls << "expected" << expected << "headers/file/clean"
                         << transport.headersOK << fileOK << clean << "finished/success/abort/failure"
                         << finished << succeeded << aborted << failed;
    task.reset();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    if (mode=="game-429" || mode=="game-reverse") {
        auto& st=Net::GameRoutes::history["assets"];
        if (st.choose(QDateTime::currentMSecsSinceEpoch()) != (mode=="game-429" ? 1 : 0)) return false;
    }
    return ok;
}
} // namespace

int main(int argc, char** argv) {
    // --offline without --launch returns before migration, IPC, network setup or UI.
    // The runner uses -fno-access-control to inject only the two settings Request reads.
    Application app(argc, argv);
    if (app.status() != Application::Failed || app.settings()) return 2;
    app.m_settings = std::make_unique<INISettingsObject>(QStringLiteral("test.ini"));
    app.settings()->registerSetting(QStringLiteral("UserAgentOverride"), QStringLiteral("offline-test"));
    app.settings()->registerSetting(QStringLiteral("RequestTimeout"), 30);
    qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString& m) { fprintf(stderr,"%s\n",qPrintable(m)); });
    return run(qEnvironmentVariable("TEST_CASE")) ? 0 : 1;
}
