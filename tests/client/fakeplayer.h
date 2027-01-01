// SPDX-License-Identifier: MIT
// A minimal in-process stand-in for a player's control port, for tests only.
// It serves fixed documents per path, holds /Status long polls until the
// status changes or the requested timeout passes (and /SyncStatus long polls
// the same way), can redirect a path to
// another server, can leave a request unanswered, and logs every request it
// receives.
// Invented, not measured on a player: every answer closes the connection
// (Connection: close); a held long poll is answered at once on a change or
// exactly at its timeout (API v1.7 §2.1 describes it, the timing is not
// measured); delay() (a slow answer); the 404 page, the error bodies and the
// POST reason phrase. The documents served are each test's own.
#ifndef FAKEPLAYER_H
#define FAKEPLAYER_H

#include <functional>

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPair>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

class FakePlayer : public QObject
{
    Q_OBJECT

public:
    struct Request {
        QString path;
        QUrlQuery query;
        qint64 atMs;
        QByteArray target;   // the request target exactly as sent
        QByteArray method;
        QByteArray body;     // a POST's body as sent
        QByteArray contentType;
    };

    explicit FakePlayer(QObject *parent = nullptr) : QObject(parent)
    {
        m_clock.start();
        connect(&m_server, &QTcpServer::newConnection, this, &FakePlayer::accept);
    }

    bool listen(quint16 port = 0)
    {
        return m_server.listen(QHostAddress(QHostAddress::LocalHost), port);
    }

    // Stops answering and drops every open connection, like a player going away.
    void close()
    {
        m_server.close();
        for (const Held &held : m_held)
            if (held.socket)
                held.socket->abort();
        m_held.clear();
        for (const QPointer<QTcpSocket> &socket : m_silent)
            if (socket)
                socket->abort();
        m_silent.clear();
    }

    quint16 port() const { return m_port ? m_port : m_server.serverPort(); }
    void rememberPort() { m_port = m_server.serverPort(); }

    // The <status> document; its etag attribute must change when it changes.
    void setStatus(const QByteArray &xml) { setDocument(QStringLiteral("/Status"), xml); }

    // A long-polled document (/Status or /SyncStatus). Polls held on its old
    // etag are answered with the new one.
    void setDocument(const QString &path, const QByteArray &xml)
    {
        m_routes.insert(path, xml);
        const QList<Held> held = m_held;
        m_held.clear();
        for (const Held &h : held) {
            if (h.path != path)
                m_held.append(h);
            else if (h.socket)
                respond(h.socket, path, QUrlQuery());
        }
    }

    void serve(const QString &path, const QByteArray &body,
               const QByteArray &contentType = "text/xml")
    {
        m_routes.insert(path, body);
        m_types.insert(path, contentType);
    }

    void redirect(const QString &path, const QUrl &to) { m_redirects.insert(path, to); }
    // Extra header lines ("Name: value\r\n") on this path's answers.
    void addHeaders(const QString &path, const QByteArray &lines) { m_headers.insert(path, lines); }
    // Answers this path from its query, e.g. /Playlist windows.
    void handle(const QString &path, const std::function<QByteArray(const QUrlQuery &)> &handler)
    {
        m_handlers.insert(path, handler);
    }
    // Answers a POST on this path from its query and body, with a status.
    void handlePost(const QString &path,
                    const std::function<QPair<int, QByteArray>(const QUrlQuery &, const QByteArray &)> &handler)
    {
        m_postHandlers.insert(path, handler);
    }
    // Back to a document or a redirect on this path.
    void stopHandling(const QString &path)
    {
        m_handlers.remove(path);
        m_postHandlers.remove(path);
    }
    // Delays every answer on this path (invented: a slow player; spec 002 cites
    // an azzurro observation, not a measurement).
    void delay(const QString &path, int ms) { m_delays.insert(path, ms); }
    void stopDelay(const QString &path) { m_delays.remove(path); }

    // Answers this path with an HTTP error status instead of its document.
    void failWith(const QString &path, int status) { m_failures.insert(path, status); }
    void stopFailing(const QString &path) { m_failures.remove(path); }

    // A matching request on this path is read and logged, then the
    // connection is closed without a byte (drop), or kept open without an
    // answer (hold). Both forms are invented: in the measured NAD update
    // (specs/006-firmware/evidence.md) checks went unanswered, but how each
    // connection ended was not recorded.
    enum Silence { Drop, Hold };
    void silenceIf(const QString &path, const std::function<bool(const QUrlQuery &)> &matches,
                   Silence how)
    {
        m_silences.insert(path, { matches, how });
    }
    void stopSilence(const QString &path) { m_silences.remove(path); }

    QList<Request> requests() const { return m_requests; }
    QList<Request> requests(const QString &path) const
    {
        QList<Request> result;
        for (const Request &r : m_requests)
            if (r.path == path)
                result.append(r);
        return result;
    }

private:
    struct Held {
        QPointer<QTcpSocket> socket;
        QString path;
    };
    struct Silenced {
        std::function<bool(const QUrlQuery &)> matches;
        Silence how;
    };

    static QString etagOf(const QByteArray &xml)
    {
        const int at = xml.indexOf("etag=\"");
        if (at < 0)
            return QString();
        const int end = xml.indexOf('"', at + 6);
        return QString::fromUtf8(xml.mid(at + 6, end - at - 6));
    }

    void accept()
    {
        while (QTcpSocket *socket = m_server.nextPendingConnection()) {
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            // A socket that goes away mid-header leaves no buffer behind.
            connect(socket, &QTcpSocket::disconnected, this, [this, socket]() { m_buffers.remove(socket); });
            connect(socket, &QTcpSocket::readyRead, this, [this, socket]() { read(socket); });
        }
    }

    void read(QTcpSocket *socket)
    {
        QByteArray &buffer = m_buffers[socket];
        buffer += socket->readAll();
        const int end = buffer.indexOf("\r\n\r\n");
        if (end < 0)
            return;
        // A body (POST) may come in a later read.
        int length = 0;
        QByteArray contentType;
        for (const QByteArray &line : buffer.left(end).split('\n')) {
            const QByteArray l = line.trimmed();
            if (l.toLower().startsWith("content-length:"))
                length = l.mid(15).trimmed().toInt();
            else if (l.toLower().startsWith("content-type:"))
                contentType = l.mid(13).trimmed();
        }
        if (buffer.size() < end + 4 + length)
            return;
        const QByteArray body = buffer.mid(end + 4, length);
        const QList<QByteArray> requestLine = buffer.left(buffer.indexOf("\r\n")).split(' ');
        m_buffers.remove(socket);
        if (requestLine.size() < 2)
            return;
        const QByteArray raw = requestLine.at(1);
        const QUrl target = QUrl::fromEncoded(raw);
        const QUrlQuery query(target);
        const QString path = target.path();
        m_requests.append({ path, query, m_clock.elapsed(), raw, requestLine.at(0), body, contentType });
        if (requestLine.at(0) == "POST" && m_postHandlers.contains(path)
                && !m_failures.contains(path)) {
            const auto handler = m_postHandlers.value(path);
            if (!m_delays.contains(path)) {
                answerPost(socket, handler(query, body));
                return;
            }
            // Carried out late, also for a client that no longer waits.
            QPointer<QTcpSocket> guarded(socket);
            QTimer::singleShot(m_delays.value(path), this, [this, guarded, handler, query, body]() {
                answerPost(guarded, handler(query, body));
            });
            return;
        }

        if (m_silences.contains(path) && m_silences.value(path).matches(query)) {
            if (m_silences.value(path).how == Drop)
                socket->disconnectFromHost();
            else
                m_silent.append(socket);
            return;
        }

        if ((path == QLatin1String("/Status") || path == QLatin1String("/SyncStatus"))
                && query.hasQueryItem(QStringLiteral("etag"))
                && query.queryItemValue(QStringLiteral("etag")) == etagOf(m_routes.value(path))) {
            const int timeout = query.queryItemValue(QStringLiteral("timeout")).toInt();
            m_held.append({ socket, path });
            QPointer<QTcpSocket> guarded(socket);
            QTimer::singleShot(timeout * 1000, this, [this, guarded, path]() {
                for (int i = 0; i < m_held.size(); ++i) {
                    if (m_held.at(i).socket == guarded) {
                        m_held.removeAt(i);
                        if (guarded)
                            respond(guarded, path, QUrlQuery());
                        return;
                    }
                }
            });
            return;
        }
        if (m_delays.contains(path)) {
            QPointer<QTcpSocket> guarded(socket);
            QTimer::singleShot(m_delays.value(path), this, [this, guarded, path, query]() {
                if (guarded)
                    respond(guarded, path, query);
            });
            return;
        }
        respond(socket, path, query);
    }

    void answerPost(QTcpSocket *socket, const QPair<int, QByteArray> &answer)
    {
        if (!socket)
            return;
        socket->write("HTTP/1.1 " + QByteArray::number(answer.first)
                      + " X\r\nContent-Type: text/xml\r\n"
                      "Content-Length: " + QByteArray::number(answer.second.size())
                      + "\r\nConnection: close\r\n\r\n" + answer.second);
        socket->disconnectFromHost();
    }

    void respond(QTcpSocket *socket, const QString &path, const QUrlQuery &query)
    {
        QByteArray head;
        QByteArray body;
        if (m_failures.contains(path)) {
            body = "error";
            head = "HTTP/1.1 " + QByteArray::number(m_failures.value(path)) + " Error\r\nContent-Type: text/plain\r\n";
        } else if (m_handlers.contains(path)) {
            body = m_handlers.value(path)(query);
            head = "HTTP/1.1 200 OK\r\nContent-Type: text/xml\r\n";
        } else if (m_redirects.contains(path)) {
            // As the player's /Artwork (NAD C 379, BluOS 4.18.26, 2026-11-28):
            // 301 with a short HTML body.
            const QByteArray to = m_redirects.value(path).toEncoded();
            body = "<a href=\"" + to + "\">Moved Permanently</a>.\n\n";
            head = "HTTP/1.1 301 Moved Permanently\r\nContent-Type: text/html; charset=utf-8\r\nLocation: " + to + "\r\n";
        } else if (m_routes.contains(path)) {
            body = m_routes.value(path);
            head = "HTTP/1.1 200 OK\r\nContent-Type: " + m_types.value(path, "text/xml") + "\r\n";
        } else {
            body = "<html><body>Not found</body></html>";
            head = "HTTP/1.1 404 Not Found\r\nContent-Type: text/html\r\n";
        }
        head += m_headers.value(path);
        head += "Content-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n";
        socket->write(head + body);
        socket->disconnectFromHost();
    }

    // Before m_server, whose sockets still use it when they are deleted.
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QTcpServer m_server;
    quint16 m_port = 0;
    QElapsedTimer m_clock;
    QHash<QString, QByteArray> m_routes;
    QHash<QString, QByteArray> m_types;
    QHash<QString, QUrl> m_redirects;
    QHash<QString, QByteArray> m_headers;
    QHash<QString, int> m_failures;
    QHash<QString, std::function<QByteArray(const QUrlQuery &)>> m_handlers;
    QHash<QString, int> m_delays;
    QHash<QString, std::function<QPair<int, QByteArray>(const QUrlQuery &, const QByteArray &)>> m_postHandlers;
    QList<Held> m_held;
    QHash<QString, Silenced> m_silences;
    QList<QPointer<QTcpSocket>> m_silent;
    QList<Request> m_requests;
};

#endif
