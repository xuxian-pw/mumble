// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "UserStatusIcon.h"

#include <QtTest>

using UserStatusIcon::Icon;
using UserStatusIcon::State;

Q_DECLARE_METATYPE(Icon)

namespace {
enum Flag { SelfDeaf = 1, SelfMute = 2, PushToMute = 4, LocalMute = 8, Talking = 16 };

State makeState(int flags) {
	State state;
	state.selfDeafened = flags & SelfDeaf;
	state.selfMuted    = flags & SelfMute;
	state.pushToMuted  = flags & PushToMute;
	state.localMuted   = flags & LocalMute;
	state.talking      = flags & Talking;
	return state;
}

int listedFlags(const UserStatusIcon::Result &result) {
	return (result.listSelfDeafened ? SelfDeaf : 0) | (result.listSelfMuted ? SelfMute : 0)
		   | (result.listPushToMuted ? PushToMute : 0) | (result.listLocalMuted ? LocalMute : 0);
}
} // namespace

class TestUserStatusIcon : public QObject {
	Q_OBJECT
private slots:
	void front_data();
	void front();
	void listed_data();
	void listed();
};

void TestUserStatusIcon::front_data() {
	QTest::addColumn< int >("flags");
	QTest::addColumn< Icon >("expected");

	QTest::newRow("nothing") << 0 << Icon::None;
	QTest::newRow("talking only") << int(Talking) << Icon::None;

	QTest::newRow("self deaf") << int(SelfDeaf) << Icon::SelfDeafened;
	QTest::newRow("self mute") << int(SelfMute) << Icon::SelfMuted;
	QTest::newRow("push to mute") << int(PushToMute) << Icon::PushToMuted;
	QTest::newRow("local mute, silent") << int(LocalMute) << Icon::LocalMuted;
	QTest::newRow("local mute, talking") << (LocalMute | Talking) << Icon::None;

	QTest::newRow("self deaf + self mute") << (SelfDeaf | SelfMute) << Icon::SelfDeafened;
	QTest::newRow("self mute + push to mute") << (SelfMute | PushToMute) << Icon::SelfMuted;
	QTest::newRow("self deaf + local mute") << (SelfDeaf | LocalMute) << Icon::SelfDeafened;
	QTest::newRow("self mute + local mute, silent") << (SelfMute | LocalMute) << Icon::LocalMuted;
	QTest::newRow("everything") << (SelfDeaf | SelfMute | PushToMute | LocalMute | Talking) << Icon::SelfDeafened;
}

void TestUserStatusIcon::front() {
	QFETCH(int, flags);
	QFETCH(Icon, expected);

	QCOMPARE(UserStatusIcon::evaluate(makeState(flags)).front, expected);
}

void TestUserStatusIcon::listed_data() {
	QTest::addColumn< int >("flags");
	QTest::addColumn< int >("expected");

	QTest::newRow("nothing") << 0 << 0;
	QTest::newRow("self deaf") << int(SelfDeaf) << 0;
	QTest::newRow("self mute") << int(SelfMute) << 0;
	QTest::newRow("push to mute") << int(PushToMute) << 0;
	QTest::newRow("local mute, silent") << int(LocalMute) << 0;
	QTest::newRow("local mute, talking") << (LocalMute | Talking) << 0;

	QTest::newRow("self deaf + self mute") << (SelfDeaf | SelfMute) << 0;
	QTest::newRow("self mute + push to mute") << (SelfMute | PushToMute) << 0;
	QTest::newRow("self deaf + push to mute") << (SelfDeaf | PushToMute) << 0;
	QTest::newRow("self deaf + self mute + local mute") << (SelfDeaf | SelfMute | LocalMute) << int(LocalMute);
	QTest::newRow("self mute + local mute, silent") << (SelfMute | LocalMute) << int(SelfMute);
	QTest::newRow("self mute + local mute, talking") << (SelfMute | LocalMute | Talking) << int(SelfMute);
}

void TestUserStatusIcon::listed() {
	QFETCH(int, flags);
	QFETCH(int, expected);

	QCOMPARE(listedFlags(UserStatusIcon::evaluate(makeState(flags))), expected);
}

QTEST_APPLESS_MAIN(TestUserStatusIcon)
#include "TestUserStatusIcon.moc"
