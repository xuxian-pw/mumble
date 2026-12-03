// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "Socks5UdpRelay.h"

#include <QtCore/QTimer>
#include <QtNetwork/QHostInfo>
#include <QtNetwork/QNetworkProxy>
#include <QtNetwork/QTcpSocket>

#include <cstring>

namespace Socks5Udp {

namespace {
	constexpr unsigned char VERSION           = 0x05;
	constexpr unsigned char AUTH_VERSION      = 0x01;
	constexpr unsigned char METHOD_NONE       = 0x00;
	constexpr unsigned char METHOD_USERPASS   = 0x02;
	constexpr unsigned char METHOD_REJECTED   = 0xFF;
	constexpr unsigned char CMD_UDP_ASSOCIATE = 0x03;
	constexpr unsigned char ATYP_IPV4         = 0x01;
	constexpr unsigned char ATYP_DOMAIN       = 0x03;
	constexpr unsigned char ATYP_IPV6         = 0x04;

	constexpr std::size_t IPV4_HEADER_SIZE = 10;
	constexpr std::size_t IPV6_HEADER_SIZE = 22;

	void writePort(unsigned char *out, quint16 port) {
		out[0] = static_cast< unsigned char >(port >> 8);
		out[1] = static_cast< unsigned char >(port & 0xFF);
	}

	quint16 readPort(const unsigned char *in) { return static_cast< quint16 >((in[0] << 8) | in[1]); }

	bool isUnspecified(const QHostAddress &address) {
		return address == QHostAddress(QHostAddress::AnyIPv4) || address == QHostAddress(QHostAddress::AnyIPv6);
	}

	QString replyCodeToString(unsigned char code) {
		switch (code) {
			case 0x01:
				return QStringLiteral("general SOCKS server failure");
			case 0x02:
				return QStringLiteral("connection not allowed by ruleset");
			case 0x03:
				return QStringLiteral("network unreachable");
			case 0x04:
				return QStringLiteral("host unreachable");
			case 0x05:
				return QStringLiteral("connection refused");
			case 0x06:
				return QStringLiteral("TTL expired");
			case 0x07:
				return QStringLiteral("command not supported");
			case 0x08:
				return QStringLiteral("address type not supported");
			default:
				return QStringLiteral("unknown error 0x%1").arg(static_cast< int >(code), 2, 16, QLatin1Char('0'));
		}
	}
} // namespace

bool tcpModeForced(ProxyKind proxy, bool forceTcpSetting, bool socks5UdpEnabled) {
	switch (proxy) {
		case ProxyKind::None:
			return forceTcpSetting;
		case ProxyKind::Http:
			return true;
		case ProxyKind::Socks5:
			return forceTcpSetting || !socks5UdpEnabled;
	}

	return true;
}

std::size_t writeHeader(unsigned char *out, const QHostAddress &destination, quint16 port) {
	if (destination.isNull()) {
		return 0;
	}

	// RSV(2) FRAG(1)
	out[0] = 0;
	out[1] = 0;
	out[2] = 0;

	bool isIPv4        = false;
	const quint32 ipv4 = destination.toIPv4Address(&isIPv4);
	if (isIPv4) {
		out[3] = ATYP_IPV4;
		out[4] = static_cast< unsigned char >(ipv4 >> 24);
		out[5] = static_cast< unsigned char >((ipv4 >> 16) & 0xFF);
		out[6] = static_cast< unsigned char >((ipv4 >> 8) & 0xFF);
		out[7] = static_cast< unsigned char >(ipv4 & 0xFF);
		writePort(out + 8, port);
		return IPV4_HEADER_SIZE;
	}

	if (destination.protocol() != QAbstractSocket::IPv6Protocol) {
		return 0;
	}

	const Q_IPV6ADDR ipv6 = destination.toIPv6Address();
	out[3]                = ATYP_IPV6;
	std::memcpy(out + 4, ipv6.c, 16);
	writePort(out + 20, port);
	return IPV6_HEADER_SIZE;
}

std::size_t parseHeader(const unsigned char *data, std::size_t len, QHostAddress &address, quint16 &port) {
	if (len < 4 || data[0] != 0 || data[1] != 0) {
		return 0;
	}

	// We never send fragments and don't support reassembly
	if (data[2] != 0) {
		return 0;
	}

	switch (data[3]) {
		case ATYP_IPV4: {
			if (len < IPV4_HEADER_SIZE) {
				return 0;
			}
			const quint32 ipv4 = (static_cast< quint32 >(data[4]) << 24) | (static_cast< quint32 >(data[5]) << 16)
								 | (static_cast< quint32 >(data[6]) << 8) | static_cast< quint32 >(data[7]);
			address.setAddress(ipv4);
			port = readPort(data + 8);
			return IPV4_HEADER_SIZE;
		}
		case ATYP_IPV6: {
			if (len < IPV6_HEADER_SIZE) {
				return 0;
			}
			Q_IPV6ADDR ipv6;
			std::memcpy(ipv6.c, data + 4, 16);
			address.setAddress(ipv6);
			port = readPort(data + 20);
			return IPV6_HEADER_SIZE;
		}
		default:
			return 0;
	}
}

bool Route::activate(const QHostAddress &relay, quint16 relayPort_, const QHostAddress &server, quint16 serverPort_) {
	const std::size_t size = writeHeader(header.data(), server, serverPort_);
	if (size == 0 || relay.isNull()) {
		reset();
		viaProxy = true;
		return false;
	}

	viaProxy      = true;
	ready         = true;
	relayAddress  = relay;
	relayPort     = relayPort_;
	serverAddress = HostAddress(server);
	serverPort    = serverPort_;
	headerSize    = size;
	return true;
}

void Route::reset() {
	viaProxy      = false;
	ready         = false;
	relayAddress  = QHostAddress();
	relayPort     = 0;
	serverAddress = HostAddress();
	serverPort    = 0;
	header.fill(0);
	headerSize = 0;
}

std::size_t Route::unwrap(const QHostAddress &sender, quint16 senderPort, const unsigned char *data,
						  std::size_t len) const {
	if (!ready) {
		return 0;
	}

	if (!(HostAddress(sender) == HostAddress(relayAddress)) || senderPort != relayPort) {
		return 0;
	}

	QHostAddress origin;
	quint16 originPort       = 0;
	const std::size_t offset = parseHeader(data, len, origin, originPort);
	if (offset == 0) {
		return 0;
	}

	if (!(HostAddress(origin) == serverAddress) || originPort != serverPort) {
		return 0;
	}

	return offset;
}

} // namespace Socks5Udp

Socks5UdpRelay::Socks5UdpRelay(QObject *parent) : QObject(parent) {
	m_timer = new QTimer(this);
	m_timer->setSingleShot(true);
	QObject::connect(m_timer, &QTimer::timeout, this, &Socks5UdpRelay::onTimeout);
}

Socks5UdpRelay::~Socks5UdpRelay() {
	if (m_lookupId != -1) {
		QHostInfo::abortHostLookup(m_lookupId);
	}
	if (m_socket) {
		m_socket->disconnect(this);
		m_socket->abort();
	}
}

void Socks5UdpRelay::start(const Config &config) {
	if (m_state != State::Idle) {
		return;
	}

	m_config = config;

	if (m_config.proxyHost.isEmpty() || m_config.proxyPort == 0) {
		fail(QStringLiteral("no proxy configured"));
		return;
	}
	if (m_config.username.toUtf8().size() > 255 || m_config.password.toUtf8().size() > 255) {
		fail(QStringLiteral("proxy username or password is longer than 255 bytes"));
		return;
	}

	m_timer->start(m_config.timeoutMsec);

	QHostAddress literal;
	if (literal.setAddress(m_config.proxyHost)) {
		m_proxyAddress = literal;
		connectToProxy();
		return;
	}

	m_state    = State::Resolving;
	m_lookupId = QHostInfo::lookupHost(m_config.proxyHost, this, &Socks5UdpRelay::onLookupFinished);
}

bool Socks5UdpRelay::isEstablished() const {
	return m_state == State::Established;
}

QHostAddress Socks5UdpRelay::relayAddress() const {
	return m_relayAddress;
}

quint16 Socks5UdpRelay::relayPort() const {
	return m_relayPort;
}

void Socks5UdpRelay::onLookupFinished(const QHostInfo &info) {
	m_lookupId = -1;
	if (m_state != State::Resolving) {
		return;
	}

	if (info.error() != QHostInfo::NoError || info.addresses().isEmpty()) {
		fail(QStringLiteral("unable to resolve proxy host %1: %2").arg(m_config.proxyHost, info.errorString()));
		return;
	}

	m_proxyAddress = info.addresses().first();
	connectToProxy();
}

void Socks5UdpRelay::connectToProxy() {
	m_state  = State::Connecting;
	m_socket = new QTcpSocket(this);
	// The control connection must reach the proxy directly, not through the application proxy
	m_socket->setProxy(QNetworkProxy::NoProxy);

	QObject::connect(m_socket, &QTcpSocket::connected, this, &Socks5UdpRelay::onConnected);
	QObject::connect(m_socket, &QTcpSocket::readyRead, this, &Socks5UdpRelay::onReadyRead);
	QObject::connect(m_socket, &QTcpSocket::disconnected, this, &Socks5UdpRelay::onSocketClosed);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
	QObject::connect(m_socket, &QTcpSocket::errorOccurred, this, &Socks5UdpRelay::onSocketClosed);
#else
	QObject::connect(m_socket, QOverload< QAbstractSocket::SocketError >::of(&QAbstractSocket::error), this,
					 &Socks5UdpRelay::onSocketClosed);
#endif

	m_socket->connectToHost(m_proxyAddress, m_config.proxyPort);
}

void Socks5UdpRelay::onConnected() {
	m_socket->setSocketOption(QAbstractSocket::KeepAliveOption, 1);

	m_state = State::Greeting;

	QByteArray greeting;
	greeting.append(static_cast< char >(Socks5Udp::VERSION));
	if (m_config.username.isEmpty()) {
		greeting.append(static_cast< char >(1));
		greeting.append(static_cast< char >(Socks5Udp::METHOD_NONE));
	} else {
		greeting.append(static_cast< char >(2));
		greeting.append(static_cast< char >(Socks5Udp::METHOD_NONE));
		greeting.append(static_cast< char >(Socks5Udp::METHOD_USERPASS));
	}
	m_socket->write(greeting);
}

void Socks5UdpRelay::onReadyRead() {
	m_buffer.append(m_socket->readAll());

	const auto *data = reinterpret_cast< const unsigned char * >(m_buffer.constData());

	switch (m_state) {
		case State::Greeting: {
			if (m_buffer.size() < 2) {
				return;
			}
			if (data[0] != Socks5Udp::VERSION) {
				fail(QStringLiteral("proxy is not a SOCKS5 server"));
				return;
			}

			const unsigned char method = data[1];
			m_buffer.remove(0, 2);

			if (method == Socks5Udp::METHOD_NONE) {
				sendAssociate();
			} else if (method == Socks5Udp::METHOD_USERPASS && !m_config.username.isEmpty()) {
				m_state = State::Authenticating;

				const QByteArray user = m_config.username.toUtf8();
				const QByteArray pass = m_config.password.toUtf8();

				QByteArray request;
				request.append(static_cast< char >(Socks5Udp::AUTH_VERSION));
				request.append(static_cast< char >(user.size()));
				request.append(user);
				request.append(static_cast< char >(pass.size()));
				request.append(pass);
				m_socket->write(request);
			} else if (method == Socks5Udp::METHOD_REJECTED) {
				fail(QStringLiteral("proxy accepts none of the offered authentication methods"));
			} else {
				fail(QStringLiteral("proxy selected unsupported authentication method 0x%1")
						 .arg(static_cast< int >(method), 2, 16, QLatin1Char('0')));
			}
			return;
		}
		case State::Authenticating: {
			if (m_buffer.size() < 2) {
				return;
			}
			const unsigned char status = data[1];
			m_buffer.remove(0, 2);

			if (status != 0) {
				fail(QStringLiteral("proxy authentication failed"));
				return;
			}
			sendAssociate();
			return;
		}
		case State::Associating: {
			if (m_buffer.size() < 4) {
				return;
			}
			if (data[0] != Socks5Udp::VERSION) {
				fail(QStringLiteral("invalid reply from proxy"));
				return;
			}
			if (data[1] != 0) {
				fail(QStringLiteral("proxy rejected UDP ASSOCIATE: %1").arg(Socks5Udp::replyCodeToString(data[1])));
				return;
			}

			// The reply's address part has the same layout as a UDP header from the ATYP field on
			std::size_t needed = 0;
			if (data[3] == Socks5Udp::ATYP_IPV4) {
				needed = Socks5Udp::IPV4_HEADER_SIZE;
			} else if (data[3] == Socks5Udp::ATYP_IPV6) {
				needed = Socks5Udp::IPV6_HEADER_SIZE;
			} else if (data[3] == Socks5Udp::ATYP_DOMAIN) {
				fail(QStringLiteral("proxy returned a domain name as UDP relay address, which is not supported"));
				return;
			} else {
				fail(QStringLiteral("invalid reply from proxy"));
				return;
			}
			if (static_cast< std::size_t >(m_buffer.size()) < needed) {
				return;
			}

			std::array< unsigned char, Socks5Udp::MAX_HEADER_SIZE > header = {};
			std::memcpy(header.data() + 3, data + 3, needed - 3);

			QHostAddress bound;
			quint16 boundPort = 0;
			if (Socks5Udp::parseHeader(header.data(), needed, bound, boundPort) == 0) {
				fail(QStringLiteral("invalid reply from proxy"));
				return;
			}
			m_buffer.remove(0, static_cast< int >(needed));

			// Many proxies answer with an unspecified address, meaning "the address you reached me at"
			m_relayAddress = Socks5Udp::isUnspecified(bound) ? m_proxyAddress : bound;
			m_relayPort    = boundPort;

			m_timer->stop();
			m_state = State::Established;
			emit established(m_relayAddress, m_relayPort);
			return;
		}
		case State::Established:
			// The control connection carries no further data
			m_buffer.clear();
			return;
		default:
			return;
	}
}

void Socks5UdpRelay::sendAssociate() {
	m_state = State::Associating;

	// DST.ADDR and DST.PORT are all zeros: we don't know which local address the proxy will see
	QByteArray request(10, '\0');
	request[0] = static_cast< char >(Socks5Udp::VERSION);
	request[1] = static_cast< char >(Socks5Udp::CMD_UDP_ASSOCIATE);
	request[3] = static_cast< char >(Socks5Udp::ATYP_IPV4);
	m_socket->write(request);
}

void Socks5UdpRelay::onSocketClosed() {
	if (m_state == State::Established) {
		m_state = State::Finished;
		m_socket->disconnect(this);
		m_socket->abort();
		emit lost(QStringLiteral("proxy closed the UDP association"));
		return;
	}

	fail(QStringLiteral("connection to proxy failed: %1").arg(m_socket ? m_socket->errorString() : QString()));
}

void Socks5UdpRelay::onTimeout() {
	fail(QStringLiteral("timed out waiting for the proxy"));
}

void Socks5UdpRelay::fail(const QString &reason) {
	if (m_state == State::Finished || m_state == State::Established) {
		return;
	}

	m_state = State::Finished;
	m_timer->stop();

	if (m_lookupId != -1) {
		QHostInfo::abortHostLookup(m_lookupId);
		m_lookupId = -1;
	}
	if (m_socket) {
		m_socket->disconnect(this);
		m_socket->abort();
	}

	emit failed(reason);
}
