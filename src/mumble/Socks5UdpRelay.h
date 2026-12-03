// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_MUMBLE_SOCKS5UDPRELAY_H_
#define MUMBLE_MUMBLE_SOCKS5UDPRELAY_H_

#include "HostAddress.h"

#include <QtCore/QByteArray>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtNetwork/QHostAddress>

#include <array>
#include <cstddef>

class QHostInfo;
class QTcpSocket;
class QTimer;

namespace Socks5Udp {

enum class ProxyKind { None, Http, Socks5 };

/// Whether voice has to be tunneled through the TCP control connection.
/// HTTP proxies can't carry UDP at all, SOCKS5 proxies only if the user enabled UDP forwarding.
bool tcpModeForced(ProxyKind proxy, bool forceTcpSetting, bool socks5UdpEnabled);

/// RFC 1928 section 7 header size for an IPv6 destination (the largest one we produce).
constexpr std::size_t MAX_HEADER_SIZE = 22;

/// Writes the UDP request header for the given destination into out (at least MAX_HEADER_SIZE bytes).
/// IPv4 (and IPv4-mapped IPv6) destinations use ATYP 1. Returns the header size, or 0 for an invalid address.
std::size_t writeHeader(unsigned char *out, const QHostAddress &destination, quint16 port);

/// Parses the UDP request header at the start of data. Returns the header size (= payload offset),
/// or 0 if the header is incomplete, fragmented or uses an unsupported address type.
std::size_t parseHeader(const unsigned char *data, std::size_t len, QHostAddress &address, quint16 &port);

/// The data plane of an established association. Written by the network thread,
/// read by the audio thread; the owner has to guard it with a lock.
struct Route {
	/// Voice is supposed to go through a SOCKS5 relay (whether or not it is ready yet).
	bool viaProxy = false;
	/// The association is established and datagrams can be sent to the relay.
	bool ready = false;

	QHostAddress relayAddress;
	quint16 relayPort = 0;
	HostAddress serverAddress;
	quint16 serverPort = 0;

	std::array< unsigned char, MAX_HEADER_SIZE > header = {};
	std::size_t headerSize                              = 0;

	/// Marks the association as ready. Returns false if the server address can't be encoded.
	bool activate(const QHostAddress &relay, quint16 relayPort, const QHostAddress &server, quint16 serverPort);
	void reset();

	/// Validates a datagram received from sender. Returns the payload offset, or 0 if it has to be dropped
	/// (not from the relay, malformed or fragmented header, or not originating from the server).
	std::size_t unwrap(const QHostAddress &sender, quint16 senderPort, const unsigned char *data,
					   std::size_t len) const;
};

} // namespace Socks5Udp

/// Establishes a SOCKS5 UDP association (RFC 1928, RFC 1929) over its own, unproxied TCP control connection.
/// The association lives as long as this object and its control connection.
class Socks5UdpRelay : public QObject {
private:
	Q_OBJECT
	Q_DISABLE_COPY(Socks5UdpRelay)

public:
	struct Config {
		QString proxyHost;
		quint16 proxyPort = 0;
		QString username;
		QString password;
		int timeoutMsec = 10000;
	};

	explicit Socks5UdpRelay(QObject *parent = nullptr);
	~Socks5UdpRelay() override;

	void start(const Config &config);

	bool isEstablished() const;
	QHostAddress relayAddress() const;
	quint16 relayPort() const;

signals:
	/// The relay accepts datagrams on the given endpoint.
	void established(const QHostAddress &relayAddress, quint16 relayPort);
	/// The association could not be established.
	void failed(const QString &reason);
	/// A previously established association ended.
	void lost(const QString &reason);

private:
	enum class State { Idle, Resolving, Connecting, Greeting, Authenticating, Associating, Established, Finished };

	void onLookupFinished(const QHostInfo &info);
	void connectToProxy();
	void onConnected();
	void onReadyRead();
	void onSocketClosed();
	void onTimeout();

	void sendAssociate();
	void fail(const QString &reason);

	Config m_config;
	State m_state        = State::Idle;
	QTcpSocket *m_socket = nullptr;
	QTimer *m_timer      = nullptr;
	int m_lookupId       = -1;
	QByteArray m_buffer;
	QHostAddress m_proxyAddress;
	QHostAddress m_relayAddress;
	quint16 m_relayPort = 0;
};

#endif // MUMBLE_MUMBLE_SOCKS5UDPRELAY_H_
