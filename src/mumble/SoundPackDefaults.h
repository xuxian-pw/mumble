// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_MUMBLE_SOUNDPACKDEFAULTS_H_
#define MUMBLE_MUMBLE_SOUNDPACKDEFAULTS_H_

#include <QDir>
#include <QMap>
#include <QString>

/// Default notification sounds taken from a sound pack folder the user fills by hand.
///
/// The sound files are not shipped with Mumble. Each default only uses a file of the
/// folder if that file exists; otherwise the built-in default is kept, so without the
/// folder Mumble behaves as before.
class SoundPackDefaults {
public:
	/// The folder below Mumble's data folder that holds the sound pack.
	static const QString subdirectory;

	/// The sound pack folder below the data folder of the running application.
	static QDir defaultDirectory();

	explicit SoundPackDefaults(const QDir &directory);

	/// The path of fileName in the folder if it is a file there, fallback otherwise.
	QString pick(const QString &fileName, const QString &fallback) const;

	/// Replaces sounds[key] with the path of files[key] for every file that exists.
	void apply(const QMap< int, QString > &files, QMap< int, QString > &sounds) const;

private:
	QDir m_directory;
};

#endif // MUMBLE_MUMBLE_SOUNDPACKDEFAULTS_H_
