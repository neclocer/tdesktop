/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "boxes/streak_box.h"

#include "data/components/streaks.h"
#include "data/data_peer.h"
#include "dialogs/ui/dialogs_streak.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/abstract_button.h"
#include "ui/painter.h"
#include "ui/widgets/labels.h"
#include "styles/style_dialogs_layout.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

void StreakBox(not_null<Ui::GenericBox*> box, not_null<PeerData*> peer) {
	using namespace Dialogs::Ui;

	const auto streaks = &peer->session().streaks();
	const auto info = streaks->lookup(peer);
	const auto selected = box->lifetime().make_state<rpl::variable<int>>(
		StreakCostumeIndex(info));

	box->setTitle(tr::lng_streak_title());
	box->addRow(object_ptr<Ui::FlatLabel>(
		box,
		tr::lng_streak_status(
			tr::now,
			lt_days,
			tr::lng_streak_days(tr::now, lt_count, info.days),
			lt_record,
			tr::lng_streak_days(tr::now, lt_count, info.record)),
		st::boxLabel));
	if (info.atRisk) {
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			tr::lng_streak_at_risk(tr::now),
			st::boxLabel));
	}
	box->addRow(
		object_ptr<Ui::FlatLabel>(
			box,
			tr::lng_streak_about(tr::now),
			st::boxDividerLabel),
		st::streakBoxAboutPadding);

	const auto &list = StreakCostumes();
	for (auto i = 0; i != int(list.size()); ++i) {
		const auto &costume = list[i];
		const auto unlocked = (costume.days <= info.record);
		const auto button = box->addRow(
			object_ptr<Ui::AbstractButton>(box),
			style::margins());
		button->resize(button->width(), st::streakBoxRowHeight);
		button->setDisabled(!unlocked);
		button->setClickedCallback([=] {
			*selected = i;
			streaks->setCostume(peer, i);
		});
		selected->changes() | rpl::on_next([=] {
			button->update();
		}, button->lifetime());

		const auto name = costume.name();
		const auto id = costume.id;
		const auto days = costume.days;
		button->paintRequest() | rpl::on_next([=] {
			auto p = QPainter(button);
			const auto isSelected = (selected->current() == i);
			if (isSelected) {
				p.fillRect(button->rect(), st::windowBgOver);
			}
			const auto &padding = st::streakBoxRowPadding;
			const auto size = st::streakBoxIconSize;
			const auto top = (button->height() - size) / 2;
			if (!unlocked) {
				p.setOpacity(0.35);
			}
			p.drawImage(padding.left(), top, StreakImage(id, size));
			p.setOpacity(1.);

			const auto left = padding.left() + size + st::streakBoxRowSkip;
			const auto &nameFont = st::streakBoxNameFont;
			const auto &statusFont = st::streakBoxStatusFont;
			const auto textTop = (button->height()
				- nameFont->height
				- statusFont->height) / 2;
			p.setFont(nameFont);
			p.setPen(unlocked ? st::windowFg : st::windowSubTextFg);
			p.drawText(left, textTop + nameFont->ascent, name);

			const auto status = isSelected
				? tr::lng_streak_selected(tr::now)
				: unlocked
				? tr::lng_streak_available(tr::now)
				: tr::lng_streak_unlock(tr::now, lt_count, days);
			p.setFont(statusFont);
			p.setPen(isSelected ? st::windowActiveTextFg : st::windowSubTextFg);
			p.drawText(
				left,
				textTop + nameFont->height + statusFont->ascent,
				status);
		}, button->lifetime());
	}

	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}
