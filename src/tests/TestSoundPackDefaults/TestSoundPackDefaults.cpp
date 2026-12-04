// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "SoundPackDefaults.h"

class TestSoundPackDefaults : public QObject {
	Q_OBJECT
private slots:
	void pickExistingFile();
	void pickMissingFile();
	void pickDirectoryIsNoFile();
	void missingFolder();
	void applyReplacesOnlyExistingFiles();
	void defaultDirectory();

private:
	static void touch(const QDir &dir, const QString &fileName);
};

void TestSoundPackDefaults::touch(const QDir &dir, const QString &fileName) {
	QFile file(dir.filePath(fileName));
	QVERIFY(file.open(QIODevice::WriteOnly));
	file.write("RIFF");
}

void TestSoundPackDefaults::pickExistingFile() {
	QTemporaryDir tmp;
	QVERIFY(tmp.isValid());
	const QDir dir(tmp.path());
	touch(dir, QLatin1String("connected.wav"));

	const SoundPackDefaults pack(dir);
	QCOMPARE(pack.pick(QLatin1String("connected.wav"), QLatin1String(":/ServerConnected.ogg")),
			 dir.absoluteFilePath(QLatin1String("connected.wav")));
}

void TestSoundPackDefaults::pickMissingFile() {
	QTemporaryDir tmp;
	QVERIFY(tmp.isValid());

	const SoundPackDefaults pack{ QDir(tmp.path()) };
	QCOMPARE(pack.pick(QLatin1String("connected.wav"), QLatin1String(":/ServerConnected.ogg")),
			 QLatin1String(":/ServerConnected.ogg"));
}

void TestSoundPackDefaults::pickDirectoryIsNoFile() {
	QTemporaryDir tmp;
	QVERIFY(tmp.isValid());
	QDir dir(tmp.path());
	QVERIFY(dir.mkdir(QLatin1String("connected.wav")));

	const SoundPackDefaults pack(dir);
	QCOMPARE(pack.pick(QLatin1String("connected.wav"), QString()), QString());
}

void TestSoundPackDefaults::missingFolder() {
	QTemporaryDir tmp;
	QVERIFY(tmp.isValid());

	const SoundPackDefaults pack{ QDir(tmp.filePath(QLatin1String("does-not-exist"))) };
	QMap< int, QString > sounds       = { { 1, QLatin1String(":/Critical.ogg") }, { 2, QString() } };
	const QMap< int, QString > before = sounds;
	pack.apply({ { 1, QLatin1String("error.wav") }, { 2, QLatin1String("error.wav") } }, sounds);
	QCOMPARE(sounds, before);
}

void TestSoundPackDefaults::applyReplacesOnlyExistingFiles() {
	QTemporaryDir tmp;
	QVERIFY(tmp.isValid());
	const QDir dir(tmp.path());
	touch(dir, QLatin1String("error.wav"));

	const SoundPackDefaults pack(dir);
	QMap< int, QString > sounds = {
		{ 1, QLatin1String(":/Critical.ogg") },
		{ 2, QString() },
		{ 3, QLatin1String(":/ServerConnected.ogg") },
		{ 4, QLatin1String(":/Untouched.ogg") },
	};
	pack.apply(
		{
			{ 1, QLatin1String("error.wav") },
			{ 2, QLatin1String("error.wav") },
			{ 3, QLatin1String("connected.wav") },
		},
		sounds);

	const QString error = dir.absoluteFilePath(QLatin1String("error.wav"));
	QCOMPARE(sounds.value(1), error);
	QCOMPARE(sounds.value(2), error);
	QCOMPARE(sounds.value(3), QLatin1String(":/ServerConnected.ogg"));
	QCOMPARE(sounds.value(4), QLatin1String(":/Untouched.ogg"));
	QCOMPARE(sounds.size(), 4);
}

void TestSoundPackDefaults::defaultDirectory() {
	const QString path = SoundPackDefaults::defaultDirectory().path();
	QVERIFY(path.endsWith(QLatin1String("/sound/default")));
	QVERIFY(path.startsWith(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)));
}

QTEST_MAIN(TestSoundPackDefaults)
#include "TestSoundPackDefaults.moc"
