// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

// The parts of MainWindow that turn "Change comment" into an away status.
// The decisions are made by AwayStatus; this file carries them out.

#include "MainWindow.h"

#include "ClientUser.h"
#include "ServerHandler.h"
#include "UserModel.h"
#include "Global.h"

#include <QtWidgets/QInputDialog>

void MainWindow::setupAwayStatus() {
	m_selfCommentText    = qaSelfComment->text();
	m_selfCommentToolTip = qaSelfComment->toolTip();
	m_selfCommentIcon    = qaSelfComment->icon();

	AwayStatus::SavedState saved;
	saved.valid = Global::get().s.bAwayHasSavedState;
	saved.mute  = Global::get().s.bAwaySavedSelfMute;
	saved.deaf  = Global::get().s.bAwaySavedSelfDeaf;
	m_awayStatus.setSavedState(saved);

	updateAwayAction();
}

void MainWindow::updateAwayAction() {
	if (Global::get().s.bAwayStatus) {
		qaSelfComment->setCheckable(true);
		qaSelfComment->setChecked(m_awayStatus.away());
		qaSelfComment->setText(tr("&Away"));
		qaSelfComment->setToolTip(tr("Set yourself away, or come back"));
		qaSelfComment->setIcon(QIcon(QLatin1String("skin:away.svg")));
	} else {
		qaSelfComment->setChecked(false);
		qaSelfComment->setCheckable(false);
		qaSelfComment->setText(m_selfCommentText);
		qaSelfComment->setToolTip(m_selfCommentToolTip);
		qaSelfComment->setIcon(m_selfCommentIcon);
	}
}

void MainWindow::toggleAwayStatus() {
	if (!ClientUser::get(Global::get().uiSession)) {
		updateAwayAction();
		return;
	}

	if (m_awayStatus.away()) {
		runAwayCommands(m_awayStatus.comeBack());
		return;
	}

	// Triggering the checkable action has already checked it.
	updateAwayAction();

	bool ok = false;
	const QString message =
		QInputDialog::getText(this, tr("Away"), tr("Away message:"), QLineEdit::Normal, QString(), &ok);

	if (!ok || !ClientUser::get(Global::get().uiSession)) {
		return;
	}

	runAwayCommands(m_awayStatus.goAway(message, Global::get().s.bMute, Global::get().s.bDeaf));
}

void MainWindow::awaySettingChanged() {
	if (Global::get().s.bAwayStatus) {
		// Pick up an away status that is already set.
		const ClientUser *self = ClientUser::get(Global::get().uiSession);
		if (self) {
			runAwayCommands(m_awayStatus.ownCommentChanged(self->qsComment));
		}
	} else {
		m_awayStatus.disconnected();
	}

	updateAwayAction();
}

void MainWindow::awaySelfMuteDeafChanged(bool mute, bool deaf) {
	if (Global::get().s.bAwayStatus) {
		runAwayCommands(m_awayStatus.selfMuteDeafChanged(mute, deaf));
	}
}

void MainWindow::awayOwnCommentChanged(const QString &comment) {
	if (Global::get().s.bAwayStatus) {
		runAwayCommands(m_awayStatus.ownCommentChanged(comment));
	}
}

void MainWindow::awayDisconnected() {
	m_awayStatus.disconnected();
	updateAwayAction();
}

void MainWindow::sendSelfMuteDeafState() {
	MumbleProto::UserState mpus;
	mpus.set_self_mute(Global::get().s.bMute);
	mpus.set_self_deaf(Global::get().s.bDeaf);

	// Unmuting or undeafening yourself ends the away status. Clear the comment in the
	// same message, so that the server's rate limit can't drop one without the other.
	AwayStatus::Commands commands;
	if (Global::get().s.bAwayStatus) {
		commands = m_awayStatus.selfMuteDeafChanged(Global::get().s.bMute, Global::get().s.bDeaf);
	}

	runAwayCommands(commands, mpus);
}

void MainWindow::runAwayCommands(const AwayStatus::Commands &commands, MumbleProto::UserState mpus) {
	// Everything goes into a single message: the server drops UserState messages
	// beyond its rate limit (one per second, bursts of five) without telling anyone.
	for (const AwayStatus::Command &cmd : commands) {
		switch (cmd.type) {
			case AwayStatus::Command::Type::SetSelfMuteDeaf:
				if (cmd.deaf && !Global::get().s.bDeaf) {
					// Like deafening yourself: undeafen restores the microphone only if it was on before.
					Global::get().s.unmuteOnUndeaf = !Global::get().s.bMute;
				}
				Global::get().s.bMute = cmd.mute;
				Global::get().s.bDeaf = cmd.deaf;
				qaAudioMute->setChecked(cmd.mute);
				qaAudioDeaf->setChecked(cmd.deaf);
				mpus.set_self_mute(cmd.mute);
				mpus.set_self_deaf(cmd.deaf);

				updateAudioToolTips();
				updateTrayIcon();
				break;
			case AwayStatus::Command::Type::SetComment:
				if (Global::get().uiSession) {
					mpus.set_session(Global::get().uiSession);
					mpus.set_comment(cmd.comment.toUtf8().toStdString());
				}
				break;
		}
	}

	if (Global::get().sh && mpus.ByteSizeLong() > 0) {
		Global::get().sh->sendMessage(mpus);
		if (mpus.has_self_mute()) {
			applySelfMuteDeafLocally();
		}
		// Like the mute/deaf state, don't wait for the server to echo the comment back.
		// Otherwise going away briefly shows the deafened icon in place of the away icon.
		ClientUser *self = ClientUser::get(Global::get().uiSession);
		if (self && mpus.has_comment()) {
			pmModel->setComment(self, QString::fromStdString(mpus.comment()));
		}
	}

	const AwayStatus::SavedState saved = m_awayStatus.savedState();
	Global::get().s.bAwayHasSavedState = saved.valid;
	Global::get().s.bAwaySavedSelfMute = saved.mute;
	Global::get().s.bAwaySavedSelfDeaf = saved.deaf;

	updateAwayAction();
}
