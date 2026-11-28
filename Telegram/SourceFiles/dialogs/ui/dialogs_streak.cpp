/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "dialogs/ui/dialogs_streak.h"

#include "data/data_peer.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "styles/style_dialogs_layout.h"

namespace Dialogs::Ui {

const std::vector<StreakCostume> &StreakCostumes() {
	static const auto result = std::vector<StreakCostume>{
		{ u"classic"_q, 0, [] {
			return tr::lng_streak_costume_classic(tr::now);
		} },
		{ u"cool"_q, 7, [] {
			return tr::lng_streak_costume_cool(tr::now);
		} },
		{ u"party"_q, 14, [] {
			return tr::lng_streak_costume_party(tr::now);
		} },
		{ u"ice"_q, 30, [] {
			return tr::lng_streak_costume_ice(tr::now);
		} },
		{ u"royal"_q, 50, [] {
			return tr::lng_streak_costume_royal(tr::now);
		} },
		{ u"magic"_q, 75, [] {
			return tr::lng_streak_costume_magic(tr::now);
		} },
		{ u"rainbow"_q, 100, [] {
			return tr::lng_streak_costume_rainbow(tr::now);
		} },
		{ u"legend"_q, 365, [] {
			return tr::lng_streak_costume_legend(tr::now);
		} },
	};
	return result;
}

int StreakCostumeIndex(const Data::StreakInfo &info) {
	const auto &list = StreakCostumes();
	const auto index = info.costume;
	return (index >= 0
		&& index < int(list.size())
		&& list[index].days <= info.record)
		? index
		: 0;
}

QImage StreakImage(const QString &id, int size) {
	static auto cache = base::flat_map<std::pair<QString, int>, QImage>();
	const auto ratio = style::DevicePixelRatio();
	const auto pixels = size * ratio;
	const auto key = std::make_pair(id, pixels);
	if (const auto i = cache.find(key); i != end(cache)) {
		return i->second;
	}
	auto image = QImage(u":/gui/art/streaks/%1.png"_q.arg(id)).scaled(
		pixels,
		pixels,
		Qt::KeepAspectRatio,
		Qt::SmoothTransformation);
	image.setDevicePixelRatio(ratio);
	cache.emplace(key, image);
	return image;
}

Data::StreakInfo StreakForRow(not_null<PeerData*> peer) {
	auto result = peer->session().streaks().lookup(peer);
	if (result.days < kStreakMinShownDays) {
		result.days = 0;
	}
	return result;
}

int StreakWidth(const Data::StreakInfo &info) {
	if (!info.days) {
		return 0;
	}
	return st::dialogsStreakSize
		+ st::dialogsStreakTextSkip
		+ st::dialogsStreakFont->width(QString::number(info.days));
}

void PaintStreak(
		QPainter &p,
		int left,
		int top,
		int height,
		const Data::StreakInfo &info,
		const style::color &fg) {
	if (!info.days) {
		return;
	}
	const auto size = st::dialogsStreakSize;
	const auto iconTop = top + (height - size) / 2;
	const auto &costume = StreakCostumes()[StreakCostumeIndex(info)];
	if (info.atRisk) {
		p.setOpacity(0.55);
	}
	p.drawImage(left, iconTop, StreakImage(costume.id, size));
	p.setOpacity(1.);
	if (info.atRisk) {
		const auto risk = st::dialogsStreakRiskSize;
		p.drawImage(
			left + size - risk + st::dialogsStreakTextSkip,
			iconTop + size - risk,
			StreakImage(u"hourglass"_q, risk));
	}
	const auto &font = st::dialogsStreakFont;
	p.setFont(font);
	p.setPen(fg);
	p.drawText(
		left + size + st::dialogsStreakTextSkip,
		top + (height - font->height) / 2 + font->ascent,
		QString::number(info.days));
}

} // namespace Dialogs::Ui
