// SPDX-License-Identifier: MIT
#include "oneshot.h"

namespace BluOS {

OneShotRequest::OneShotRequest(const QString &host, int port, const QByteArray &target,
                               const QByteArray &form, int deadlineMs, QObject *parent)
    : QObject(parent)
{
    const QByteArray hostHeader = host.contains(QLatin1Char(':'))
            ? "[" + host.toUtf8() + "]:" + QByteArray::number(port)
            : host.toUtf8() + ":" + QByteArray::number(port);
    m_request = (form.isNull() ? "GET " : "POST ") + target + " HTTP/1.1\r\nHost: " + hostHeader
            + "\r\nConnection: close\r\n";
    if (!form.isNull()) {
        m_request += "Content-Type: application/x-www-form-urlencoded\r\nContent-Length: "
                + QByteArray::number(form.size()) + "\r\n";
    }
    m_request += "\r\n" + form;

    connect(&m_socket, &QTcpSocket::connected, this, [this]() {
        // Written once; nothing below writes again.
        m_written = m_socket.write(m_request) == m_request.size();
    });
    connect(&m_socket, &QTcpSocket::readyRead, this, [this]() {
        const QByteArray read = m_socket.readAll();
        if (!m_answer.contains('\n'))
            m_answer += read;
        if (m_answer.contains('\n'))
            report();
    });
    connect(&m_socket, &QTcpSocket::disconnected, this, &OneShotRequest::finish);
    connect(&m_socket, static_cast<void (QAbstractSocket::*)(QAbstractSocket::SocketError)>(&QAbstractSocket::error),
            this, &OneShotRequest::finish);

    m_deadline.setSingleShot(true);
    connect(&m_deadline, &QTimer::timeout, this, &OneShotRequest::finish);
    m_deadline.start(deadlineMs);
    m_socket.connectToHost(host, quint16(port));
}

void OneShotRequest::finish()
{
    if (m_done)
        return;
    m_done = true;
    m_deadline.stop();
    m_socket.abort();
    deleteLater();
    report();
}

void OneShotRequest::report()
{
    if (m_reported)
        return;
    m_reported = true;
    // "HTTP/1.1 200 OK"
    const QList<QByteArray> line = m_answer.left(m_answer.indexOf('\n')).split(' ');
    const bool http = m_answer.contains('\n') && m_answer.startsWith("HTTP/");
    emit answered(m_written, http ? line.value(1).toInt() : 0);
}

} // namespace BluOS
