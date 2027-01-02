// SPDX-License-Identifier: MIT
// One HTTP request that is written once and never sent again (spec 006, revision
// 2026-11-25, and spec 015). QNetworkAccessManager in Qt 5.6 resends a request by itself
// when the server closes the connection before a complete status line
// (qhttpnetworkconnectionchannel.cpp, reconnectAttemptsDefault), and has no
// attribute to turn that off. For a request that must reach the player at
// most once, this writes it on its own socket and does not reconnect.
#ifndef BLUOS_ONESHOT_H
#define BLUOS_ONESHOT_H

#include <QByteArray>
#include <QObject>
#include <QTcpSocket>
#include <QTimer>

namespace BluOS {

class OneShotRequest : public QObject
{
    Q_OBJECT

public:
    // Connects and writes the request once: a POST of form, or a GET when that
    // is null; target is the encoded path and query. Deletes itself when the
    // connection ends or the deadline passes.
    OneShotRequest(const QString &host, int port, const QByteArray &target, const QByteArray &form,
                   int deadlineMs, QObject *parent = nullptr);

signals:
    // Once, as soon as the status is known. Whether the request was written, and the
    // HTTP status, 0 without an answer: the player may still have carried it out.
    void answered(bool written, int status);

private:
    void report();
    void finish();

    QTcpSocket m_socket;
    QTimer m_deadline;
    QByteArray m_request;
    QByteArray m_answer;   // up to the end of its status line
    bool m_written = false;
    bool m_reported = false;
    bool m_done = false;
};

} // namespace BluOS

#endif
