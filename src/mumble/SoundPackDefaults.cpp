// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "SoundPackDefaults.h"

#include <QFileInfo>
#include <QStandardPaths>

const QString SoundPackDefaults::subdirectory = QLatin1String("sound/default");

QDir SoundPackDefaults::defaultDirectory() {
	return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QLatin1Char('/') + subdirectory);
}

SoundPackDefaults::SoundPackDefaults(const QDir &directory) : m_directory(directory) {
}

QString SoundPackDefaults::pick(const QString &fileName, const QString &fallback) const {
	const QFileInfo file(m_directory, fileName);
	if (file.isFile()) {
		return file.absoluteFilePath();
	}
	return fallback;
}

void SoundPackDefaults::apply(const QMap< int, QString > &files, QMap< int, QString > &sounds) const {
	for (auto it = files.constBegin(); it != files.constEnd(); ++it) {
		sounds[it.key()] = pick(it.value(), sounds.value(it.key()));
	}
}
