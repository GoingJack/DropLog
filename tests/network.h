#pragma once

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <algorithm>
#include <cstring>

namespace testdata
{
struct Response {
    int status;
    QByteArray content;
    int delay = 1;
};

class Reply final : public QNetworkReply
{
  public:
    Reply(const QNetworkRequest &req, const Response &r, QObject *parent)
        : QNetworkReply(parent), body(r.content)
    {
        setRequest(req);
        setUrl(req.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, r.status);
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        QTimer::singleShot(r.delay, this, [this] {
            if (isFinished())
                return;
            setFinished(true);
            emit readyRead();
            emit finished();
        });
    }
    void abort() override
    {
        if (isFinished())
            return;
        setError(OperationCanceledError, "cancelled");
        setFinished(true);
        emit finished();
    }
    qint64 bytesAvailable() const override { return body.size() + QNetworkReply::bytesAvailable(); }

  protected:
    qint64 readData(char *dst, qint64 length) override
    {
        if (body.isEmpty())
            return -1;
        const auto n = std::min<qint64>(length, body.size());
        std::memcpy(dst, body.constData(), size_t(n));
        body.remove(0, n);
        return n;
    }

  private:
    QByteArray body;
};

class Network final : public QNetworkAccessManager
{
  public:
    QList<QNetworkRequest> seen;
    QList<Response> script;
    int active = 0, peak = 0;

  protected:
    QNetworkReply *createRequest(Operation, const QNetworkRequest &req, QIODevice *) override
    {
        seen.append(req);
        auto *response = new Reply(req, script.empty() ? Response{500, {}} : script.takeFirst(), this);
        ++active;
        peak = qMax(active, peak);
        connect(response, &QNetworkReply::finished, this, [this] { --active; });
        return response;
    }
};
} // namespace testdata
