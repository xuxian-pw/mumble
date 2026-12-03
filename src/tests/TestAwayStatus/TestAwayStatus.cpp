// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include <QtTest>

#include "AwayStatus.h"

using Command  = AwayStatus::Command;
using Commands = AwayStatus::Commands;

class TestAwayStatus : public QObject {
	Q_OBJECT
private slots:
	void isAway_data();
	void isAway();
	void makeComment();
	void roundTrip_data();
	void roundTrip();

	void goAwayAndComeBack_data();
	void goAwayAndComeBack();
	void manualUnmuteEndsAway_data();
	void manualUnmuteEndsAway();
	void echoedMuteDeafKeepsAway();
	void commentResetByOthers();
	void reconnect();
	void reconnectWithoutSavedState();
	void echoedCommentKeepsAway();
	void repeatedActions();
	void disconnected();

	void displayWithMessage();
	void displayWithoutMessage();
	void displayPlainComment();
};

void TestAwayStatus::isAway_data() {
	QTest::addColumn< QString >("comment");
	QTest::addColumn< bool >("away");
	QTest::addColumn< QString >("message");

	QTest::newRow("prefix only") << "[away]" << true << "";
	QTest::newRow("with message") << QString::fromUtf8("[away] 吃饭") << true << QString::fromUtf8("吃饭");
	QTest::newRow("leading whitespace") << "  [away] x" << true << "x";
	QTest::newRow("leading newline") << "\n[away] x" << true << "x";
	QTest::newRow("trailing whitespace") << "[away]   x  " << true << "x";
	QTest::newRow("whitespace only message") << "[away]   " << true << "";
	QTest::newRow("wrong case") << "[Away] x" << false << "";
	QTest::newRow("longer word") << "[awayx]" << false << "";
	QTest::newRow("prefix not at start") << "x [away]" << false << "";
	QTest::newRow("empty") << "" << false << "";
	QTest::newRow("html comment") << "<p>Hello <b>world</b></p>" << false << "";
}

void TestAwayStatus::isAway() {
	QFETCH(QString, comment);
	QFETCH(bool, away);
	QFETCH(QString, message);

	QCOMPARE(AwayStatus::isAway(comment), away);
	QCOMPARE(AwayStatus::message(comment), message);
}

void TestAwayStatus::makeComment() {
	QCOMPARE(AwayStatus::makeComment(QString()), QString("[away]"));
	QCOMPARE(AwayStatus::makeComment(" "), QString("[away]"));
	QCOMPARE(AwayStatus::makeComment(QString::fromUtf8("吃饭")), QString::fromUtf8("[away] 吃饭"));
	QCOMPARE(AwayStatus::makeComment("  x  "), QString("[away] x"));
}

void TestAwayStatus::roundTrip_data() {
	QTest::addColumn< QString >("message");

	QTest::newRow("empty") << "";
	QTest::newRow("word") << "lunch";
	QTest::newRow("chinese") << QString::fromUtf8("吃饭，马上回来");
	QTest::newRow("brackets") << "[away] nested";
}

void TestAwayStatus::roundTrip() {
	QFETCH(QString, message);

	const QString comment = AwayStatus::makeComment(message);
	QVERIFY(AwayStatus::isAway(comment));
	QCOMPARE(AwayStatus::message(comment), message);
}

void TestAwayStatus::goAwayAndComeBack_data() {
	QTest::addColumn< bool >("mute");
	QTest::addColumn< bool >("deaf");

	QTest::newRow("neither") << false << false;
	QTest::newRow("muted") << true << false;
	QTest::newRow("deafened") << false << true;
	QTest::newRow("both") << true << true;
}

void TestAwayStatus::goAwayAndComeBack() {
	QFETCH(bool, mute);
	QFETCH(bool, deaf);

	AwayStatus status;
	QCOMPARE(status.goAway("lunch", mute, deaf),
			 Commands({ Command::setSelfMuteDeaf(true, true), Command::setComment("[away] lunch") }));
	QVERIFY(status.away());

	AwayStatus::SavedState saved;
	saved.valid = true;
	saved.mute  = mute;
	saved.deaf  = deaf;
	QCOMPARE(status.savedState(), saved);

	QCOMPARE(status.comeBack(), Commands({ Command::setSelfMuteDeaf(mute, deaf), Command::setComment(QString()) }));
	QVERIFY(!status.away());
}

void TestAwayStatus::manualUnmuteEndsAway_data() {
	QTest::addColumn< bool >("mute");
	QTest::addColumn< bool >("deaf");

	QTest::newRow("undeafened") << true << false;
	QTest::newRow("unmuted") << false << true;
	QTest::newRow("both") << false << false;
}

void TestAwayStatus::manualUnmuteEndsAway() {
	QFETCH(bool, mute);
	QFETCH(bool, deaf);

	AwayStatus status;
	status.goAway("x", false, false);

	QCOMPARE(status.selfMuteDeafChanged(mute, deaf), Commands({ Command::setComment(QString()) }));
	QVERIFY(!status.away());
}

void TestAwayStatus::echoedMuteDeafKeepsAway() {
	AwayStatus status;
	status.goAway("x", false, false);

	QCOMPARE(status.selfMuteDeafChanged(true, true), Commands());
	QVERIFY(status.away());
}

void TestAwayStatus::commentResetByOthers() {
	AwayStatus status;
	status.goAway("x", false, false);

	QCOMPARE(status.ownCommentChanged(QString()), Commands());
	QVERIFY(!status.away());
}

void TestAwayStatus::reconnect() {
	AwayStatus status;
	status.goAway("x", true, false);
	status.disconnected();
	QVERIFY(!status.away());

	QCOMPARE(status.ownCommentChanged("[away] x"), Commands());
	QVERIFY(status.away());

	QCOMPARE(status.comeBack(), Commands({ Command::setSelfMuteDeaf(true, false), Command::setComment(QString()) }));
}

void TestAwayStatus::reconnectWithoutSavedState() {
	AwayStatus status;
	QCOMPARE(status.ownCommentChanged("[away] x"), Commands());
	QVERIFY(status.away());

	QCOMPARE(status.comeBack(), Commands({ Command::setSelfMuteDeaf(false, false), Command::setComment(QString()) }));
}

void TestAwayStatus::echoedCommentKeepsAway() {
	AwayStatus status;
	status.goAway("x", false, false);

	QCOMPARE(status.ownCommentChanged("[away] x"), Commands());
	QCOMPARE(status.selfMuteDeafChanged(true, true), Commands());
	QVERIFY(status.away());
}

void TestAwayStatus::repeatedActions() {
	AwayStatus status;
	QCOMPARE(status.comeBack(), Commands());
	QVERIFY(!status.away());

	status.goAway("x", false, false);
	QCOMPARE(status.goAway("y", true, true), Commands());
	QVERIFY(status.away());
	// The second call must not overwrite the saved state.
	QCOMPARE(status.savedState().mute, false);
	QCOMPARE(status.savedState().deaf, false);
}

void TestAwayStatus::disconnected() {
	AwayStatus status;
	status.goAway("x", true, true);
	status.disconnected();

	QVERIFY(!status.away());
	QVERIFY(status.savedState().valid);
	QCOMPARE(status.selfMuteDeafChanged(false, false), Commands());
}

void TestAwayStatus::displayWithMessage() {
	const AwayStatus::Display display = AwayStatus::display("[away] lunch");
	QVERIFY(display.showAwayIcon);
	QCOMPARE(display.nameSuffix, QString(" [lunch]"));
	QVERIFY(display.hideCommentIcon);
}

void TestAwayStatus::displayWithoutMessage() {
	const AwayStatus::Display display = AwayStatus::display("[away]");
	QVERIFY(display.showAwayIcon);
	QVERIFY(display.nameSuffix.isEmpty());
	QVERIFY(display.hideCommentIcon);
}

void TestAwayStatus::displayPlainComment() {
	const AwayStatus::Display display = AwayStatus::display("Hello");
	QVERIFY(!display.showAwayIcon);
	QVERIFY(display.nameSuffix.isEmpty());
	QVERIFY(!display.hideCommentIcon);
}

QTEST_MAIN(TestAwayStatus)
#include "TestAwayStatus.moc"
