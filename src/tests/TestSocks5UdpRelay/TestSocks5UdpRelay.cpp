// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "Socks5UdpRelay.h"

#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>
#include <QtTest>

#include <array>

/// A scripted SOCKS5 proxy, enough for the handshake and UDP ASSOCIATE.
class FakeSocks5Proxy : public QObject {
	Q_OBJECT
public:
	bool requireAuth   = false;
	QByteArray user    = "user";
	QByteArray pass    = "pass";
	bool silent        = false;
	unsigned char rep  = 0x00;
	QHostAddress bound = QHostAddress(QStringLiteral("127.0.0.1"));
	quint16 boundPort  = 0;

	QByteArray receivedAssociate;
	QTcpSocket *client = nullptr;

	FakeSocks5Proxy() {
		QObject::connect(&m_server, &QTcpServer::newConnection, this, &FakeSocks5Proxy::onNewConnection);
		m_server.listen(QHostAddress::LocalHost);
	}

	quint16 port() const { return m_server.serverPort(); }

private:
	enum class Stage { Greeting, Auth, Request, Done };

	void onNewConnection() {
		client = m_server.nextPendingConnection();
		QObject::connect(client, &QTcpSocket::readyRead, this, &FakeSocks5Proxy::onReadyRead);
	}

	void onReadyRead() {
		m_buffer.append(client->readAll());
		if (silent) {
			return;
		}

		if (m_stage == Stage::Greeting) {
			if (m_buffer.size() < 2 || m_buffer.size() < 2 + static_cast< unsigned char >(m_buffer[1])) {
				return;
			}
			const QByteArray methods = m_buffer.mid(2, static_cast< unsigned char >(m_buffer[1]));
			m_buffer.remove(0, 2 + methods.size());

			if (requireAuth) {
				if (!methods.contains('\x02')) {
					client->write(QByteArray("\x05\xFF", 2));
					return;
				}
				client->write(QByteArray("\x05\x02", 2));
				m_stage = Stage::Auth;
			} else {
				client->write(QByteArray("\x05\x00", 2));
				m_stage = Stage::Request;
			}
			return;
		}

		if (m_stage == Stage::Auth) {
			if (m_buffer.size() < 2) {
				return;
			}
			const int ulen = static_cast< unsigned char >(m_buffer[1]);
			if (m_buffer.size() < 3 + ulen) {
				return;
			}
			const int plen = static_cast< unsigned char >(m_buffer[2 + ulen]);
			if (m_buffer.size() < 3 + ulen + plen) {
				return;
			}
			const QByteArray u = m_buffer.mid(2, ulen);
			const QByteArray p = m_buffer.mid(3 + ulen, plen);
			m_buffer.remove(0, 3 + ulen + plen);

			const bool ok = (u == user && p == pass);
			client->write(QByteArray(ok ? "\x01\x00" : "\x01\x01", 2));
			m_stage = ok ? Stage::Request : Stage::Done;
			return;
		}

		if (m_stage == Stage::Request) {
			if (m_buffer.size() < 10) {
				return;
			}
			receivedAssociate = m_buffer.left(10);
			m_buffer.remove(0, 10);
			m_stage = Stage::Done;

			std::array< unsigned char, Socks5Udp::MAX_HEADER_SIZE > header = {};
			const std::size_t size = Socks5Udp::writeHeader(header.data(), bound, boundPort);

			QByteArray reply;
			reply.append('\x05');
			reply.append(static_cast< char >(rep));
			reply.append('\x00');
			reply.append(reinterpret_cast< const char * >(header.data()) + 3, static_cast< int >(size - 3));
			client->write(reply);
		}
	}

	QTcpServer m_server;
	QByteArray m_buffer;
	Stage m_stage = Stage::Greeting;
};

class TestSocks5UdpRelay : public QObject {
	Q_OBJECT
private:
	static Socks5UdpRelay::Config configFor(const FakeSocks5Proxy &proxy) {
		Socks5UdpRelay::Config config;
		config.proxyHost   = QStringLiteral("127.0.0.1");
		config.proxyPort   = proxy.port();
		config.timeoutMsec = 3000;
		return config;
	}

private slots:
	void handshakeNoAuth();
	void handshakeUserPassAuth();
	void handshakeAuthFailure();
	void handshakeAuthRequiredWithoutCredentials();
	void associateRejected();
	void handshakeTimeout();
	void proxyUnreachable();
	void unspecifiedBoundAddressUsesProxyAddress_data();
	void unspecifiedBoundAddressUsesProxyAddress();
	void controlConnectionClosedReportsLost();
	void relayRoundTrip();

	void headerIPv4();
	void headerIPv4Mapped();
	void headerIPv6();
	void parseHeaderRejectsInvalid();
	void routeUnwrap();
	void routeActivateFailsOnNullServer();

	void tcpModeForced();
};

void TestSocks5UdpRelay::handshakeNoAuth() {
	FakeSocks5Proxy proxy;
	proxy.boundPort = 40000;

	Socks5UdpRelay relay;
	QSignalSpy established(&relay, &Socks5UdpRelay::established);
	QSignalSpy failed(&relay, &Socks5UdpRelay::failed);
	relay.start(configFor(proxy));

	QVERIFY(established.wait(3000));
	QCOMPARE(failed.count(), 0);
	QVERIFY(relay.isEstablished());
	QCOMPARE(relay.relayAddress(), QHostAddress(QStringLiteral("127.0.0.1")));
	QCOMPARE(relay.relayPort(), static_cast< quint16 >(40000));

	// UDP ASSOCIATE with all-zero IPv4 destination
	QCOMPARE(proxy.receivedAssociate, QByteArray("\x05\x03\x00\x01\x00\x00\x00\x00\x00\x00", 10));
}

void TestSocks5UdpRelay::handshakeUserPassAuth() {
	FakeSocks5Proxy proxy;
	proxy.requireAuth = true;
	proxy.boundPort   = 40001;

	Socks5UdpRelay relay;
	QSignalSpy established(&relay, &Socks5UdpRelay::established);
	QSignalSpy failed(&relay, &Socks5UdpRelay::failed);

	Socks5UdpRelay::Config config = configFor(proxy);
	config.username               = QStringLiteral("user");
	config.password               = QStringLiteral("pass");
	relay.start(config);

	QVERIFY(established.wait(3000));
	QCOMPARE(failed.count(), 0);
	QCOMPARE(relay.relayPort(), static_cast< quint16 >(40001));
}

void TestSocks5UdpRelay::handshakeAuthFailure() {
	FakeSocks5Proxy proxy;
	proxy.requireAuth = true;

	Socks5UdpRelay relay;
	QSignalSpy established(&relay, &Socks5UdpRelay::established);
	QSignalSpy failed(&relay, &Socks5UdpRelay::failed);

	Socks5UdpRelay::Config config = configFor(proxy);
	config.username               = QStringLiteral("user");
	config.password               = QStringLiteral("wrong");
	relay.start(config);

	QVERIFY(failed.wait(3000));
	QCOMPARE(established.count(), 0);
	QVERIFY(failed.first().first().toString().contains(QStringLiteral("authentication")));
}

void TestSocks5UdpRelay::handshakeAuthRequiredWithoutCredentials() {
	FakeSocks5Proxy proxy;
	proxy.requireAuth = true;

	Socks5UdpRelay relay;
	QSignalSpy failed(&relay, &Socks5UdpRelay::failed);
	relay.start(configFor(proxy));

	QVERIFY(failed.wait(3000));
	QVERIFY(!relay.isEstablished());
}

void TestSocks5UdpRelay::associateRejected() {
	FakeSocks5Proxy proxy;
	proxy.rep = 0x07;

	Socks5UdpRelay relay;
	QSignalSpy established(&relay, &Socks5UdpRelay::established);
	QSignalSpy failed(&relay, &Socks5UdpRelay::failed);
	relay.start(configFor(proxy));

	QVERIFY(failed.wait(3000));
	QCOMPARE(established.count(), 0);
	QVERIFY(failed.first().first().toString().contains(QStringLiteral("command not supported")));
}

void TestSocks5UdpRelay::handshakeTimeout() {
	FakeSocks5Proxy proxy;
	proxy.silent = true;

	Socks5UdpRelay relay;
	QSignalSpy failed(&relay, &Socks5UdpRelay::failed);

	Socks5UdpRelay::Config config = configFor(proxy);
	config.timeoutMsec            = 200;
	relay.start(config);

	QVERIFY(failed.wait(3000));
	QVERIFY(failed.first().first().toString().contains(QStringLiteral("timed out")));
}

void TestSocks5UdpRelay::proxyUnreachable() {
	quint16 closedPort = 0;
	{
		QTcpServer server;
		QVERIFY(server.listen(QHostAddress::LocalHost));
		closedPort = server.serverPort();
	}

	Socks5UdpRelay relay;
	QSignalSpy failed(&relay, &Socks5UdpRelay::failed);

	Socks5UdpRelay::Config config;
	config.proxyHost   = QStringLiteral("127.0.0.1");
	config.proxyPort   = closedPort;
	config.timeoutMsec = 3000;
	relay.start(config);

	QVERIFY(failed.wait(5000));
	QCOMPARE(failed.count(), 1);
}

void TestSocks5UdpRelay::unspecifiedBoundAddressUsesProxyAddress_data() {
	QTest::addColumn< QString >("bound");
	QTest::newRow("0.0.0.0") << QStringLiteral("0.0.0.0");
	QTest::newRow("::") << QStringLiteral("::");
}

void TestSocks5UdpRelay::unspecifiedBoundAddressUsesProxyAddress() {
	QFETCH(QString, bound);

	FakeSocks5Proxy proxy;
	proxy.bound     = QHostAddress(bound);
	proxy.boundPort = 40002;

	Socks5UdpRelay relay;
	QSignalSpy established(&relay, &Socks5UdpRelay::established);
	relay.start(configFor(proxy));

	QVERIFY(established.wait(3000));
	QCOMPARE(relay.relayAddress(), QHostAddress(QStringLiteral("127.0.0.1")));
}

void TestSocks5UdpRelay::controlConnectionClosedReportsLost() {
	FakeSocks5Proxy proxy;
	proxy.boundPort = 40003;

	Socks5UdpRelay relay;
	QSignalSpy established(&relay, &Socks5UdpRelay::established);
	QSignalSpy failed(&relay, &Socks5UdpRelay::failed);
	QSignalSpy lost(&relay, &Socks5UdpRelay::lost);
	relay.start(configFor(proxy));

	QVERIFY(established.wait(3000));
	QVERIFY(proxy.client);
	proxy.client->disconnectFromHost();

	QVERIFY(lost.wait(3000));
	QCOMPARE(lost.count(), 1);
	QCOMPARE(failed.count(), 0);
	QVERIFY(!relay.isEstablished());
}

void TestSocks5UdpRelay::relayRoundTrip() {
	// The proxy's UDP relay and the "server" are plain UDP sockets; the relay forwards both ways.
	QUdpSocket relaySocket;
	QVERIFY(relaySocket.bind(QHostAddress(QHostAddress::LocalHost), 0));
	QUdpSocket client;
	QVERIFY(client.bind(QHostAddress(QHostAddress::Any), 0));

	FakeSocks5Proxy proxy;
	proxy.bound     = QHostAddress(QHostAddress::AnyIPv4);
	proxy.boundPort = relaySocket.localPort();

	Socks5UdpRelay relay;
	QSignalSpy established(&relay, &Socks5UdpRelay::established);
	relay.start(configFor(proxy));
	QVERIFY(established.wait(3000));

	const QHostAddress server(QStringLiteral("192.0.2.10"));
	const quint16 serverPort = 64738;

	Socks5Udp::Route route;
	QVERIFY(route.activate(relay.relayAddress(), relay.relayPort(), server, serverPort));

	// Client -> relay
	const QByteArray payload("voice");
	QByteArray datagram(reinterpret_cast< const char * >(route.header.data()), static_cast< int >(route.headerSize));
	datagram.append(payload);
	QCOMPARE(client.writeDatagram(datagram, route.relayAddress, route.relayPort),
			 static_cast< qint64 >(datagram.size()));

	QVERIFY(relaySocket.hasPendingDatagrams() || relaySocket.waitForReadyRead(3000));
	QByteArray atRelay(static_cast< int >(relaySocket.pendingDatagramSize()), '\0');
	QHostAddress clientAddress;
	quint16 clientPort = 0;
	relaySocket.readDatagram(atRelay.data(), atRelay.size(), &clientAddress, &clientPort);

	QHostAddress destination;
	quint16 destinationPort = 0;
	const std::size_t offset =
		Socks5Udp::parseHeader(reinterpret_cast< const unsigned char * >(atRelay.constData()),
							   static_cast< std::size_t >(atRelay.size()), destination, destinationPort);
	QCOMPARE(offset, static_cast< std::size_t >(10));
	QCOMPARE(destination, server);
	QCOMPARE(destinationPort, serverPort);
	QCOMPARE(atRelay.mid(static_cast< int >(offset)), payload);

	// Relay -> client: the relay sends back the same header with the server as origin
	QByteArray reply = atRelay.left(static_cast< int >(offset)) + QByteArray("reply");
	relaySocket.writeDatagram(reply, clientAddress, clientPort);

	QVERIFY(client.hasPendingDatagrams() || client.waitForReadyRead(3000));
	QByteArray atClient(static_cast< int >(client.pendingDatagramSize()), '\0');
	QHostAddress sender;
	quint16 senderPort = 0;
	client.readDatagram(atClient.data(), atClient.size(), &sender, &senderPort);

	const std::size_t payloadOffset =
		route.unwrap(sender, senderPort, reinterpret_cast< const unsigned char * >(atClient.constData()),
					 static_cast< std::size_t >(atClient.size()));
	QCOMPARE(payloadOffset, static_cast< std::size_t >(10));
	QCOMPARE(static_cast< std::size_t >(atClient.size()) - payloadOffset, static_cast< std::size_t >(5));
	QCOMPARE(atClient.mid(static_cast< int >(payloadOffset)), QByteArray("reply"));
}

void TestSocks5UdpRelay::headerIPv4() {
	std::array< unsigned char, Socks5Udp::MAX_HEADER_SIZE > header = {};
	const std::size_t size = Socks5Udp::writeHeader(header.data(), QHostAddress(QStringLiteral("1.2.3.4")), 64738);

	QCOMPARE(size, static_cast< std::size_t >(10));
	const std::array< unsigned char, 10 > expected = { 0, 0, 0, 1, 1, 2, 3, 4, 0xFC, 0xE2 };
	QVERIFY(std::equal(expected.begin(), expected.end(), header.begin()));
}

void TestSocks5UdpRelay::headerIPv4Mapped() {
	std::array< unsigned char, Socks5Udp::MAX_HEADER_SIZE > header = {};
	const std::size_t size =
		Socks5Udp::writeHeader(header.data(), QHostAddress(QStringLiteral("::ffff:1.2.3.4")), 64738);

	QCOMPARE(size, static_cast< std::size_t >(10));
	QCOMPARE(header[3], static_cast< unsigned char >(1));
	QCOMPARE(header[4], static_cast< unsigned char >(1));
	QCOMPARE(header[7], static_cast< unsigned char >(4));
}

void TestSocks5UdpRelay::headerIPv6() {
	std::array< unsigned char, Socks5Udp::MAX_HEADER_SIZE > header = {};
	const std::size_t size = Socks5Udp::writeHeader(header.data(), QHostAddress(QStringLiteral("2001:db8::1")), 0x1234);

	QCOMPARE(size, static_cast< std::size_t >(22));
	QCOMPARE(header[0], static_cast< unsigned char >(0));
	QCOMPARE(header[2], static_cast< unsigned char >(0));
	QCOMPARE(header[3], static_cast< unsigned char >(4));
	QCOMPARE(header[4], static_cast< unsigned char >(0x20));
	QCOMPARE(header[5], static_cast< unsigned char >(0x01));
	QCOMPARE(header[6], static_cast< unsigned char >(0x0d));
	QCOMPARE(header[7], static_cast< unsigned char >(0xb8));
	QCOMPARE(header[19], static_cast< unsigned char >(0x01));
	QCOMPARE(header[20], static_cast< unsigned char >(0x12));
	QCOMPARE(header[21], static_cast< unsigned char >(0x34));

	QHostAddress parsed;
	quint16 port = 0;
	QCOMPARE(Socks5Udp::parseHeader(header.data(), size, parsed, port), size);
	QCOMPARE(parsed, QHostAddress(QStringLiteral("2001:db8::1")));
	QCOMPARE(port, static_cast< quint16 >(0x1234));
}

void TestSocks5UdpRelay::parseHeaderRejectsInvalid() {
	QHostAddress address;
	quint16 port = 0;

	const unsigned char valid[] = { 0, 0, 0, 1, 1, 2, 3, 4, 0xFC, 0xE2, 'x' };
	QCOMPARE(Socks5Udp::parseHeader(valid, sizeof(valid), address, port), static_cast< std::size_t >(10));

	// Fragmented
	const unsigned char fragmented[] = { 0, 0, 1, 1, 1, 2, 3, 4, 0xFC, 0xE2, 'x' };
	QCOMPARE(Socks5Udp::parseHeader(fragmented, sizeof(fragmented), address, port), static_cast< std::size_t >(0));

	// Incomplete
	QCOMPARE(Socks5Udp::parseHeader(valid, 9, address, port), static_cast< std::size_t >(0));
	QCOMPARE(Socks5Udp::parseHeader(valid, 3, address, port), static_cast< std::size_t >(0));

	// Domain name / unknown address type
	const unsigned char domain[] = { 0, 0, 0, 3, 1, 'a', 0, 1 };
	QCOMPARE(Socks5Udp::parseHeader(domain, sizeof(domain), address, port), static_cast< std::size_t >(0));

	// Non-zero RSV
	const unsigned char reserved[] = { 0, 1, 0, 1, 1, 2, 3, 4, 0xFC, 0xE2 };
	QCOMPARE(Socks5Udp::parseHeader(reserved, sizeof(reserved), address, port), static_cast< std::size_t >(0));
}

void TestSocks5UdpRelay::routeUnwrap() {
	const QHostAddress relay(QStringLiteral("10.0.0.1"));
	const QHostAddress server(QStringLiteral("1.2.3.4"));

	Socks5Udp::Route route;
	QVERIFY(route.activate(relay, 1080, server, 64738));
	QVERIFY(route.viaProxy);
	QVERIFY(route.ready);
	QCOMPARE(route.headerSize, static_cast< std::size_t >(10));

	const unsigned char fromServer[] = { 0, 0, 0, 1, 1, 2, 3, 4, 0xFC, 0xE2, 'a', 'b', 'c' };
	QCOMPARE(route.unwrap(relay, 1080, fromServer, sizeof(fromServer)), static_cast< std::size_t >(10));
	// Relay address in IPv4-mapped form, as received on a dual-stack socket
	QCOMPARE(route.unwrap(QHostAddress(QStringLiteral("::ffff:10.0.0.1")), 1080, fromServer, sizeof(fromServer)),
			 static_cast< std::size_t >(10));

	// Not from the relay
	QCOMPARE(route.unwrap(QHostAddress(QStringLiteral("10.0.0.2")), 1080, fromServer, sizeof(fromServer)),
			 static_cast< std::size_t >(0));
	QCOMPARE(route.unwrap(relay, 1081, fromServer, sizeof(fromServer)), static_cast< std::size_t >(0));

	// Origin is not the server
	const unsigned char fromOther[] = { 0, 0, 0, 1, 5, 6, 7, 8, 0xFC, 0xE2, 'a' };
	QCOMPARE(route.unwrap(relay, 1080, fromOther, sizeof(fromOther)), static_cast< std::size_t >(0));
	const unsigned char otherPort[] = { 0, 0, 0, 1, 1, 2, 3, 4, 0xFC, 0xE3, 'a' };
	QCOMPARE(route.unwrap(relay, 1080, otherPort, sizeof(otherPort)), static_cast< std::size_t >(0));

	// Fragmented, incomplete
	const unsigned char fragmented[] = { 0, 0, 2, 1, 1, 2, 3, 4, 0xFC, 0xE2, 'a' };
	QCOMPARE(route.unwrap(relay, 1080, fragmented, sizeof(fragmented)), static_cast< std::size_t >(0));
	QCOMPARE(route.unwrap(relay, 1080, fromServer, 6), static_cast< std::size_t >(0));

	route.reset();
	QVERIFY(!route.viaProxy);
	QCOMPARE(route.unwrap(relay, 1080, fromServer, sizeof(fromServer)), static_cast< std::size_t >(0));
}

void TestSocks5UdpRelay::routeActivateFailsOnNullServer() {
	Socks5Udp::Route route;
	QVERIFY(!route.activate(QHostAddress(QStringLiteral("10.0.0.1")), 1080, QHostAddress(), 64738));
	QVERIFY(route.viaProxy);
	QVERIFY(!route.ready);
}

void TestSocks5UdpRelay::tcpModeForced() {
	using Socks5Udp::ProxyKind;

	// HTTP proxies always tunnel through TCP
	QVERIFY(Socks5Udp::tcpModeForced(ProxyKind::Http, false, false));
	QVERIFY(Socks5Udp::tcpModeForced(ProxyKind::Http, false, true));
	QVERIFY(Socks5Udp::tcpModeForced(ProxyKind::Http, true, true));

	// SOCKS5 with UDP forwarding enabled
	QVERIFY(!Socks5Udp::tcpModeForced(ProxyKind::Socks5, false, true));
	QVERIFY(Socks5Udp::tcpModeForced(ProxyKind::Socks5, true, true));

	// SOCKS5 with UDP forwarding disabled behaves like upstream (always TCP)
	QVERIFY(Socks5Udp::tcpModeForced(ProxyKind::Socks5, false, false));
	QVERIFY(Socks5Udp::tcpModeForced(ProxyKind::Socks5, true, false));

	// Without a proxy, only the "Force TCP mode" setting matters
	QVERIFY(!Socks5Udp::tcpModeForced(ProxyKind::None, false, true));
	QVERIFY(!Socks5Udp::tcpModeForced(ProxyKind::None, false, false));
	QVERIFY(Socks5Udp::tcpModeForced(ProxyKind::None, true, false));
}

QTEST_MAIN(TestSocks5UdpRelay)
#include "TestSocks5UdpRelay.moc"
